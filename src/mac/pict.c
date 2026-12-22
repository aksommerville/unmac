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
