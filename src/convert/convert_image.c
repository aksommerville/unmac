#include "unmac.h"
#include "png/png.h"
#include "mac/pict.h"
#include "mac/pixmap.h"

/* PNG from PICT.
 */
 
int unmac_png_from_pict(struct sr_encoder *dst,const void *src,int srcc,const char *refname) {
  
  struct pixmap *pixmap=0;
  int err=pict_decode(&pixmap,src,srcc,refname);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error decoding PICT.\n",refname);
    return -2;
  }
  
  struct png_image png={
    .v=pixmap->v, // BORROW
    .w=pixmap->w,
    .h=pixmap->h,
    .stride=pixmap->w<<2,
    .depth=8,
    .colortype=6,
    .pixelsize=32,
  };
  if (png_encode(dst,&png)<0) { // Failure is unexpected.
    fprintf(stderr,"%s: Failed to reencode PNG image.\n",refname);
    pixmap_del(pixmap);
    return -2;
  }
  
  pixmap_del(pixmap);
  return 0;
}

/* PNG from various icon resources.
 */
 
int unmac_png_from_icon(struct sr_encoder *dst,const void *src,int srcc,const char *refname,int format) {
  
  struct pixmap *pixmap=0;
  int err=pixmap_decode(&pixmap,src,srcc,format,refname);
  if (err<0) { // Failure entirely possible.
    if (err!=-2) fprintf(stderr,"%s: Unspecified error decoding pixmap.\n",refname);
    return -2;
  }
  
  /* pixmap_decode() upformats to canonical 32-bit RGBA.
   * So we can always give it direct to PNG.
   * If we were serious about producing distribution-ready artifacts, we'd want to analyze and downformat where possible.
   * (since most of our inputs are going to be 1, 4, or 8 bit, without alpha).
   */
  struct png_image png={
    .v=pixmap->v, // BORROW
    .w=pixmap->w,
    .h=pixmap->h,
    .stride=pixmap->w<<2,
    .depth=8,
    .colortype=6,
    .pixelsize=32,
  };
  if (png_encode(dst,&png)<0) { // Failure is unexpected.
    fprintf(stderr,"%s: Failed to reencode PNG image.\n",refname);
    pixmap_del(pixmap);
    return -2;
  }
  
  pixmap_del(pixmap);
  return 0;
}
