#include "unmac.h"
#include "pict.h"
#include "pixmap.h"
#include <stdarg.h>

/* Length of command, per opcode. Only for the first 256.
 */
 
#define A_X -1 /* Undefined opcode -- error */
#define A_LEN2 -2 /* Arg begins with a 2-byte length, including itself. */
#define A_TEXT2 -3 /* 2 fixed bytes plus a string. Last fixed byte is the string's length. */
#define A_TEXT3 -4
#define A_TEXT5 -5
#define A_COPYBITS -6 /* pixmap handles these, and they're complicated. */
#define A_FOUR_PLUS_N -7 /* 2 garbage bytes, 2-byte length, data. Length does not include itself. */
 
static int8_t pict_arglenv[256]={
  0,A_LEN2,8,2,1,2,4,4, // NOP,Clip,BkPat,TxFont,TxFace,TxMode,SpExtra,PnSize
  2,8,8,4,4,2,4,4, // PnMode,PnPat,FillPat,OvSize,Origin,TxSize,FgColor,BkColor
  8,1,A_LEN2,A_LEN2,A_LEN2,2,2,A_X, // TxRatio,VersionOp,BkPixPat,PnPixPat,FillPixPat,PnLocHFrac,ChExta,dummy. TODO A_LEN2 is a wild guess for the pixpats
  A_X,A_X,6,6,0,6,0,6, // dummy,dummy,RGBFgCol,RGBBkCol,HiliteMode,HiliteColor,DefHilite,OpColor
  8,4,6,2,A_X,A_X,A_X,A_X, // Line,LineFrom,ShortLine,ShortLineFrom,dummy,dummy,dummy,dummy
  A_TEXT5,A_TEXT2,A_TEXT2,A_TEXT3,A_TEXT5,10,8,A_X, // LongText,DHText,DVText,DHDVText,fontName,lineJustify,glyphState,dummy
  8,8,8,8,8,A_X,A_X,A_X, // frameRect,paintRect,eraseRect,invertRect,fillRect,dummy,dummy,dummy
  0,0,0,0,0,A_X,A_X,A_X, // frameSameRect,paintSameRect,eraseSameRect,invertSameRect,fillSameRect,dummy,dummy,dummy
  8,8,8,8,8,A_X,A_X,A_X, // frameRRect,paintRRect,eraseRRect,invertRRect,fillRRect,dummy,dummy,dummy
  0,0,0,0,0,A_X,A_X,A_X, // frameSameRRect,paintSameRRect,eraseSameRRect,invertSameRRect,fillSameRRect,dummy,dummy,dummy
  8,8,8,8,8,A_X,A_X,A_X, // frameOval,paintOval,eraseOval,invertOval,fillOval,dummy,dummy,dummy
  0,0,0,0,0,A_X,A_X,A_X, // frameSameOval,paintSameOval,eraseSameOval,invertSameOval,fillSameOval,dummy,dummy,dummy
  12,12,12,12,12,A_X,A_X,A_X, // frameArc,paintArc,eraseArc,invertArc,fillArc,dummy,dummy,dummy
  8,8,8,8,8,A_X,A_X,A_X, // frameSameArc,paintSameArc,eraseSameArc,invertSameArc,fillSameArc,dummy,dummy,dummy
  A_LEN2,A_LEN2,A_LEN2,A_LEN2,A_LEN2,A_X,A_X,A_X, // framePoly,paintPoly,erasePoly,invertPoly,fillPoly,dummy,dummy,dummy,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_LEN2,A_LEN2,A_LEN2,A_LEN2,A_LEN2,A_X,A_X,A_X, // frameRgn,paintRgn,eraseRgn,invertRgn,fillRgn,dummy,dummy,dummy,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_COPYBITS,A_COPYBITS,A_X,A_X,A_X,A_X,A_X,A_X, // BitsRect,BitsRgn,dummy,dummy,dummy,dummy,dummy,dummy
  A_COPYBITS,A_COPYBITS,A_COPYBITS,A_COPYBITS,A_X,A_X,A_X,A_X, // PackBitsRect,PackBitsRgn,DirectBitsRect,DirectBitsRgn,dummy,dummy,dummy,dummy
  2,A_FOUR_PLUS_N,A_X,A_X,A_X,A_X,A_X,A_X, // ShortComment,LongComment,dummy,dummy,dummy,dummy,dummy,dummy
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,A_X,
  A_X,A_X,A_X,A_X,A_X,A_X,A_X,0, // ...OpEndPic
};

/* Decoder context.
 */
 
struct pict_decoder {
  const uint8_t *src;
  int srcc;
  int srcp;
  const char *refname;
  int logged;
  struct pixmap *pixmap;
  int x0,y0; // Main bounds origin, from file header.
  int pixmapc; // How many CopyBits commands have we processed?
};

static void pict_decoder_cleanup(struct pict_decoder *ctx) {
  pixmap_del(ctx->pixmap);
}

/* Logging.
 */
 
