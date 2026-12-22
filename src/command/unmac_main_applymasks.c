#include "unmac.h"
#include "png/png.h"
#include <unistd.h>

struct am_context;

static int applymasks(struct am_context *ctx);

/* Context.
 */
 
struct am_context {
  struct am_context *parent; // WEAK
  const char *root; // Path to my root directory.
  int cvtc; // Final score, how many masks were applied.
  int infilec; // How many PNG files in total were considered.
  
  struct am_file {
    char *path;
    int rid;
  } *filev;
  int filec,filea;
};

static void am_file_cleanup(struct am_file *file) {
  if (file->path) free(file->path);
}

static void am_context_cleanup(struct am_context *ctx) {
  if (ctx->filev) {
    while (ctx->filec-->0) am_file_cleanup(ctx->filev+ctx->filec);
    free(ctx->filev);
  }
}

/* Given a path to a PNG file, if it's a candidate for masking, add it to the TOC.
 */
 
static int applymasks_maybe_toc(struct am_context *ctx,const char *path,int pathc) {

  // Capture the basename and last directory.
  const char *dir=0,*base=path;
  int dirc=0,basec=0,pathp=0;
  for (;pathp<pathc;pathp++) {
    if (path[pathp]=='/') {
      dir=base;
      dirc=basec;
      base=path+pathp+1;
      basec=0;
    } else {
      basec++;
    }
  }
  if ((dirc!=4)||memcmp(dir,"PICT",4)) return 0; // We only want those in a "PICT" directory.
  
  // basename must begin with rid in 0..65535.
  if ((basec<1)||(base[0]<'0')||(base[0]>'9')) return 0;
  int rid=0,basep=0;
  for (;basep<basec;basep++) {
    if (base[basep]=='-') break;
    if (base[basep]=='.') break;
    if ((base[basep]<'0')||(base[basep]>'9')) return 0;
    rid*=10;
    rid+=base[basep]-'0';
  }
  if ((rid<0)||(rid>0xffff)) return 0;
  
  // It's a candidate. Add to (filev).
  if (ctx->filec>=ctx->filea) {
    int na=ctx->filea+128;
    if (na>INT_MAX/sizeof(struct am_file)) return -1;
    void *nv=realloc(ctx->filev,sizeof(struct am_file)*na);
    if (!nv) return -1;
    ctx->filev=nv;
    ctx->filea=na;
  }
  char *nv=malloc(pathc+1);
  if (!nv) return -1;
  memcpy(nv,path,pathc);
  nv[pathc]=0;
  struct am_file *file=ctx->filev+ctx->filec++;
  file->path=nv;
  file->rid=rid;
  
  return 0;
}

/* Initial scan for regular files, and reenter in subcontext for directories.
 */
 
static int applymasks_cb_file(const char *path,const char *base,char ftype,void *userdata) {
  struct am_context *ctx=userdata;
  if (!ftype) ftype=file_get_type(path);

  // Regular file: If it's PNG, increment (infilec). And if it's in the "PICT" directory, add to the TOC.
  if (ftype=='f') {
    int pathc=0;
    while (path[pathc]) pathc++;
    if ((pathc>=4)&&!sr_memcasecmp(path+pathc-4,".png",4)) {
      ctx->infilec++;
      if (applymasks_maybe_toc(ctx,path,pathc)<0) return -1;
    }

  } else if (ftype=='d') {
    struct am_context sub={
      .parent=ctx,
      .root=path,
    };
    int err=applymasks(&sub);
    if (err<0) {
      am_context_cleanup(&sub);
      return err;
    }
    ctx->cvtc+=sub.cvtc;
    ctx->infilec+=sub.infilec;
    am_context_cleanup(&sub);
  }
  return 0;
}

/* Compare two candidate files and apply mask if applicable.
 * Returns 0 if noop, <0 for real errors, or >0 if we rewrote (bits)'s file.
 * We do not modify the context.
 */
 
