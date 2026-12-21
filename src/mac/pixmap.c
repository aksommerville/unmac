#include "pixmap.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <stdarg.h>

/* Delete live pixmap.
 */

void pixmap_del(struct pixmap *pixmap) {
  if (!pixmap) return;
  if (pixmap->v) free(pixmap->v);
  free(pixmap);
}

/* New pixmap, allocate and zero pixels.
 */

struct pixmap *pixmap_new(int w,int h) {
  if ((w<1)||(w>0x7fff)||(h<1)||(h>0x7fff)) return 0;
  struct pixmap *pixmap=calloc(1,sizeof(struct pixmap));
  if (!pixmap) return 0;
  if (!(pixmap->v=calloc(w*4,h))) {
    free(pixmap);
    return 0;
  }
  pixmap->w=w;
  pixmap->h=h;
  return pixmap;
}

/* Copy bits.
 */

void pixmap_blit(
  struct pixmap *dst,
  const struct pixmap *src,
  int dstx,int dsty,
  int srcx,int srcy,
  int w,int h
) {
  if (!dst||!src) return;
  
  // Clip aggressively.
  if (dstx<0) { w+=dstx; srcx-=dstx; dstx=0; }
  if (dsty<0) { h+=dsty; srcy-=dsty; dsty=0; }
  if (srcx<0) { w+=srcx; dstx-=srcx; srcx=0; }
  if (srcy<0) { h+=srcy; dsty-=srcy; srcy=0; }
  if (dstx>dst->w-w) w=dst->w-dstx;
  if (dsty>dst->h-h) h=dst->h-dsty;
  if (srcx>src->w-w) w=src->w-srcx;
  if (srcy>src->h-h) h=src->h-srcy;
  if ((w<1)||(h<1)) return;
  
  // The copy itself is dead simple. Just check alpha.
  uint32_t *dstrow=dst->v+dsty*dst->w+dstx;
  const uint32_t *srcrow=src->v+srcy*src->w+srcx;
  int cpc=w<<2;
  int yi=h;
  for (;yi-->0;dstrow+=dst->w,srcrow+=src->w) {
    uint32_t *dstp=dstrow;
    const uint32_t *srcp=srcrow;
    int xi=w;
    for (;xi-->0;dstp++,srcp++) {
      if ((*srcp)&0xff000000) *dstp=*srcp; // We assume that it's either 0 or 255, and copy alpha as-is.
    }
  }
}

/* Decoder context.
 */
 
struct pixmap_decoder {
  const uint8_t *src;
  int srcc;
  int srcp;
  int sfmt;
  const char *refname; // Nonzero to enable logging.
  int logged; // If nonzero, an error has been logged. Don't log another.
  struct pixmap *pixmap; // Starts null.
};

static void pixmap_decoder_cleanup(struct pixmap_decoder *decoder) {
  pixmap_del(decoder->pixmap);
}

/* Logging.
 */
 