static int pict_err(struct pict_decoder *ctx,const char *fmt,...) {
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

/* Process one CopyBits command.
 */
 
static int pict_copybits(struct pict_decoder *ctx,int cmd) {

  struct pixmap *pixmap=0;
  int err=pixmap_decode(&pixmap,ctx->src+ctx->srcp,ctx->srcc-ctx->srcp,cmd,ctx->refname);
  if (err<0) {
    if (err==-2) return -2;
    return pict_err(ctx,"Unspecified error decoding PICT pixmap command 0x%02x.",cmd);
  }
  ctx->srcp+=err;
  
  if ((pixmap->dstw!=pixmap->srcw)||(pixmap->dsth!=pixmap->srch)) {
    pixmap_del(pixmap);
    return pict_err(ctx,
      "CopyBits command requests scaling %dx%d => %dx%d. What kind of monster encodes an image like this?",
      pixmap->srcw,pixmap->srch,pixmap->dstw,pixmap->dsth
    );
  }
  pixmap_blit(ctx->pixmap,pixmap,
    pixmap->dstx-ctx->x0,pixmap->dsty-ctx->y0,
    pixmap->srcx-pixmap->x0,pixmap->srcy-pixmap->y0,
    pixmap->srcw,pixmap->srch
  );
  
  ctx->pixmapc++;
  pixmap_del(pixmap);
  return 0;
}

/* Consume some input or fail.
 */
 
static int pict_eat_arg(struct pict_decoder *ctx,int c) {
  if (c<1) return 0;
  if (ctx->srcp>ctx->srcc-c) return pict_err(ctx,"Unexpected EOF.");
  ctx->srcp+=c;
  return 0;
}

/* Process one command, everything after the opcode.
 */
 
static int pict_decode_command(struct pict_decoder *ctx,int opcode,int version) {
  switch (opcode) {
  
    /* The 6 CopyBits variations.
     * These are the things we're really interested in.
     */
    case PICT_BitsRect: case PICT_BitsRgn:
    case PICT_PackBitsRect: case PICT_PackBitsRgn:
    case PICT_DirectBitsRect: case PICT_DirectBitsRgn: {
        return pict_copybits(ctx,opcode);
      }
    
    /* Remaining known commands with opcodes outside 0..0xff.
     */
    case PICT_Version: return pict_eat_arg(ctx,2);
    case PICT_HeaderOp: return pict_eat_arg(ctx,24);
    case PICT_CompressedQuickTime:
    case PICT_UncompressedQuickTime: {
        if (ctx->srcp>ctx->srcc-4) return pict_err(ctx,"Unexpected EOF.");
        int paylen=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3];
        ctx->srcp+=4;
        if ((paylen<0)||(ctx->srcp>ctx->srcc-paylen)) return pict_err(ctx,"Unexpected EOF.");
        ctx->srcp+=paylen;
      } return 0;
      
    /* Anything else in 0..255, look it up. Outside that range, fail immediately.
     */
    default: {
        if ((opcode<0)||(opcode>0xff)) return pict_err(ctx,"%d/%d Unknown PICT opcode 0x%04x.",ctx->srcp,ctx->srcc,opcode);
        int a=pict_arglenv[opcode];
        if (a>=0) return pict_eat_arg(ctx,a);
        switch (a) {
          case A_X: return pict_err(ctx,"%d/%d Unknown PICT opcode 0x%02x.",ctx->srcp,ctx->srcc,opcode);
          case A_LEN2: {
              if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF.");
              int paylen=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; // including itself
              if ((paylen<2)||(ctx->srcp>ctx->srcc-paylen)) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT2: {
              if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=2;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT3: {
              if (ctx->srcp>ctx->srcc-3) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=3;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT5: {
              if (ctx->srcp>ctx->srcc-5) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=5;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_FOUR_PLUS_N: {
              if (ctx->srcp>ctx->srcc-4) return pict_err(ctx,"Unexpected EOF.");
              int paylen=(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3];
              ctx->srcp+=4;
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          default: return pict_err(ctx,"%d/%d: Unknown PICT opcode 0x%02x.",ctx->srcp,ctx->srcc,opcode);
        }
      } break;
  }
  return 0;
}

/* Decode all, in context.
 */
 
static int pict_decode_inner(struct pict_decoder *ctx) {

  /* File starts with a 10-byte header, which tells us the final image bounds.
   */
  if (ctx->srcp>ctx->srcc-10) return pict_err(ctx,"Unexpected EOF.");
  ctx->srcp+=2; // First two bytes are file length. I doubt we need that.
  int boundst=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  int boundsl=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  int boundsb=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  int boundsr=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
  if ((boundst>=boundsb)||(boundsl>=boundsr)) return pict_err(ctx,"Impossible PICT bounds %d,%d,%d,%d",boundst,boundsl,boundsr,boundsb);
  ctx->x0=boundsl;
  ctx->y0=boundst;
  if (!(ctx->pixmap=pixmap_new(boundsr-boundsl,boundsb-boundst))) return -1;
  
  /* Process commands v1ly until we find an upgrade to v2 -- break and fall thru at that point.
   * Most PICT should upgrade; v2 was introduced around MacOS 4.
   */
  for (;;) {
    if (ctx->srcp>=ctx->srcc) break;
    int cmd=ctx->src[ctx->srcp++];
    if (cmd==PICT_OpEndPic) {
      ctx->srcp=ctx->srcc;
      break;
    }
    if (cmd==PICT_VersionOp) {
      if (ctx->srcp>=ctx->srcc) return pict_err(ctx,"Unexpected EOF in VersionOp.");
      int version=ctx->src[ctx->srcp++];
      if (version==1) continue; // Cool, already doing that.
      if (version==2) break; // Break this loop and read the rest versiontwofully.
      return pict_err(ctx,"Unsupported PICT version %d.",version);
    }
    if (pict_decode_command(ctx,cmd,1)<0) return pict_err(ctx,"Error processing PICT command 0x%02x.",cmd);
  }
  
  /* If there's any content left, decode the rest as version 2.
   * It's basically the same thing, except opcodes are 2 bytes and aligned on 2-byte boundaries.
   */
  for (;;) {
    if (ctx->srcp&1) ctx->srcp++;
    if (ctx->srcp>=ctx->srcc) break;
    if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF reading PICT opcode.");
    int cmd=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1];
    ctx->srcp+=2;
    if (cmd==PICT_OpEndPic) {
      ctx->srcp=ctx->srcc;
      break;
    }
    if (pict_decode_command(ctx,cmd,2)<0) return pict_err(ctx,"Error processing PICT command 0x%02x.",cmd);
  }
  
  /* Issue a warning if there were no CopyBits commands.
   */
  if (!ctx->pixmapc) {
    fprintf(stderr,"%s:WARNING: No CopyBits commands. This PICT might have been only vector commands, which we don't support.\n",ctx->refname);
  }
  return 0;
}

/* Decode PICT, public entry point.
 */
 
int pict_decode(
  struct pixmap **dstpp,
  const void *src,int srcc,
  const char *refname
) {
  struct pict_decoder ctx={
    .src=src,
    .srcc=srcc,
    .refname=refname,
  };
  int err=pict_decode_inner(&ctx);
  if ((err<0)||!ctx.pixmap) {
    err=pict_err(&ctx,"Unspecified error decoding PICT.");
    pict_decoder_cleanup(&ctx);
    return err;
  }
  *dstpp=ctx.pixmap; // yoink
  ctx.pixmap=0;
  pict_decoder_cleanup(&ctx);
  return 0;
}

#if 0 /*XXX old do-everything api */
/* Delete pixmap.
 */
 
void pict_pixmap_del(struct pict_pixmap *pixmap) {
  if (!pixmap) return;
  if (pixmap->v) free(pixmap->v);
  if (pixmap->ctab) free(pixmap->ctab);
  free(pixmap);
}

/* New pixmap.
 */

struct pict_pixmap *pict_pixmap_new(int w,int h,int pixelsize) {
  if ((w<1)||(w>0x7fff)) return 0;
  if ((h<1)||(h>0x7fff)) return 0;
  if ((pixelsize!=1)&&(pixelsize!=2)&&(pixelsize!=4)&&(pixelsize!=8)&&(pixelsize!=16)&&(pixelsize!=32)) return 0;
  int stride=(w*pixelsize+7)>>3;
  if (stride>INT_MAX/h) return 0;
  int imglen=stride*h;
  struct pict_pixmap *pixmap=calloc(1,sizeof(struct pict_pixmap));
  if (!pixmap) return 0;
  if (!(pixmap->v=calloc(stride,h))) {
    free(pixmap);
    return 0;
  }
  pixmap->w=w;
  pixmap->h=h;
  pixmap->stride=stride;
  pixmap->pixelsize=pixelsize;
  return pixmap;
}

/* Require ctab.
 */

int pict_pixmap_require_ctab(struct pict_pixmap *pixmap) {
  if (!pixmap) return -1;
  if (pixmap->pixelsize>8) return -1;
  int reqc=1<<pixmap->pixelsize;
  if (reqc<=pixmap->ctabc) return 0;
  void *nv=realloc(pixmap->ctab,reqc*3);
  if (!nv) return -1;
  memset(nv,0,reqc*3);
  pixmap->ctab=nv;
  pixmap->ctabc=reqc;
  return 0;
}

/* Decoder context.
 */
 
struct pict_context {
  const uint8_t *src;
  int srcc;
  int srcp;
  const char *refname;
  int logged;
  struct pict_pixmap *pixmap;
  int rowBytes; // Not necessarily (pixmap->stride).
};

static void pict_context_cleanup(struct pict_context *ctx) {
  pict_pixmap_del(ctx->pixmap);
}

/* Logging.
 */
 
static int pict_err(struct pict_context *ctx,const char *fmt,...) {
  if (ctx->logged) return -2;
  if (!ctx->refname) return -1;
  ctx->logged=1;
  va_list vargs;
  va_start(vargs,fmt);
  char msg[256];
  int msgc=vsnprintf(msg,sizeof(msg),fmt,vargs);
  if ((msgc<1)||(msgc>sizeof(msg))) msgc=0;
  fprintf(stderr,"%s:ERROR: %.*s\n",ctx->refname,msgc,msg);
  return -2;
}

/* Confirm we have input, then eat it.
 */
 
static int pict_eat_arg(struct pict_context *ctx,int c) {
  if ((c<0)||(ctx->srcp>ctx->srcc-c)) return pict_err(ctx,"Unexpected EOF.");
  ctx->srcp+=c;
  return 0;
}

/* CopyBits content: PackBits rowwise.
 * Return length consumed.
 * Wikipedia does a good job explaining the algorithm: https://en.wikipedia.org/wiki/PackBits
 */
 
static int pict_copybits_packed_row(struct pict_context *ctx,int dsty,const uint8_t *src,int srcc) {
  if ((dsty<0)||(dsty>=ctx->pixmap->h)) {
    if (ctx->refname) fprintf(stderr,"%s:WARNING: Excess pixel data.\n",ctx->refname);
    return 0;
  }
  uint8_t *dst=((uint8_t*)(ctx->pixmap->v))+dsty*ctx->pixmap->stride;
  int dstc=ctx->pixmap->stride;
  int dstp=0;
  int srcp=0;
  while (srcp<srcc) {
    uint8_t lead=src[srcp++];
    if (lead>0x80) { // Repeat the next byte.
      if (srcp>=srcc) return pict_err(ctx,"Unexpected EOF.");
      uint8_t v=src[srcp++];
      int c=257-lead;
      if (dstp>dstc-c) c=dstc-dstp;
      for (;c-->0;dstp++) dst[dstp]=v;
    } else if (lead==0x80) { // Noop. Why?
    } else { // 1+n literal bytes.
      int c=lead+1;
      if (srcp>srcc-c) return pict_err(ctx,"Unexpected EOF.");
      int cpc=c;
      if (dstp>dstc-cpc) cpc=dstc-dstp;
      memcpy(dst+dstp,src+srcp,cpc);
      dstp+=cpc;
      srcp+=c;
    }
  }
  return 0;
}
 
static int pict_copybits_packed(struct pict_context *ctx,const uint8_t *src,int srcc) {
  int srcp=0,dsty=0;
  int longlen=(ctx->rowBytes>250);
  for (;;) {
    int rowlen;
    if (longlen) {
      if (srcp>srcc-2) return pict_err(ctx,"Unexpected EOF in packed pixels.");
      rowlen=(src[srcp]<<8)|src[srcp+1];
      srcp+=2;
    } else {
      if (srcp>=srcc) return pict_err(ctx,"Unexpected EOF in packed pixels.");
      rowlen=src[srcp++];
    }
    if (!rowlen) return srcp; // Stop at the first zero-length row.
    if (srcp>srcc-rowlen) return pict_err(ctx,"Unexpected EOF in packed pixel data.");
    if (pict_copybits_packed_row(ctx,dsty,src+srcp,rowlen)<0) return pict_err(ctx,"Failed to decode packed pixels.");
    srcp+=rowlen;
    dsty++;
    if (dsty>=ctx->pixmap->h) return srcp;
  }
}

/* CopyBits content: Raw pixels.
 * Return length consumed.
 */
 
static int pict_copybits_unpacked(struct pict_context *ctx,const uint8_t *src,int srcc) {
  int expect=ctx->rowBytes*ctx->pixmap->h;
  if (expect>srcc) return pict_err(ctx,"Unexpected EOF in pixels. expect=%d actual=%d",expect,srcc);
  // Copy rowwise in case the strides are different.
  uint8_t *dstrow=ctx->pixmap->v;
  int yi=ctx->pixmap->h;
  for (;yi-->0;dstrow+=ctx->pixmap->stride,src+=ctx->rowBytes) {
    memcpy(dstrow,src,ctx->pixmap->stride);
  }
  return expect;
}

/* CopyBits content: 32-bit pixels stored as 24.
 * Return length consumed.
 */
 
static int pict_copybits_unpad(struct pict_context *ctx,const uint8_t *src,int srcc) {
  return pict_err(ctx,"TODO %s [%s:%d] srcc=%d",__func__,__FILE__,__LINE__,srcc);//TODO
}

/* CopyBits content: 16-bit RLE.
 * Return length consumed.
 * This is documented in Inside Macintosh: Imaging With QuickDraw.
 * (Why they didn't deign to explain the 8-bit version there will remain a mystery...)
 * Same idea as rowwise PackBits but:
 *  - Data words are 16 bits, not 8.
 *  - Row length word is 16 bits if the width is over 250.
 */
 
static int pict_copybits_rle16_row(struct pict_context *ctx,int dsty,const uint8_t *src,int srcc) {
  if ((dsty<0)||(dsty>=ctx->pixmap->h)) {
    if (ctx->refname) fprintf(stderr,"%s:WARNING: Excess pixel data.\n",ctx->refname);
    return 0;
  }
  uint8_t *dst=((uint8_t*)(ctx->pixmap->v))+dsty*ctx->pixmap->stride;
  int dstc=ctx->pixmap->stride;
  int dstp=0;
  int srcp=0;
  while (srcp<srcc) {
    uint8_t lead=src[srcp++];
    if (lead>0x80) { // Repeat the next word.
      if (srcp>srcc-2) return pict_err(ctx,"Unexpected EOF.");
      uint8_t vhi=src[srcp++];
      uint8_t vlo=src[srcp++];
      int c=257-lead;
      if (dstp>dstc-c) c=dstc-dstp;
      while (c-->0) {
        dst[dstp++]=vhi;
        dst[dstp++]=vlo;
      }
    } else if (lead==0x80) { // Noop. Why?
    } else { // 1+n literal bytes.
      int c=lead+1;
      c<<=1;
      if (srcp>srcc-c) return pict_err(ctx,"Unexpected EOF.");
      int cpc=c;
      if (dstp>dstc-cpc) cpc=dstc-dstp;
      memcpy(dst+dstp,src+srcp,cpc);
      dstp+=cpc;
      srcp+=c;
    }
  }
  return 0;
}
 
static int pict_copybits_rle16(struct pict_context *ctx,const uint8_t *src,int srcc) {
  /**
  int dumpc=srcc;
  //if (dumpc>256) dumpc=256;
  unmac_dump_hex(src,dumpc,"rle16");
  //return pict_err(ctx,"TODO %s [%s:%d] srcc=%d",__func__,__FILE__,__LINE__,srcc);//TODO
  /**/
  
  /* bandit-exe:PICT:140-dot is a tiny 1x3 image.
   * Its header looks just like 152-pause_buttons except the dimensions.
   * Data is this: 63 18 00 00 35 ad 00 ff
   * Reading with no RLE or row-length bytes, it checks out.
   * But I don't see anything in the header indicating that compression is turned off.
   * How are we supposed to know that??? Is it some magic like the >250 rule?
   * For now I'm going to assume that this is a special case applying only to width=1 images. TODO Find more test data for narrow images.
   */
  if (ctx->pixmap->w==1) {
    int srcp=0,dsty=0;
    uint8_t *dstp=ctx->pixmap->v;
    for (;dsty<ctx->pixmap->h;dsty++,dstp+=ctx->pixmap->stride) {
      if (srcp>srcc-2) return pict_err(ctx,"Unexpected EOF.");
      dstp[0]=src[srcp++];
      dstp[1]=src[srcp++];
    }
    return srcp;
  }
  
  
  int srcp=0,dsty=0;
  int longlen=(ctx->rowBytes>250);
  for (;;) {
    int rowlen;
    if (longlen) {
      if (srcp>srcc-2) return pict_err(ctx,"Unexpected EOF in rle16 pixels.");
      rowlen=(src[srcp]<<8)|src[srcp+1];
      srcp+=2;
    } else {
      if (srcp>=srcc) return pict_err(ctx,"Unexpected EOF in rle16 pixels.");
      rowlen=src[srcp++];
    }
    //fprintf(stderr,"dsty=%d/%d rowlen=%d\n",dsty,ctx->pixmap->h,rowlen);
    if (!rowlen) return srcp;
    if (srcp>srcc-rowlen) return pict_err(ctx,"Unexpected EOF in rle16 pixels.");
    if (pict_copybits_rle16_row(ctx,dsty,src+srcp,rowlen)<0) return pict_err(ctx,"Failed to decode packed pixels.");
    srcp+=rowlen;
    dsty++;
    if (dsty>=ctx->pixmap->h) return srcp;
  }
}

/* CopyBits content: 32-bit RLE.
 * Return length consumed.
 */
 
static int pict_copybits_rle32(struct pict_context *ctx,const uint8_t *src,int srcc) {
  return pict_err(ctx,"TODO %s [%s:%d] srcc=%d",__func__,__FILE__,__LINE__,srcc);//TODO
}

/* Decode one of the six CopyBits-ish commands.
 * Every PICT we handle must have exactly one, and it's our whole output.
 * (opcode) is probably just for logging; caller breaks it out into three flags (packed,colortable,region).
 */
 
static int pict_copybits(struct pict_context *ctx,int opcode,int packed,int colortable,int region) {
  if (ctx->pixmap) return pict_err(ctx,"PICT file contains multiple pixmaps. We require exactly one.");
  const uint8_t *SRC=ctx->src+ctx->srcp;
  int srcc=ctx->srcc-ctx->srcp;
  int srcp=0;
  
  /* I don't see this documented anywhere, but it seems that the first field, (u32 baseAddr),
   * is present for DirectBitsRect but not for PackBitsRect.
   * It's ok, I guess, at least we don't need that field and can skip it.
   */
  if ((opcode==0x9a)||(opcode==0x9b)) {
    if (srcp>srcc-4) return pict_err(ctx,"Unexpected EOF.");
    srcp+=4;
  }
  
  /* All variations begin with a 48-byte header.
   */
  if (srcp>srcc-46) return pict_err(ctx,"Unexpected EOF in CopyBits header.");
  int rowBytes=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int boundst=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int boundsl=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int boundsb=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int boundsr=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int pmVersion=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int packType=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int packSize=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  int hRes=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4; // u16.16
  int vRes=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4; // u16.16
  int pixelType=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int pixelSize=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int cmpCount=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int cmpSize=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int planeBytes=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  int pmTable=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  int pmReserved=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  ctx->rowBytes=rowBytes&0x3fff;
  /**/
  fprintf(stderr,"Read PixMap header, opcode 0x%02x:\n",opcode);
  fprintf(stderr,"    rowBytes: %d | 0x%04x\n",rowBytes&0x3fff,rowBytes&0xc000);
  fprintf(stderr,"      bounds: %d,%d,%d,%d (t,l,b,r)\n",boundst,boundsl,boundsb,boundsr);
  fprintf(stderr,"   pmVersion: %d\n",pmVersion);
  fprintf(stderr,"    packType: %d\n",packType);
  fprintf(stderr,"    packSize: %d\n",packSize);
  fprintf(stderr,"         res: %08x,%08x (u16.16)\n",hRes,vRes);
  fprintf(stderr,"   pixelType: %d (%s)\n",pixelType,(pixelType==0)?"index":(pixelType==16)?"direct":"???");
  fprintf(stderr,"   pixelSize: %d\n",pixelSize);
  fprintf(stderr,"    cmpCount: %d\n",cmpCount);
  fprintf(stderr,"     cmpSize: %d\n",cmpSize);
  fprintf(stderr,"  planeBytes: %d\n",planeBytes);
  fprintf(stderr,"     pmTable: 0x%08x\n",pmTable);
  fprintf(stderr,"  pmReserved: 0x%08x\n",pmReserved);
  /**/
  //TODO Validate.
  
  /* Allocate the pixmap.
   */
  if (!(ctx->pixmap=pict_pixmap_new(boundsr-boundsl,boundsb-boundst,pixelSize))) {
    return pict_err(ctx,"Failed to allocate pixmap. bounds=%d,%d,%d,%d pixelsize=%d",boundst,boundsl,boundsb,boundsr,pixelSize);
  }
  
  /* Color table.
   */
  if (colortable) {
    if (srcp>srcc-8) return pict_err(ctx,"Unexpected EOF in CopyBits color table.");
    int ctSeed=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
    int ctFlags=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
    int ctSize=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
    ctSize+=1;
    if (srcp>srcc-ctSize*8) return -1; // yes a whopping 8 bytes per color.
    if (pixelSize<=8) { // Don't allocate ctab for direct pixels. Shouldn't happen to begin with.
      if (pict_pixmap_require_ctab(ctx->pixmap)<0) return pict_err(ctx,"Failed to allocate ctab.");
      uint8_t *dst=ctx->pixmap->ctab;
      const uint8_t *ct=SRC+srcp;
      int cpc=ctSize;
      if (cpc>ctx->pixmap->ctabc) cpc=ctx->pixmap->ctabc;
      for (;cpc-->0;ct+=8,dst+=3) {
        dst[0]=ct[2];
        dst[1]=ct[4];
        dst[2]=ct[6];
      }
    }
    srcp+=ctSize*8;
  }
  
  /* srcRect, dstRect, mode
   */
  if (srcp>srcc-18) return pict_err(ctx,"Unexpected EOF in CopyBits geometry.");
  int srct=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int srcl=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int srcb=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int srcr=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int dstt=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int dstl=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int dstb=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int dstr=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int mode=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  fprintf(stderr,"srcRect=%d,%d,%d,%d dstRect=%d,%d,%d,%d mode=%d\n",srct,srcl,srcb,srcr,dstt,dstl,dstb,dstr,mode);
  /*if ((srct!=boundst)||(srcl!=boundsl)||(dstt!=boundst)||(dstl!=boundsl)||(srcb!=boundsb)||(srcr!=boundsr)||(dstb!=boundsb)||(dstr!=boundsr)) {
    // Not sure that this needs to be fatal, but I'm also not sure how to handle it. Hopefully we find some test data that does it.
    // Got some: unpacked/bandit-exe/PICT/135:ERROR: CopyBit ranges don't match the pixmap. bounds=0,0,32,71; src=0,0,32,64; dst=0,0,32,64
    // unpacked/bandit-exe/PICT/132:ERROR: CopyBit ranges don't match the pixmap. bounds=32,0,64,39; src=32,0,64,32; dst=32,0,64,32
    // unpacked/bandit-exe/PICT/134:ERROR: CopyBit ranges don't match the pixmap. bounds=96,64,128,103; src=96,64,128,96; dst=96,64,128,96
    // unpacked/bandit-exe/PICT/131:ERROR: CopyBit ranges don't match the pixmap. bounds=0,0,32,39; src=0,0,32,32; dst=0,0,32,32
    // unpacked/bandit-exe/PICT/136:ERROR: CopyBit ranges don't match the pixmap. bounds=32,32,96,71; src=32,32,96,64; dst=32,32,96,64
    // unpacked/bandit-exe/PICT/130:ERROR: CopyBit ranges don't match the pixmap. bounds=0,32,32,64; src=0,32,32,64; dst=0,32,32,64
    // unpacked/bandit-exe/PICT/133:ERROR: CopyBit ranges don't match the pixmap. bounds=32,32,64,64; src=32,32,64,64; dst=32,32,64,64
    // ...ok. So sometimes I get bounds.width == (src,dst).width + 7. That exactly, and nothing else.
    // Let's just roll with it and see what happens.
    //TODO It's not ideal. There's garbage in my right margins. Clearly we need to crop the image, in these cases.
    // But more broadly, what would the rule be? I don't know. Leaving as is.
    return pict_err(ctx,
      "CopyBit ranges don't match the pixmap. bounds=%d,%d,%d,%d; src=%d,%d,%d,%d; dst=%d,%d,%d,%d",
      boundst,boundsl,boundsb,boundsr,
      srct,srcl,srcb,srcr,
      dstt,dstl,dstb,dstr
    );
  }*/
  
  /* Region.
   * We're not going to use it, just measure and skip.
   */
  if (region) {
    if (srcp>srcc-2) return pict_err(ctx,"Unexpected EOF.");
    int paylen=(SRC[srcp]<<8)|SRC[srcp+1]; // Including itself.
    if ((paylen<2)||(srcp>srcc-paylen)) return pict_err(ctx,"Unexpected EOF.");
    srcp+=paylen;
  }
  
  /* Unpack pixels.
   */
  int err=-1;
  switch (packType) {
    // TODO bandit-exe only contains packed and rle16. Find test cases for the other 3.
    // 1(unpacked): All cicn from that same file hit it.
    case 0: { // "default". This means rowwise PackBits for the two "Pack" opcodes. Not sure for the rest.
        if (packed) err=pict_copybits_packed(ctx,SRC+srcp,srcc-srcp);
        else err=pict_copybits_unpacked(ctx,SRC+srcp,srcc-srcp);
      } break;
    case 1: err=pict_copybits_unpacked(ctx,SRC+srcp,srcc-srcp); break;
    case 2: err=pict_copybits_unpad(ctx,SRC+srcp,srcc-srcp); break;
    case 3: err=pict_copybits_rle16(ctx,SRC+srcp,srcc-srcp); break;
    case 4: err=pict_copybits_rle32(ctx,SRC+srcp,srcc-srcp); break;
    default: return pict_err(ctx,"Unsupported packType %d.",packType);
  }
  if (err<0) return pict_err(ctx,"Error unpacking pixels.");
  srcp+=err;
  
  ctx->srcp+=srcp;
  return 0;
}

/* Decode one command.
 * Caller reads the opcode first.
 */
 
static int pict_decode_command(struct pict_context *ctx,int opcode,int version) {
  //fprintf(stderr,"%s @%d/%d 0x%04x (%d)\n",__func__,ctx->srcp,ctx->srcc,opcode,version);
  switch (opcode) {
  
    /* The 6 CopyBits variations.
     * These are the things we're really interested in.
     */
    case PICT_BitsRect: return pict_copybits(ctx,opcode,0,1,0);
    case PICT_BitsRgn: return pict_copybits(ctx,opcode,0,1,1);
    case PICT_PackBitsRect: return pict_copybits(ctx,opcode,1,1,0);
    case PICT_PackBitsRgn: return pict_copybits(ctx,opcode,1,1,1);
    case PICT_DirectBitsRect: return pict_copybits(ctx,opcode,1,0,0);
    case PICT_DirectBitsRgn: return pict_copybits(ctx,opcode,1,0,1);
    
    /* Remaining known commands with opcodes outside 0..0xff.
     */
    case PICT_Version: return pict_eat_arg(ctx,2);
    case PICT_HeaderOp: return pict_eat_arg(ctx,24);
    case PICT_CompressedQuickTime:
    case PICT_UncompressedQuickTime: {
        if (ctx->srcp>ctx->srcc-4) return pict_err(ctx,"Unexpected EOF.");
        int paylen=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3];
        ctx->srcp+=4;
        if ((paylen<0)||(ctx->srcp>ctx->srcc-paylen)) return pict_err(ctx,"Unexpected EOF.");
        ctx->srcp+=paylen;
      } return 0;
      
    /* Anything else in 0..255, look it up. Outside that range, fail immediately.
     */
    default: {
        if ((opcode<0)||(opcode>0xff)) return pict_err(ctx,"%d/%d Unknown PICT opcode 0x%04x.",ctx->srcp,ctx->srcc,opcode);
        int a=pict_arglenv[opcode];
        if (a>=0) return pict_eat_arg(ctx,a);
        switch (a) {
          case A_X: return pict_err(ctx,"%d/%d Unknown PICT opcode 0x%02x.",ctx->srcp,ctx->srcc,opcode);
          case A_LEN2: {
              if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF.");
              int paylen=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; // including itself
              if ((paylen<2)||(ctx->srcp>ctx->srcc-paylen)) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT2: {
              if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=2;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT3: {
              if (ctx->srcp>ctx->srcc-3) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=3;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_TEXT5: {
              if (ctx->srcp>ctx->srcc-5) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=5;
              int paylen=ctx->src[ctx->srcp-1];
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          case A_FOUR_PLUS_N: {
              if (ctx->srcp>ctx->srcc-4) return pict_err(ctx,"Unexpected EOF.");
              int paylen=(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3];
              ctx->srcp+=4;
              if (ctx->srcp>ctx->srcc-paylen) return pict_err(ctx,"Unexpected EOF.");
              ctx->srcp+=paylen;
            } break;
          default: return pict_err(ctx,"%d/%d: Unknown PICT opcode 0x%02x.",ctx->srcp,ctx->srcc,opcode);
        }
      } break;
  }
  return 0;
}

/* Decode in context.
 */
 
static int pict_decode_inner(struct pict_context *ctx) {

  /* File starts with a 10-byte header, which we don't actually use.
   */
  {
    if (ctx->srcp>ctx->srcc-10) return pict_err(ctx,"Unexpected EOF in PICT header.");
    int filesize=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int boundst=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int boundsl=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int boundsb=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    int boundsr=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1]; ctx->srcp+=2;
    fprintf(stderr,"%s: Dimensions per header: %d,%d,%d,%d\n",ctx->refname,boundst,boundsl,boundsb,boundsr);
  }
  
  /* Process commands assuming version 1, ie 1 byte opcode.
   * Fall out if we find an upgrade to version 2.
   */
  for (;;) {
    if (ctx->srcp>=ctx->srcc) break;
    int cmd=ctx->src[ctx->srcp++];
    if (cmd==PICT_OpEndPic) {
      ctx->srcp=ctx->srcc;
      break;
    }
    if (cmd==PICT_VersionOp) {
      if (ctx->srcp>=ctx->srcc) return pict_err(ctx,"Unexpected EOF in VersionOp.");
      int version=ctx->src[ctx->srcp++];
      if (version==1) continue; // Cool, already doing that.
      if (version==2) break; // Break this loop and read the rest versiontwofully.
      return pict_err(ctx,"Unsupported PICT version %d.",version);
    }
    if (pict_decode_command(ctx,cmd,1)<0) return pict_err(ctx,"Error processing PICT command 0x%02x.",cmd);
  }
  
  /* If there's any content left, decode the rest as version 2.
   * It's basically the same thing, except opcodes are 2 bytes and aligned on 2-byte boundaries.
   */
  for (;;) {
    if (ctx->srcp&1) ctx->srcp++;
    if (ctx->srcp>=ctx->srcc) break;
    if (ctx->srcp>ctx->srcc-2) return pict_err(ctx,"Unexpected EOF reading PICT opcode.");
    int cmd=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1];
    ctx->srcp+=2;
    if (cmd==PICT_OpEndPic) {
      ctx->srcp=ctx->srcc;
      break;
    }
    if (pict_decode_command(ctx,cmd,2)<0) return pict_err(ctx,"Error processing PICT command 0x%02x.",cmd);
    /**
    if (ctx->pixmap) {
      fprintf(stderr,"%s:%d: We got a pixmap so stopping here whether done or not\n",__FILE__,__LINE__);//XXX Better to not do this, so we can sensibly fail when multiple.
      break;
    }
    /**/
  }
  
  /* If we didn't acquire a pixmap, fail.
   */
  if (!ctx->pixmap) return pict_err(ctx,"PICT file does not contain any CopyBits commands. We don't do vector graphics.");
  
  return 0;
}

/* Decode PICT, public entry point.
 */

struct pict_pixmap *pict_decode(const void *src,int srcc,const char *refname) {
  struct pict_context ctx={
    .src=src,
    .srcc=srcc,
    .refname=refname,
  };
  int err=pict_decode_inner(&ctx);
  if ((err<0)||!ctx.pixmap) {
    pict_err(&ctx,"Unspecified error decoding PICT.");
    pict_context_cleanup(&ctx);
    return 0;
  }
  struct pict_pixmap *pixmap=ctx.pixmap; // yoink
  ctx.pixmap=0;
  pict_context_cleanup(&ctx);
  return pixmap;
}

/* Decode cicn.
 * XXX We get a sensible header but nothing else works. Come back here when I have the patience.
 */

struct pict_pixmap *cicn_decode(const void *src,int srcc,const char *refname) {
  return 0;//XXX
  struct pict_context ctx={
    .src=src,
    .srcc=srcc,
    .refname=refname,
  };
  int err=-1;
  {
    err=pict_copybits(&ctx,0x9a,0,1,0);
  }
  if ((err<0)||!ctx.pixmap) {
    pict_err(&ctx,"Unspecified error decoding PICT.");
    pict_context_cleanup(&ctx);
    return 0;
  }
  struct pict_pixmap *pixmap=ctx.pixmap; // yoink
  ctx.pixmap=0;
  pict_context_cleanup(&ctx);
  return pixmap;
}
#endif
