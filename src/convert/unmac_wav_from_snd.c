#include "unmac.h"
#include <stdarg.h>

/* Context.
 */
 
struct snd_decoder {
  const uint8_t *src;
  int srcc;
  int srcp;
  const char *refname;
  int logged;
  struct sr_encoder *dst; // WEAK
  
  const uint8_t *samplev; // Points into (src), the u8 samples.
  int samplec;
  int rate; // hz. u16.16 in the input, but we lop off the fraction.
};

static void snd_decoder_cleanup(struct snd_decoder *ctx) {
}

/* Logging.
 */
 
static int snd_err(struct snd_decoder *ctx,const char *fmt,...) {
  if (ctx->logged) return -2;
  if (!ctx->refname) return -1;
  ctx->logged=1;
  va_list vargs;
  va_start(vargs,fmt);
  if (!fmt) fmt="";
  char msg[256];
  int msgc=vsnprintf(msg,sizeof(msg),fmt,vargs);
  if ((msgc<0)||(msgc>=sizeof(msg))) msgc=0;
  if (msgc&&(msg[msgc-1]==0x0a)) msgc--; // In case I accidentally include an LF in the format.
  fprintf(stderr,"%s: %.*s\n",ctx->refname,msgc,msg);
  return -2;
}

/* Populate (samplev,samplec,rate) from (src).
 */
 
static int snd_acquire_samples(struct snd_decoder *ctx) {

  /* Empty input is ok, tho technically invalid.
   * We just need to make up a rate.
   */
  if (!ctx->srcc) {
    ctx->rate=44100;
    return 0;
  }
  
  /* Starts with file format and type count.
   */
  if (ctx->srcp>ctx->srcc-4) return snd_err(ctx,"Unexpected EOF.");
  int format=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  int typec=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  //if (format==2) return snd_err(ctx,"snd format 2 (HyperCard) not supported."); // fmt 2 just fmt 1 but typec must be zero. roll with it
  if ((format!=1)&&(format!=2)) return snd_err(ctx,"Unknown snd format %d.",format);
  
  /* Followed by types.
   * Reading in a loop in case we ever allow more than one.
   */
  if ((typec!=0)&&(typec!=1)) return snd_err(ctx,"Expected exactly one data type, found %d.",typec);
  if (ctx->srcp>ctx->srcc-typec*6) return snd_err(ctx,"Unexpected EOF.");
  int i=0;
  for (;i<typec;i++) {
    int synthid=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int param=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
    if (synthid!=0x0005) return snd_err(ctx,"Unexpected data type %d. We only support 5 (sampledSynth).",synthid);
    switch (param&0x000000c0) {
      case 0x00000000: break; // Observed once, in mid/data/bandit-maps/snd%20/144-throw%20object. It's mono.
      case 0x00000080: break; // initMono. What we expect.
      case 0x000000c0: return snd_err(ctx,"Stereo sounds not supported."); // initStereo. We easily could support.
      default: return snd_err(ctx,"Unexpected sampleSynth param 0x%08x. (neither initMono not initStereo)",param);
    }
    // 7 resources are still failing, and they're all MACE3. TODO
    // MACE is described here: https://github.com/tiglate/libaibell/blob/main/docs/wiki/MACE.md
    // But not in enough detail for an idiot like me to copy it.
    switch (param&0x00000f00) {
      case 0: break; // No compression, good.
      case 0x00000300: return snd_err(ctx,"MACE3 audio compression not supported.");
      case 0x00000400: return snd_err(ctx,"MACE6 audio compression not supported.");
      default: return snd_err(ctx,"Unsupported audio compression (sampledSynth param 0x%08x)",param);
    }
  }
  
  /* Followed by commands.
   * Reading in a loop in case we ever allow more than one.
   */
  if (ctx->srcp>ctx->srcc-2) return snd_err(ctx,"Unexpected EOF.");
  int cmdc=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  if (cmdc!=1) return snd_err(ctx,"Expected exactly one command, found %d.",cmdc);
  if (ctx->srcp>ctx->srcc-cmdc*8) return snd_err(ctx,"Unexpected EOF.");
  int sndhdrp=0;
  //fprintf(stderr,"cmdc=%d\n",cmdc);
  for (i=0;i<cmdc;i++) {
    int cmd=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int param1=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int param2=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
    //fprintf(stderr,"cmd=0x%04x param1=0x%04x param2=0x%08x\n",cmd,param1,param2);
    switch (cmd) {
      case 0x8050: // ? observed in bandit-maps:snd:152 (format 2).
      case 0x8051: { // bufferCmd | dataOffsetFlag
          sndhdrp=param2;
        } break;
    }
  }
  //fprintf(stderr,"sndhdrp=0x%08x srcp=0x%08x/0x%08x\n",sndhdrp,ctx->srcp,ctx->srcc);
  
  /* We should have acquired (sndhdrp).
   * Validate, then jump there.
   */
  if ((sndhdrp<ctx->srcp)||(sndhdrp>ctx->srcc-22)) return snd_err(ctx,"Invalid sound header position.");
  ctx->srcp=sndhdrp;
  int dataOffset=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
  int samplec=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4; // in bytes, if that ever comes up
  int ratefixed=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
  int loopstartp=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
  int loopendp=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3]; ctx->srcp+=4;
  if (dataOffset) return snd_err(ctx,"Expected 0 for dataOffset, found 0x%08x.",dataOffset);
  if (ctx->srcp>ctx->srcc-samplec) return snd_err(ctx,"Unexpected EOF in sampled data. %d+%d>%d",ctx->srcp,samplec,ctx->srcc);
  ctx->samplev=ctx->src+ctx->srcp;
  ctx->samplec=samplec;
  ctx->rate=(ratefixed>>16)&0xffff;
  
  return 0;
}

