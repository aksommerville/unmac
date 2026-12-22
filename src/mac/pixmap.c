#include "unmac.h"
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
  uint8_t *ctab;
  int ctabc; // In entries. Length is n*3.
  int rowBytes; // Stride as reported at the start.
  uint8_t *rowbuf; // Single row in the encoded format, used transiently.
  int pixelSize;
};

static void pixmap_decoder_cleanup(struct pixmap_decoder *decoder) {
  pixmap_del(decoder->pixmap);
  if (decoder->ctab) free(decoder->ctab);
  if (decoder->rowbuf) free(decoder->rowbuf);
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

/* Primitives for reading binary data, with error checking.
 */
 
static int pixmap_skip(struct pixmap_decoder *ctx,int c) {
  if (c<1) return 0;
  if (ctx->srcp>ctx->srcc-c) return pixmap_err(ctx,"Unexpected EOF.");
  ctx->srcp+=c;
  return 0;
}

static int pixmap_require(struct pixmap_decoder *ctx,int c) {
  if (c<1) return 0;
  if (ctx->srcp>ctx->srcc-c) return pixmap_err(ctx,"Unexpected EOF.");
  return 0;
}

static inline int pixmap_u16(int *dst,struct pixmap_decoder *ctx) {
  if (ctx->srcp>ctx->srcc-2) return pixmap_err(ctx,"Unexpected EOF.");
  *dst=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1];
  ctx->srcp+=2;
  return 0;
}

static inline int pixmap_u32(int *dst,struct pixmap_decoder *ctx) {
  if (ctx->srcp>ctx->srcc-4) return pixmap_err(ctx,"Unexpected EOF.");
  *dst=(ctx->src[ctx->srcp]<<24)|(ctx->src[ctx->srcp+1]<<16)|(ctx->src[ctx->srcp+2]<<8)|ctx->src[ctx->srcp+3];
  ctx->srcp+=4;
  return 0;
}

/* Expand one row of straight pixel data to RGBA.
 */
 