static int pixmap_err(struct pixmap_decoder *ctx,const char *fmt,...) {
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

/* Expand one row of straight pixel data to RGBA.
 */
 
static void pixmap_expand_row(uint8_t *dst,const uint8_t *src,int w,int pixelsize) {
  switch (pixelsize) {
    case 1: {
        uint8_t mask=0x80;
        int xi=w; for (;xi-->0;dst+=4) {
          if ((*src)&mask) dst[0]=dst[1]=dst[2]=0x00; // Beware, 1 means black and 0 white.
          else dst[0]=dst[1]=dst[2]=0xff;
          dst[3]=0xff;
          if (mask==0x01) {
            mask=0x80;
            src++;
          } else {
            mask>>=1;
          }
        }
      } break;
    case 2: { // Treating 2-bit as gray because I don't know if there even is a standard 2-bit palette.
        int shift=6;
        int xi=w; for (;xi-->0;dst+=4) {
          int v=((*src)>>shift)&3;
          v|=v<<2; v|=v<<4;
          dst[0]=dst[1]=dst[2]=v;
          dst[3]=0xff;
          if (shift==0) {
            shift=3;
            src++;
          } else {
            shift-=2;
          }
        }
      } break;
    case 4: {
        int shift=4;
        int xi=w; for (;xi-->0;dst+=4) {
          int p=((*src)>>shift)&15;
          p*=3;
          dst[0]=mac_ctab_4[p++];
          dst[1]=mac_ctab_4[p++];
          dst[2]=mac_ctab_4[p++];
          dst[3]=0xff;
          if (!shift) {
            shift=4;
            src++;
          } else {
            shift=0;
          }
        }
      } break;
    case 8: {
        int xi=w; for (;xi-->0;dst+=4,src++) {
          int p=*src;
          p*=3;
          dst[0]=mac_ctab_8[p++];
          dst[1]=mac_ctab_8[p++];
          dst[2]=mac_ctab_8[p++];
          dst[3]=0xff;
        }
      } break;
    case 16: {
        int xi=w; for (;xi-->0;dst+=4,src+=2) {
          int rgb16=(src[0]<<8)|src[1];
          // 16-bit PICT pixels are xrgb1555 (after reading in the native, big-endian, byte order).
          int r=(rgb16&0x7c00)>>7; r|=r>>5;
          int g=(rgb16&0x03e0)>>2; g|=g>>5;
          int b=(rgb16&0x001f)<<3; b|=b>>5;
          dst[0]=r;
          dst[1]=g;
          dst[2]=b;
          dst[3]=0xff;
        }
      } break;
    case 32: {
        int xi=w; for (;xi-->0;dst+=4,src+=4) {
          dst[0]=src[0]; // TODO confirm rgb order
          dst[1]=src[1];
          dst[2]=src[2];
          dst[3]=0xff; // Extra byte in pixmap is garbage, not alpha.
        }
      } break;
  }
}

static void pixmap_expand_row_mask(uint8_t *dst,const uint8_t *src,const uint8_t *mask,int w,int pixelsize) {
  switch (pixelsize) {
    case 1: {
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4) {
          dst[3]=0xff;
          if (!((*mask)&bit)) dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          else if ((*src)&bit) dst[0]=dst[1]=dst[2]=0x00; // Beware, 1 means black and 0 white.
          else dst[0]=dst[1]=dst[2]=0xff;
          if (bit==0x01) {
            bit=0x80;
            src++;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 2: { // Treating 2-bit as gray because I don't know if there even is a standard 2-bit palette.
        uint8_t bit=0x80;
        int shift=6;
        int xi=w; for (;xi-->0;dst+=4) {
          if ((*mask)&bit) {
            int v=((*src)>>shift)&3;
            v|=v<<2; v|=v<<4;
            dst[0]=dst[1]=dst[2]=v;
            dst[3]=0xff;
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (shift==0) {
            shift=3;
            src++;
          } else {
            shift-=2;
          }
          if (bit==0x01) {
            bit=0x80;
            src++;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 4: {
        uint8_t bit=0x80;
        int shift=4;
        int xi=w; for (;xi-->0;dst+=4) {
          if ((*mask)&bit) {
            int p=((*src)>>shift)&15;
            p*=3;
            dst[0]=mac_ctab_4[p++];
            dst[1]=mac_ctab_4[p++];
            dst[2]=mac_ctab_4[p++];
            dst[3]=0xff;
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (!shift) {
            shift=4;
            src++;
          } else {
            shift=0;
          }
          if (bit==0x01) {
            bit=0x80;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 8: {
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4,src++) {
          if ((*mask)&bit) {
            int p=*src;
            p*=3;
            dst[0]=mac_ctab_8[p++];
            dst[1]=mac_ctab_8[p++];
            dst[2]=mac_ctab_8[p++];
            dst[3]=0xff;
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (bit==0x01) {
            bit=0x80;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 16: {
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4,src+=2) {
          if ((*mask)&bit) {
            int rgb16=(src[0]<<8)|src[1];
            // 16-bit PICT pixels are xrgb1555 (after reading in the native, big-endian, byte order).
            int r=(rgb16&0x7c00)>>7; r|=r>>5;
            int g=(rgb16&0x03e0)>>2; g|=g>>5;
            int b=(rgb16&0x001f)<<3; b|=b>>5;
            dst[0]=r;
            dst[1]=g;
            dst[2]=b;
            dst[3]=0xff;
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (bit==0x01) {
            bit=0x80;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 32: {
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4,src+=4) {
          if ((*mask)&bit) {
            dst[0]=src[0]; // TODO confirm rgb order
            dst[1]=src[1];
            dst[2]=src[2];
            dst[3]=0xff; // Extra byte in pixmap is garbage, not alpha.
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (bit==0x01) {
            bit=0x80;
            mask++;
          } else {
            bit>>=1;
          }
        }
      } break;
  }
}

/* Decode straight pixels, eg icons.
 */
 
static int pixmap_decode_straight(struct pixmap_decoder *ctx,int w,int h,int pixelsize,int mask) {
  
  /* Take some measurements and validate.
   * I assume strides have to be even, but might be misremembering that.
   * Shouldn't ever come up; this is only used for 8, 16, and 32 pixel icons.
   */
  if ((w<1)||(w>0x7fff)||(h<1)||(h>0x7fff)) return -1;
  switch (pixelsize) { case 1: case 2: case 4: case 8: case 16: case 32: break; default: return -1; }
  int bstride=(((w*pixelsize)+15)&~15)>>3;
  int bsize=bstride*h;
  int mstride=0,msize=0;
  if (mask) {
    mstride=((w+15)&~15)>>3;
    msize=mstride*h;
  }
  if (bsize+msize>ctx->srcc) return pixmap_err(ctx,
    "Expected %d bytes, found %d (bits=%d*%d, mask=%d*%d, w=%d, pixelsize=%d)\n",
    bsize+msize,ctx->srcc,bstride,h,bstride,h,w,pixelsize
  );
  
  /* Allocate the RGBA pixmap to hold it.
   * Then process it rowwise.
   * We're going to write it out bytewise, hence the cast to uint8_t.
   */
  if (!(ctx->pixmap=pixmap_new(w,h))) return -1;
  const uint8_t *bsrcrow=ctx->src;
  const uint8_t *msrcrow=bsrcrow+bsize;
  uint8_t *dstrow=(uint8_t*)ctx->pixmap->v;
  int dststride=ctx->pixmap->w<<2;
  int yi=h; for (;yi-->0;dstrow+=dststride,bsrcrow+=bstride,msrcrow+=mstride) {
    if (mask) pixmap_expand_row_mask(dstrow,bsrcrow,msrcrow,w,pixelsize);
    else pixmap_expand_row(dstrow,bsrcrow,w,pixelsize);
  }
  
  return 0;
}

/* Decode a cicn resource. Pixmap plus mask.
 */
 
static int pixmap_decode_cicn(struct pixmap_decoder *ctx) {
  return pixmap_err(ctx,"TODO %s",__func__);
}

static int pixmap_decode_sicn(struct pixmap_decoder *ctx) {
  return pixmap_err(ctx,"TODO %s",__func__);
}

/* Decode a PICT command.
 */
 
static int pixmap_decode_pixmap(struct pixmap_decoder *ctx,int packed,int ctab,int rgn) {
  return pixmap_err(ctx,"TODO %s (%d,%d,%d)",__func__,packed,ctab,rgn);
}

/* Decode in context.
 * Just a dispatch on (sfmt).
 */
 
static int pixmap_decode_inner(struct pixmap_decoder *ctx) {
  switch (ctx->sfmt) {
    case PIXMAP_SFMT_ICON: return pixmap_decode_straight(ctx,32,32,1,0);
    case PIXMAP_SFMT_cicn: return pixmap_decode_cicn(ctx);
    case PIXMAP_SFMT_ics4: return pixmap_decode_straight(ctx,16,16,4,0);
    case PIXMAP_SFMT_ics8: return pixmap_decode_straight(ctx,16,16,8,0);
    case PIXMAP_SFMT_icl4: return pixmap_decode_straight(ctx,32,32,4,0);
    case PIXMAP_SFMT_icl8: return pixmap_decode_straight(ctx,32,32,8,0);
    case PIXMAP_SFMT_ICN: return pixmap_decode_straight(ctx,32,32,1,1);
    case PIXMAP_SFMT_ics: return pixmap_decode_straight(ctx,16,16,1,1);
    case PIXMAP_SFMT_icns: return pixmap_err(ctx,"icns not yet supported"); // TODO What are these anyway?
    case PIXMAP_SFMT_CURS: return pixmap_err(ctx,"CURS not yet supported"); // TODO
    case PIXMAP_SFMT_PAT: return pixmap_decode_straight(ctx,8,8,1,0);
    case PIXMAP_SFMT_PAT_: return pixmap_err(ctx,"PAT# not yet supported"); // TODO Figure out format.
    case PIXMAP_SFMT_SICN: return pixmap_decode_sicn(ctx);
    case PIXMAP_SFMT_crsr: return pixmap_err(ctx,"crsr not yet supported"); // TODO Figure out format.
    case PIXMAP_SFMT_ppat: return pixmap_err(ctx,"ppat not yet supported"); // TODO Figure out format. Is it just a pixmap?
    case PIXMAP_SFMT_clut: return pixmap_err(ctx,"clut not yet supported"); // TODO Figure out format.
    case PIXMAP_SFMT_pltt: return pixmap_err(ctx,"pltt not yet supported"); // TODO Figure out format.
    case PIXMAP_SFMT_BitsRect: return pixmap_decode_pixmap(ctx,0,1,0);
    case PIXMAP_SFMT_BitsRgn: return pixmap_decode_pixmap(ctx,0,1,1);
    case PIXMAP_SFMT_PackBitsRect: return pixmap_decode_pixmap(ctx,1,1,0);
    case PIXMAP_SFMT_PackBitsRgn: return pixmap_decode_pixmap(ctx,1,1,1);
    case PIXMAP_SFMT_DirectBitsRect: return pixmap_decode_pixmap(ctx,0,0,0);
    case PIXMAP_SFMT_DirectBitsRgn: return pixmap_decode_pixmap(ctx,0,0,1);
    default: return pixmap_err(ctx,"Unknown format %d",ctx->sfmt);
  }
}

/* Decode, public entry point.
 */

int pixmap_decode(
  struct pixmap **result,
  const void *src,int srcc,
  int sfmt,
  const char *refname
) {
  struct pixmap_decoder ctx={
    .src=src,
    .srcc=srcc,
    .sfmt=sfmt,
    .refname=refname,
  };
  int err=pixmap_decode_inner(&ctx);
  if ((err<0)||!ctx.pixmap) {
    pixmap_err(&ctx,"Unspecified error decoding pixmap.");
    pixmap_decoder_cleanup(&ctx);
    return err;
  }
  *result=ctx.pixmap;
  ctx.pixmap=0;
  pixmap_decoder_cleanup(&ctx);
  return ctx.srcp;
}