/* With the 8-bit samples in hand, write our WAV header, then upsample to 16 bits.
 */
 
static int snd_compose_wav(struct snd_decoder *ctx) {

  /* WAV header.
   */
  int headersize=44; // From the RIFF header thru the "data" introducer, ie everything except the PCM.
  int byterate=ctx->rate*2;
  sr_encode_raw(ctx->dst,"RIFF",4);
  int flenp=ctx->dst->c;
  sr_encode_intle(ctx->dst,44+ctx->samplec*2,4); // flen
  sr_encode_raw(ctx->dst,"WAVEfmt \x10\0\0\0",12); // Begin "fmt ", length 16.
  sr_encode_intle(ctx->dst,1,2); // AudioFormat=LPCM
  sr_encode_intle(ctx->dst,1,2); // chanc
  sr_encode_intle(ctx->dst,ctx->rate,4);
  sr_encode_intle(ctx->dst,byterate,4);
  sr_encode_intle(ctx->dst,2,2); // bytes per frame
  sr_encode_intle(ctx->dst,16,2); // sample size, bits
  sr_encode_raw(ctx->dst,"data",4);
  int dlenp=ctx->dst->c;
  sr_encode_intle(ctx->dst,ctx->samplec*2,4); // dlen
  
  /* Samples.
   */
  int dstp=ctx->dst->c;
  if (sr_encode_zero(ctx->dst,ctx->samplec*2)<0) return -1;
  uint8_t *dst=((uint8_t*)ctx->dst->v)+dstp;
  const uint8_t *src=ctx->samplev;
  int i=ctx->samplec;
  for (;i-->0;dst+=2,src+=1) {
    int sample=*src;
    sample-=0x80;
    sample=(sample<<8)|(sample&0xff);
    dst[0]=sample;
    dst[1]=sample>>8;
  }
  
  return 0;
}

/* Decode, in context.
 */
 
static int snd_decode_inner(struct snd_decoder *ctx) {
  int err;
  if ((err=snd_acquire_samples(ctx))<0) return err;
  
  /* snd appear to use a crazy variety of unusual sample rates.
   * We could resample to something canonical here. But I feel that's out of scope.
   */
   
  if ((err=snd_compose_wav(ctx))<0) return err;
  return 0;
}

/* WAV from snd, main entry point.
 */
 
int unmac_wav_from_snd(struct sr_encoder *dst,const void *src,int srcc,const char *refname) {
  int dstc0=dst->c;
  struct snd_decoder ctx={
    .src=src,
    .srcc=srcc,
    .refname=refname,
    .dst=dst,
  };
  int err=snd_decode_inner(&ctx);
  if (err<0) {
    dst->c=dstc0;
    snd_decoder_cleanup(&ctx);
    return err;
  }
  snd_decoder_cleanup(&ctx);
  return 0;
}