static void pixmap_expand_row(uint8_t *dst,const uint8_t *src,int w,int pixelsize,struct pixmap_decoder *ctx) {
  switch (pixelsize) {
    case 1: {
        const uint8_t *ctab="\xff\xff\xff\x00\x00\x00";
        int ctabc=2;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4) {
          int v=((*src)&bit)?1:0;
          if (v<ctabc) {
            v*=3;
            dst[0]=ctab[v++];
            dst[1]=ctab[v++];
            dst[2]=ctab[v++];
            dst[3]=0xff;
          }
          dst[3]=0xff;
          if (bit==0x01) {
            bit=0x80;
            src++;
          } else {
            bit>>=1;
          }
        }
      } break;
    case 2: {
        const uint8_t *ctab="\x00\x00\x00\x55\x55\x55\xaa\xaa\xaa\xff\xff\xff";
        int ctabc=4;
        if (ctx&&ctx->ctabc) {
          const uint8_t *b=ctx->ctab;
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        int shift=6;
        int xi=w; for (;xi-->0;dst+=4) {
          int v=((*src)>>shift)&3;
          if (v<ctabc) {
            v*=3;
            dst[0]=ctab[v++];
            dst[1]=ctab[v++];
            dst[2]=ctab[v++];
            dst[3]=0xff;
          }
          if (shift==0) {
            shift=6;
            src++;
          } else {
            shift-=2;
          }
        }
      } break;
    case 4: {
        const uint8_t *ctab=mac_ctab_4;
        int ctabc=16;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        int shift=4;
        int xi=w; for (;xi-->0;dst+=4) {
          int p=((*src)>>shift)&15;
          if (p<ctabc) {
            p*=3;
            dst[0]=ctab[p++];
            dst[1]=ctab[p++];
            dst[2]=ctab[p++];
            dst[3]=0xff;
          }
          if (!shift) {
            shift=4;
            src++;
          } else {
            shift=0;
          }
        }
      } break;
    case 8: {
        const uint8_t *ctab=mac_ctab_8;
        int ctabc=256;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        int xi=w; for (;xi-->0;dst+=4,src++) {
          int p=*src;
          if (p<ctabc) {
            p*=3;
            dst[0]=ctab[p++];
            dst[1]=ctab[p++];
            dst[2]=ctab[p++];
            dst[3]=0xff;
          }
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

static void pixmap_expand_row_mask(uint8_t *dst,const uint8_t *src,const uint8_t *mask,int w,int pixelsize,struct pixmap_decoder *ctx) {
  switch (pixelsize) {
    case 1: {
        const uint8_t *ctab="\xff\xff\xff\x00\x00\x00";
        int ctabc=2;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4) {
          dst[3]=0xff;
          if (!((*mask)&bit)) {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          } else {
            int v=((*src)&bit)?1:0;
            if (v<ctabc) {
              v*=3;
              dst[0]=ctab[v++];
              dst[1]=ctab[v++];
              dst[2]=ctab[v++];
              dst[3]=0xff;
            }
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
    case 2: {
        const uint8_t *ctab="\x00\x00\x00\x55\x55\x55\xaa\xaa\xaa\xff\xff\xff";
        int ctabc=4;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        uint8_t bit=0x80;
        int shift=6;
        int xi=w; for (;xi-->0;dst+=4) {
          if ((*mask)&bit) {
            int v=((*src)>>shift)&3;
            if (v<ctabc) {
              v*=3;
              dst[0]=ctab[v++];
              dst[1]=ctab[v++];
              dst[2]=ctab[v++];
              dst[3]=0xff;
            }
          } else {
            dst[0]=dst[1]=dst[2]=dst[3]=0x00;
          }
          if (shift==0) {
            shift=6;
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
        const uint8_t *ctab=mac_ctab_4;
        int ctabc=16;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        uint8_t bit=0x80;
        int shift=4;
        int xi=w; for (;xi-->0;dst+=4) {
          if ((*mask)&bit) {
            int p=((*src)>>shift)&15;
            if (p<ctabc) {
              p*=3;
              dst[0]=ctab[p++];
              dst[1]=ctab[p++];
              dst[2]=ctab[p++];
              dst[3]=0xff;
            }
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
        const uint8_t *ctab=mac_ctab_8;
        int ctabc=256;
        if (ctx&&ctx->ctabc) {
          ctab=ctx->ctab;
          ctabc=ctx->ctabc;
        }
        uint8_t bit=0x80;
        int xi=w; for (;xi-->0;dst+=4,src++) {
          if ((*mask)&bit) {
            int p=*src;
            if (p<ctabc) {
              p*=3;
              dst[0]=ctab[p++];
              dst[1]=ctab[p++];
              dst[2]=ctab[p++];
              dst[3]=0xff;
            }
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
    if (mask) pixmap_expand_row_mask(dstrow,bsrcrow,msrcrow,w,pixelsize,ctx);
    else pixmap_expand_row(dstrow,bsrcrow,w,pixelsize,ctx);
  }
  
  return 0;
}

/* Decode unpacked pixels into the pixmap.
 * (pixmap) must exist, and we advance (srcp).
 */
 
static int pixmap_copybits_unpacked(struct pixmap_decoder *ctx) {
  uint8_t *dstrow=(uint8_t*)ctx->pixmap->v;
  int dststride=ctx->pixmap->w<<2;
  int yi=ctx->pixmap->h;
  int err=pixmap_require(ctx,ctx->rowBytes*ctx->pixmap->h);
  if (err<0) return err;
  for (;yi-->0;dstrow+=dststride,ctx->srcp+=ctx->rowBytes) {
    pixmap_expand_row(dstrow,ctx->src+ctx->srcp,ctx->pixmap->w,ctx->pixelSize,ctx);
  }
  return 0;
}

/* Decode packed pixels into the pixmap.
 * (pixmap) must exist, and we advance (srcp).
 * Wikipedia does a good job explaining the algorithm: https://en.wikipedia.org/wiki/PackBits
 */
 
static int pixmap_copybits_packed_row(struct pixmap_decoder *ctx,int dsty,const uint8_t *src,int srcc) {
  if ((dsty<0)||(dsty>=ctx->pixmap->h)) {
    if (ctx->refname) fprintf(stderr,"%s:WARNING: Excess pixel data.\n",ctx->refname);
    return 0;
  }
  // Unpack into (rowbuf). This operation is always 8-bit. Pixels remain 1, 2, 4, or 8.
  uint8_t *dst=ctx->rowbuf;
  int dstx=0;
  int srcp=0;
  while (srcp<srcc) {
    uint8_t lead=src[srcp++];
    if (lead>0x80) { // Repeat the next byte.
      if (srcp>=srcc) return pixmap_err(ctx,"Unexpected EOF.");
      uint8_t v=src[srcp++];
      int c=257-lead;
      if (dstx>ctx->pixmap->w-c) c=ctx->pixmap->w-dstx;
      dstx+=c;
      for (;c-->0;dst++) *dst=v;
    } else if (lead==0x80) { // Noop. Why?
    } else { // 1+n literal bytes.
      int c=lead+1;
      if (srcp>srcc-c) return pixmap_err(ctx,"Unexpected EOF.");
      int cpc=c;
      if (dstx>ctx->pixmap->w-cpc) cpc=ctx->pixmap->w-dstx;
      memcpy(dst,src+srcp,cpc);
      dst+=cpc;
      dstx+=cpc;
      srcp+=c;
    }
  }
  pixmap_expand_row(
   ((uint8_t*)(ctx->pixmap->v))+dsty*ctx->pixmap->w*4,
   ctx->rowbuf,
   ctx->pixmap->w,
   ctx->pixelSize,
   ctx
 );
  return 0;
}
 
static int pixmap_copybits_packed(struct pixmap_decoder *ctx) {
  int dsty=0,err;
  int longlen=(ctx->rowBytes>250);
  for (;;) {
    int rowlen;
    if (longlen) {
      if (ctx->srcp>ctx->srcc-2) return pixmap_err(ctx,"Unexpected EOF in packed pixels.");
      rowlen=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1];
      ctx->srcp+=2;
    } else {
      if (ctx->srcp>=ctx->srcc) return pixmap_err(ctx,"Unexpected EOF in packed pixels.");
      rowlen=ctx->src[ctx->srcp++];
    }
    if (!rowlen) return 0; // Stop at the first zero-length row.
    if (ctx->srcp>ctx->srcc-rowlen) return pixmap_err(ctx,"Unexpected EOF in packed pixel data.");
    if (pixmap_copybits_packed_row(ctx,dsty,ctx->src+ctx->srcp,rowlen)<0) return pixmap_err(ctx,"Failed to decode packed pixels.");
    ctx->srcp+=rowlen;
    dsty++;
    if (dsty>=ctx->pixmap->h) return 0;
  }
}

/* Decode pixels into the pixmap. 32=>24.
 * (pixmap) must exist, and we advance (srcp).
 */
 
static int pixmap_copybits_unpad(struct pixmap_decoder *ctx) {
  return pixmap_err(ctx,"TODO %s [%s:%d]",__func__,__FILE__,__LINE__);//TODO
}

/* Decode pixels into the pixmap, rle16.
 * (pixmap) must exist, and we advance (srcp).
 */
 
static int pict_copybits_rle16_row(struct pixmap_decoder *ctx,int dsty,const uint8_t *src,int srcc) {
  if ((dsty<0)||(dsty>=ctx->pixmap->h)) {
    if (ctx->refname) fprintf(stderr,"%s:WARNING: Excess pixel data.\n",ctx->refname);
    return 0;
  }
  uint8_t *dst=ctx->rowbuf;
  int dstc=ctx->rowBytes;
  int dstp=0;
  int srcp=0;
  while (srcp<srcc) {
    uint8_t lead=src[srcp++];
    if (lead>0x80) { // Repeat the next word.
      if (srcp>srcc-2) return pixmap_err(ctx,"Unexpected EOF.");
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
      if (srcp>srcc-c) return pixmap_err(ctx,"Unexpected EOF.");
      int cpc=c;
      if (dstp>dstc-cpc) cpc=dstc-dstp;
      memcpy(dst+dstp,src+srcp,cpc);
      dstp+=cpc;
      srcp+=c;
    }
  }
  pixmap_expand_row(
   ((uint8_t*)(ctx->pixmap->v))+dsty*ctx->pixmap->w*4,
   ctx->rowbuf,
   ctx->pixmap->w,
   ctx->pixelSize,
   ctx
 );
  return 0;
}
 
static int pixmap_copybits_rle16(struct pixmap_decoder *ctx) {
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
    int dsty=0;
    uint8_t *dstp=(uint8_t*)ctx->pixmap->v;
    int dststride=ctx->pixmap->w<<2;
    for (;dsty<ctx->pixmap->h;dsty++,dstp+=dststride,ctx->srcp+=2) {
      if (ctx->srcp>ctx->srcc-2) return pixmap_err(ctx,"Unexpected EOF.");
      pixmap_expand_row(dstp,ctx->src+ctx->srcp,ctx->pixmap->w,16,ctx);
    }
    return 0;
  }
  
  
  int dsty=0;
  int longlen=(ctx->rowBytes>250);
  for (;;) {
    int rowlen;
    if (longlen) {
      if (ctx->srcp>ctx->srcc-2) return pixmap_err(ctx,"Unexpected EOF in rle16 pixels.");
      rowlen=(ctx->src[ctx->srcp]<<8)|ctx->src[ctx->srcp+1];
      ctx->srcp+=2;
    } else {
      if (ctx->srcp>=ctx->srcc) return pixmap_err(ctx,"Unexpected EOF in rle16 pixels.");
      rowlen=ctx->src[ctx->srcp++];
    }
    //fprintf(stderr,"dsty=%d/%d rowlen=%d\n",dsty,ctx->pixmap->h,rowlen);
    if (!rowlen) return 0;
    if (ctx->srcp>ctx->srcc-rowlen) return pixmap_err(ctx,"Unexpected EOF in rle16 pixels.");
    if (pict_copybits_rle16_row(ctx,dsty,ctx->src+ctx->srcp,rowlen)<0) return pixmap_err(ctx,"Failed to decode packed pixels.");
    ctx->srcp+=rowlen;
    dsty++;
    if (dsty>=ctx->pixmap->h) return 0;
  }
}

/* Decode pixels into the pixmap, rle32.
 * (pixmap) must exist, and we advance (srcp).
 */
 
static int pixmap_copybits_rle32(struct pixmap_decoder *ctx) {
  return pixmap_err(ctx,"TODO %s [%s:%d]",__func__,__FILE__,__LINE__);//TODO
}

/* Apply mask to a pixmap's alpha channel, for cicn.
 */

static void pixmap_rewrite_alpha_from_mask(struct pixmap *pixmap,const uint8_t *mask,int mstride) {
  int minstride=(pixmap->w+7)>>3;
  if (mstride<minstride) return; // nope, you shouldn't have called us.
  uint8_t *dstrow=(uint8_t*)pixmap->v;
  int dststride=pixmap->w<<2;
  int yi=pixmap->h;
  for (;yi-->0;dstrow+=dststride,mask+=mstride) {
    uint8_t *dstp=dstrow;
    const uint8_t *mp=mask;
    uint8_t maskbit=0x80;
    int xi=pixmap->w;
    for (;xi-->0;dstp+=4) {
      if (!(*(mp)&maskbit)) dstp[3]=0;
      if (maskbit==0x01) {
        maskbit=0x80;
        mp++;
      } else {
        maskbit>>=1;
      }
    }
  }
}

/* If our (sfmt) is one with a dummy leading baseAddr, skip it.
 * I haven't found documentation around it, but experimentally PICT DirectBitsRect does include it and the others do not.
 */
 
static int pixmap_skip_baseAddr(struct pixmap_decoder *ctx) {
  switch (ctx->sfmt) {
    case PIXMAP_SFMT_cicn:
    case PIXMAP_SFMT_DirectBitsRect:
    case PIXMAP_SFMT_DirectBitsRgn:
      return pixmap_skip(ctx,4);
  }
  return 0;
}

static int pixmap_sfmt_contains_copy_geometry(int sfmt) {
  switch (sfmt) {
    case PIXMAP_SFMT_BitsRect:
    case PIXMAP_SFMT_BitsRgn:
    case PIXMAP_SFMT_PackBitsRect:
    case PIXMAP_SFMT_PackBitsRgn:
    case PIXMAP_SFMT_DirectBitsRect:
    case PIXMAP_SFMT_DirectBitsRgn:
      return 1;
  }
  return 0;
}

/* Decode a PICT command.
 */
 
static int pixmap_decode_pixmap(struct pixmap_decoder *ctx,int packed,int ctab,int rgn) {
  int err;
  
  // Sometimes there's four mysterious leading bytes.
  if ((err=pixmap_skip_baseAddr(ctx))<0) return err;
  
  /* All variations begin with a 48-byte header.
   * Using Inside Macintosh's names.
   */
  int rowBytes,boundst,boundsl,boundsb,boundsr;
  int pmVersion,packType,packSize,hRes,vRes;
  int pixelType,pixelSize,cmpCount,cmpSize;
  int planeBytes,pmTable,pmReserved;
  if ((err=pixmap_u16(&rowBytes,ctx))<0) return err;
  if ((err=pixmap_u16(&boundst,ctx))<0) return err;
  if ((err=pixmap_u16(&boundsl,ctx))<0) return err;
  if ((err=pixmap_u16(&boundsb,ctx))<0) return err;
  if ((err=pixmap_u16(&boundsr,ctx))<0) return err;
  if ((err=pixmap_u16(&pmVersion,ctx))<0) return err;
  if ((err=pixmap_u16(&packType,ctx))<0) return err;
  if ((err=pixmap_u32(&packSize,ctx))<0) return err;
  if ((err=pixmap_u32(&hRes,ctx))<0) return err; // u16.16
  if ((err=pixmap_u32(&vRes,ctx))<0) return err; // u16.16
  if ((err=pixmap_u16(&pixelType,ctx))<0) return err;
  if ((err=pixmap_u16(&pixelSize,ctx))<0) return err;
  if ((err=pixmap_u16(&cmpCount,ctx))<0) return err;
  if ((err=pixmap_u16(&cmpSize,ctx))<0) return err;
  if ((err=pixmap_u32(&planeBytes,ctx))<0) return err;
  if ((err=pixmap_u32(&pmTable,ctx))<0) return err;
  if ((err=pixmap_u32(&pmReserved,ctx))<0) return err;
  ctx->rowBytes=rowBytes&0x3fff;
  ctx->pixelSize=pixelSize;
  //unmac_dump_hex(ctx->src,ctx->srcc,"cicn serial");
  /**
  fprintf(stderr,"Read PixMap header...\n");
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
  
  /* Some amount of header validation.
   */
  int w=boundsr-boundsl,h=boundsb-boundst;
  if ((w<1)||(h<1)) return pixmap_err(ctx,"Impossible pixmap bounds %d,%d,%d,%d.",boundst,boundsl,boundsb,boundsr);
  if ((pixelSize<1)||(pixelSize>32)) return pixmap_err(ctx,"Unexpected pixel size %d.",pixelSize);
  int minstride=(w*pixelSize+7)>>3;
  if (rowBytes<minstride) return pixmap_err(ctx,"Pixmap stride %d is below the minimum %d for %d px at %d bits.",rowBytes,minstride,w,pixelSize);
  
  /* Allocate the pixmap and row buffer.
   */
  if (!(ctx->pixmap=pixmap_new(w,h))) return -1;
  if (!(ctx->rowbuf=malloc(rowBytes))) return -1;
  ctx->pixmap->x0=boundsl;
  ctx->pixmap->y0=boundst;
  
  /* For cicn, we next get (baseAddr,rowBytes,bounds) for the Mask and BW planes, followed by 4 mystery bytes.
   * Capture the mask so we can apply it after reading pixels.
   * Discard the BW plane.
   * I'm assuming that the Mask header is first, because the Mask pixels definitely are first.
   * Haven't yet seen a cicn where the Mask and BW headers are different.
   */
  int cicn_mask_rowBytes=0;
  const uint8_t *cicn_mask_bits=0;
  if (ctx->sfmt==PIXMAP_SFMT_cicn) {
    int mt,ml,mr,mb,bt,bl,br,bb,browBytes;
    if ((err=pixmap_skip(ctx,4))<0) return err; // Mask baseAddr
    if ((err=pixmap_u16(&cicn_mask_rowBytes,ctx))<0) return err;
    if ((err=pixmap_u16(&mt,ctx))<0) return -1;
    if ((err=pixmap_u16(&ml,ctx))<0) return -1;
    if ((err=pixmap_u16(&mb,ctx))<0) return -1;
    if ((err=pixmap_u16(&mr,ctx))<0) return -1;
    if ((err=pixmap_skip(ctx,4))<0) return err; // BW baseAddr
    if ((err=pixmap_u16(&browBytes,ctx))<0) return err;
    if ((err=pixmap_u16(&bt,ctx))<0) return -1;
    if ((err=pixmap_u16(&bl,ctx))<0) return -1;
    if ((err=pixmap_u16(&bb,ctx))<0) return -1;
    if ((err=pixmap_u16(&br,ctx))<0) return -1;
    if ((err=pixmap_skip(ctx,4))<0) return err; // Mystery bytes!
    int mh=mb-mt;
    int bh=bb-bt;
    int reqc=cicn_mask_rowBytes*mh+browBytes*bh; // Total size of both mask and bw.
    if ((err=pixmap_require(ctx,reqc))<0) return err;
    if ((mh==ctx->pixmap->h)&&(mr-ml==ctx->pixmap->w)) { // Keep mask only if it's exactly the same size as color bits.
      cicn_mask_bits=ctx->src+ctx->srcp;
    }
    ctx->srcp+=reqc;
  }
  
  /* If there's a color table, reduce it to 24-bit RGB and stash in the decoder.
   * Color table entries are 8 bytes each: u16 v, u16 r, etc
   * (v) is apparently unused in PICT, I always get zero. Use the index.
   * But (v) is used in cicn, and I've seen them discontiguous.
   * So we have an ugly "if cicn" in this loop.
   */
  if (ctab) {
    int ctSize;
    if ((err=pixmap_skip(ctx,6))<0) return err; // Skip ctSeed and ctFlags, not interesting.
    if ((err=pixmap_u16(&ctSize,ctx))<0) return err;
    ctSize+=1;
    if ((err=pixmap_require(ctx,ctSize*8))<0) return err; // yes a whopping 8 bytes per color.
    if (pixelSize<=8) { // Don't allocate ctab for direct pixels. Shouldn't happen to begin with.
      if (!(ctx->ctab=calloc(3,1<<pixelSize))) return -1; // Allocate the maximum. Incoming ctab can be short.
      ctx->ctabc=1<<pixelSize;
      uint8_t *dst=ctx->ctab;
      const uint8_t *ct=ctx->src+ctx->srcp;
      int i=ctSize;
      int dstindex=0;
      for (;i-->0;ct+=8,dstindex++) {
        int v;
        if (ctx->sfmt==PIXMAP_SFMT_cicn) {
          v=(ct[0]<<8)|ct[1];
        } else {
          v=dstindex;
        }
        if (v>=ctx->ctabc) continue;
        v*=3;
        dst[v+0]=ct[2];
        dst[v+1]=ct[4];
        dst[v+2]=ct[6];
      }
    }
    ctx->srcp+=ctSize*8;
  }
  
  /* (srcRect,dstRect,mode).
   * These aren't our problem, but we do need to capture them for when PICT calls us.
   */
  if (pixmap_sfmt_contains_copy_geometry(ctx->sfmt)) {
    int dstt,dstl,dstb,dstr;
    int srct,srcl,srcb,srcr;
    if ((err=pixmap_u16(&srct,ctx))<0) return err;
    if ((err=pixmap_u16(&srcl,ctx))<0) return err;
    if ((err=pixmap_u16(&srcb,ctx))<0) return err;
    if ((err=pixmap_u16(&srcr,ctx))<0) return err;
    if ((err=pixmap_u16(&dstt,ctx))<0) return err;
    if ((err=pixmap_u16(&dstl,ctx))<0) return err;
    if ((err=pixmap_u16(&dstb,ctx))<0) return err;
    if ((err=pixmap_u16(&dstr,ctx))<0) return err;
    if ((err=pixmap_u16(&ctx->pixmap->mode,ctx))<0) return err;
    ctx->pixmap->dstx=dstl;
    ctx->pixmap->dsty=dstt;
    ctx->pixmap->dstw=dstr-dstl;
    ctx->pixmap->dsth=dstb-dstt;
    ctx->pixmap->srcx=srcl;
    ctx->pixmap->srcy=srct;
    ctx->pixmap->srcw=srcr-srcl;
    ctx->pixmap->srch=srcb-srct;
  }
  
  /* If they've indicated a clip region, skip it.
   * We ought to return this to the caller; it's like the bounds and mode just above.
   * But we are definitely never going to respect clip regions.
   */
  if (rgn) {
    int paylen;
    if ((err=pixmap_u16(&paylen,ctx))<0) return err;
    paylen-=2; // What's encoded includes itself.
    if ((err=pixmap_skip(ctx,paylen))<0) return err;
  }
  
  /* Unpack pixels.
   */
  switch (packType) {
    // TODO bandit-exe only contains packed and rle16. Find test cases for the other 3.
    // 1(unpacked): All cicn from that same file hit it.
    case 0: { // "default". This means rowwise PackBits for the two "Pack" opcodes. Not sure for the rest.
        if (packed) err=pixmap_copybits_packed(ctx);
        else err=pixmap_copybits_unpacked(ctx);
      } break;
    case 1: err=pixmap_copybits_unpacked(ctx); break;
    case 2: err=pixmap_copybits_unpad(ctx); break;
    case 3: err=pixmap_copybits_rle16(ctx); break;
    case 4: err=pixmap_copybits_rle32(ctx); break;
    default: return pixmap_err(ctx,"Unsupported packType %d.",packType);
  }
  if (err<0) return pixmap_err(ctx,"Error unpacking pixels.");
  
  /* If we stashed a cicn mask, apply it now.
   */
  if (cicn_mask_bits) {
    pixmap_rewrite_alpha_from_mask(ctx->pixmap,cicn_mask_bits,cicn_mask_rowBytes);
  }
  
  return 0;
}

/* Decode a cicn resource. Pixmap plus mask.
 */
 
static int pixmap_decode_cicn(struct pixmap_decoder *ctx) {
  //unmac_dump_hex(ctx->src,ctx->srcc,"cicn");
  return pixmap_decode_pixmap(ctx,0,1,0);
}

static int pixmap_decode_sicn(struct pixmap_decoder *ctx) {
  return pixmap_err(ctx,"TODO %s",__func__);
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