static int applymasks_try(struct am_context *ctx,const char *maskpath,const char *bitspath) {
  
  /* Read the mask file.
   * Before entering the expensive PNG decode, confirm that it is PNG and uses RGBA pixels.
   * Every PNG we produce is RGBA, even from a 1-bit source like this.
   */
  uint8_t *maskserial=0;
  int maskserialc=file_read(&maskserial,maskpath);
  if (maskserialc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",maskpath);
    return -2;
  }
  if (
    (maskserialc<8+8+13)||
    memcmp(maskserial,"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR",16)||
    memcmp(maskserial+24,"\x08\x06",2)
  ) {
    free(maskserial);
    return 0;
  }
  
  /* Decode the mask file.
   * Then confirm that every pixel is either opaque black or opaque white.
   */
  struct png_image *maskimg=png_decode(maskserial,maskserialc);
  free(maskserial);
  if (!maskimg) {
    fprintf(stderr,"%s: Failed to decode PNG.\n",maskpath);
    return -2;
  }
  int i=maskimg->w*maskimg->h;
  uint32_t *p=maskimg->v; // Stride will always be minimum; we can read in a single loop.
  for (;i-->0;p++) {
    if (*p==0xff000000) ; // black, cool
    else if (*p==0xffffffff) ; // white, cool
    else { // Something else: Not a mask.
      png_image_del(maskimg);
      return 0;
    }
  }
  
  /* Read the bits file.
   * Before entering the expensive PNG decode, confirm that it is PNG, uses RGBA pixels, and has the same size as the mask.
   */
  uint8_t *bitsserial=0;
  int bitsserialc=file_read(&bitsserial,bitspath);
  if (bitsserialc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",bitspath);
    png_image_del(maskimg);
    return -2;
  }
  if (
    (bitsserialc<8+8+13)||
    memcmp(bitsserial,"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR",16)||
    memcmp(bitsserial+24,"\x08\x06",2)
  ) {
    free(bitsserial);
    png_image_del(maskimg);
    return 0;
  }
  int bitsw=(bitsserial[16]<<24)|(bitsserial[17]<<16)|(bitsserial[18]<<8)|bitsserial[19];
  int bitsh=(bitsserial[20]<<24)|(bitsserial[21]<<16)|(bitsserial[22]<<8)|bitsserial[23];
  if ((bitsw!=maskimg->w)||(bitsh!=maskimg->h)) { // Sizes mismatch, forget it.
    free(bitsserial);
    png_image_del(maskimg);
    return 0;
  }
  
  /* Decode the bits file.
   * Then confirm it is fully opaque. If there's alpha already, that's weird, don't touch it.
   */
  struct png_image *bitsimg=png_decode(bitsserial,bitsserialc);
  free(bitsserial);
  if (!bitsimg) {
    fprintf(stderr,"%s: Failed to decode PNG.\n",bitspath);
    png_image_del(maskimg);
    return -2;
  }
  for (i=bitsimg->w*bitsimg->h,p=bitsimg->v;i-->0;p++) {
    if (((*p)&0xff000000)!=0xff000000) {
      png_image_del(maskimg);
      png_image_del(bitsimg);
      return 0;
    }
  }
  
  /* Rewrite alpha in (bitsimg) according to (maskimg).
   * Counterintuitively, black is opaque and white is transparent.
   * Then we're done with the mask.
   * IMPORTANT: We must also examine (bitsimg) here and make sure it agrees with the mask.
   * All white mask pixels must also be white in bits.
   * Otherwise, two adjacent black-and-white images of the same size will always match. (that happens, in bandit-exe)
   *
   * A few of my test images fail to apply. Most cases, it's due to errant mask pixels.
   * And at least one, bandit-graphics:1053:fire%20mask, the mask is deliberately stippled where the bits are solid color.
   */
  uint32_t *dst=bitsimg->v;
  const uint32_t *src=maskimg->v;
  for (i=maskimg->w*maskimg->h;i-->0;dst++,src++) {
    if (*src==0xffffffff) { // Transparent.
      if (*dst!=0xffffffff) { // Bits not white here. They don't match.
        png_image_del(maskimg);
        png_image_del(bitsimg);
        return 0;
      }
      *dst=0x00000000; // Also overwrite the chroma channels since it's slightly more convenient.
    }
  }
  png_image_del(maskimg);
  
  /* Reencode bits and rewrite the file.
   * Then delete the mask file and report activity.
   */
  struct sr_encoder dstserial={0};
  int err=png_encode(&dstserial,bitsimg);
  png_image_del(bitsimg);
  if (err<0) {
    fprintf(stderr,"%s: Failed to reencode image after applying mask.\n",bitspath);
    sr_encoder_cleanup(&dstserial);
    return -2;
  }
  err=file_write(bitspath,dstserial.v,dstserial.c);
  if (err<0) {
    fprintf(stderr,"%s: Failed to rewrite image, %d bytes.\n",bitspath,dstserial.c);
    sr_encoder_cleanup(&dstserial);
    return -2;
  }
  sr_encoder_cleanup(&dstserial);
  unlink(maskpath);
  return 1;
}

/* Compare files by rid.
 */
 
static int applymasks_filecmp(const void *a,const void *b) {
  const struct am_file *A=a,*B=b;
  if (A->rid<B->rid) return -1;
  if (A->rid>B->rid) return 1;
  return 0;
}

/* Recursive entry point, in context.
 */
 
static int applymasks(struct am_context *ctx) {
  int err=dir_read(ctx->root,applymasks_cb_file,ctx);
  if (err<0) return err;
  if (ctx->filec<2) return 0;
  //fprintf(stderr,"%s:%d: Found %d files in %s\n",__FILE__,__LINE__,ctx->filec,ctx->root);
  
  // Important that (filev) be sorted by (rid). We didn't do that along the way.
  qsort(ctx->filev,ctx->filec,sizeof(struct am_file),applymasks_filecmp);
  
  struct am_file *file=ctx->filev+ctx->filec-1;
  int i=ctx->filec-1; // -1 so we don't look at the first file. There's always a [-1] to compare to.
  int skipnext=0;
  for (;i-->0;file--) {
    if (skipnext) {
      skipnext=0;
      continue;
    }
    if (file->rid!=file[-1].rid+1) continue; // Only interested in adjacent rid.
    int err=applymasks_try(ctx,file->path,file[-1].path);
    if (err<0) return err;
    if (!err) continue;
    ctx->cvtc++;
    am_file_cleanup(file);
    ctx->filec--;
    memmove(file,file+1,sizeof(struct am_file)*(ctx->filec-i));
    skipnext=1; // The next one is the image we just rewrote; no need to re-decode it.
  }
  return 0;
}

/* applymasks, main entry point.
 */
 
int unmac_main_applymasks() {
  if (!g.srcpath||(file_get_type(g.srcpath)!='d')) {
    fprintf(stderr,"%s: Directory required.\n",g.exename);
    return -2;
  }
  struct am_context ctx={
    .root=g.srcpath,
  };
  int err=applymasks(&ctx);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error applying masks.\n",g.srcpath);
    am_context_cleanup(&ctx);
    return -2;
  }
  fprintf(stderr,"%s: %d files converted (%d total)\n",g.srcpath,ctx.cvtc,ctx.infilec);
  am_context_cleanup(&ctx);
  return 0;
}
