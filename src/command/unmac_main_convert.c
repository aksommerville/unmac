#include "unmac.h"

/* Helpers for wrapper_from_dir.
 */
 
struct unmac_wrapper_from_dir_context {
// From request:
  const char *dstpath;
  const char *srcpath;
  int dstfmt;
// Gathered during the initial scan:
  char *childv[3];
  int childc;
// Yoinked from (childv) after scan:
  char *datapath;
  char *respath;
  char *finfopath;
// Serial content of the three files:
  void *data; int datac;
  void *res; int resc;
  void *finfo; int finfoc;
// Output:
  struct sr_encoder dst;
};

static void unmac_wrapper_from_dir_context_cleanup(struct unmac_wrapper_from_dir_context *ctx) {
  while (ctx->childc-->0) free(ctx->childv[ctx->childc]);
  if (ctx->datapath) free(ctx->datapath);
  if (ctx->respath) free(ctx->respath);
  if (ctx->finfopath) free(ctx->finfopath);
  if (ctx->data) free(ctx->data);
  if (ctx->res) free(ctx->res);
  if (ctx->finfo) free(ctx->finfo);
  sr_encoder_cleanup(&ctx->dst);
}

static int unmac_wrapper_from_dir_cb(const char *path,const char *base,char ftype,void *userdata) {
  struct unmac_wrapper_from_dir_context *ctx=userdata;
  if (base[0]=='.') return 0; // Skip dot files.
  if (!ftype) ftype=file_get_type(path);
  if (ftype!='f') {
    fprintf(stderr,"%s: Unexpected file of type '%c' in input directory.\n",path,ftype);
    return -2;
  }
  if (ctx->childc>=3) {
    fprintf(stderr,"%s: Input directory contains more than 3 files. Expected no more than data, res, and finfo.\n",ctx->srcpath);
    return -2;
  }
  if (!(ctx->childv[ctx->childc]=strdup(path))) return -1;
  ctx->childc++;
  return 0;
}

static char *unmac_wrapper_from_dir_yoink_by_suffix(struct unmac_wrapper_from_dir_context *ctx,const char *sfx) {
  int sfxc=0;
  while (sfx[sfxc]) sfxc++;
  int i=ctx->childc;
  while (i-->0) {
    char *q=ctx->childv[i];
    int qc=0;
    while (q[qc]) qc++;
    if (qc<sfxc) continue;
    if (!sr_memcasecmp(q+qc-sfxc,sfx,sfxc)) { // matched!
      ctx->childc--;
      memmove(ctx->childv+i,ctx->childv+i+1,sizeof(void*)*(ctx->childc-i));
      return q;
    }
  }
  return 0;
}

static int unmac_wrapper_from_dir_pick_files(struct unmac_wrapper_from_dir_context *ctx) {
  /* This is the really opinionated bit.
   * We have up to three regular files.
   * Which are the data, resource, and finfo forks?
   */
  if (!(ctx->respath=unmac_wrapper_from_dir_yoink_by_suffix(ctx,".rsrc"))) {
    ctx->respath=unmac_wrapper_from_dir_yoink_by_suffix(ctx,".res");
  }
  ctx->datapath=unmac_wrapper_from_dir_yoink_by_suffix(ctx,".data");
  ctx->finfopath=unmac_wrapper_from_dir_yoink_by_suffix(ctx,".finfo");
  // If we end up with one unclaimed file, assume it's the data fork (unless we alrady have one).
  if (!ctx->datapath&&(ctx->childc==1)) {
    ctx->datapath=ctx->childv[0];
    ctx->childc=0;
  }
  // It's ok to have no files. But if we still have any unclaimed kids, fail.
  if (ctx->childc) {
    fprintf(stderr,"%s: Unable to determine which fork is which. Please name files '*.data', '*.rsrc', or '*.finfo' to disambiguate.\n",ctx->srcpath);
    return -2;
  }
  return 0;
}

static int unmac_wrapper_from_dir_read_files(struct unmac_wrapper_from_dir_context *ctx) {
  if (ctx->datapath) {
    if ((ctx->datac=file_read(&ctx->data,ctx->datapath))<0) {
      fprintf(stderr,"%s: Failed to read file.\n",ctx->datapath);
      return -2;
    }
  }
  if (ctx->respath) {
    if ((ctx->resc=file_read(&ctx->res,ctx->respath))<0) {
      fprintf(stderr,"%s: Failed to read file.\n",ctx->respath);
      return -2;
    }
  }
  if (ctx->finfopath) {
    if ((ctx->finfoc=file_read(&ctx->finfo,ctx->finfopath))<0) {
      fprintf(stderr,"%s: Failed to read file.\n",ctx->finfopath);
      return -2;
    }
  }
  return 0;
}

/* BinHex or MacBinary archive from a directory hopefully containing three files.
 * (dstfmt) must be FORMAT_BINHEX or FORMAT_MACBINARY.
 */
 
static int unmac_wrapper_from_dir(const char *dstpath,const char *srcpath,int dstfmt) {
  struct unmac_wrapper_from_dir_context ctx={
    .dstpath=dstpath,
    .srcpath=srcpath,
    .dstfmt=dstfmt,
  };
  int err=dir_read(srcpath,unmac_wrapper_from_dir_cb,&ctx);
  if (err<0) {
    unmac_wrapper_from_dir_context_cleanup(&ctx);
    if (err!=-2) fprintf(stderr,"%s: Unspecified error preparing inputs.\n",srcpath);
    return -2;
  }
  if ((err=unmac_wrapper_from_dir_pick_files(&ctx))<0) {
    unmac_wrapper_from_dir_context_cleanup(&ctx);
    if (err!=-2) fprintf(stderr,"%s: Unspecified error selecting inputs.\n",srcpath);
    return -2;
  }
  if ((err=unmac_wrapper_from_dir_read_files(&ctx))<0) {
    unmac_wrapper_from_dir_context_cleanup(&ctx);
    if (err!=-2) fprintf(stderr,"%s: Failed to read input files.\n",srcpath);
    return -2;
  }
  
  // MacBinary takes a serial finfo, so it's good to go now.
  if (dstfmt==FORMAT_MACBINARY) {
    if ((err=macbinary_encode(&ctx.dst,ctx.finfo,ctx.finfoc,ctx.data,ctx.datac,ctx.res,ctx.resc))<0) {
      unmac_wrapper_from_dir_context_cleanup(&ctx);
      if (err!=-2) fprintf(stderr,"%s: Unspecified error encoding MacBinary.\n",srcpath);
      return -2;
    }
    
  // BinHex wants an exploded finfo, so we need to compose that first. Input can be empty.
  } else if (dstfmt==FORMAT_BINHEX) {
    struct binhex_finfo *toencode=0;
    struct binhex_finfo finfo={0};
    if (ctx.finfoc) {
      binhex_finfo_from_macbinary(&finfo,ctx.finfo,ctx.finfoc);
      toencode=&finfo;
    }
    if ((err=binhex_encode(&ctx.dst,ctx.data,ctx.datac,ctx.res,ctx.resc,toencode))<0) {
      unmac_wrapper_from_dir_context_cleanup(&ctx);
      if (err!=-2) fprintf(stderr,"%s: Unspecified error encoding BinHex.\n",srcpath);
      return -2;
    }
  }
  
  // Finally, write out the file and we're done.
  err=file_write(dstpath,ctx.dst.v,ctx.dst.c);
  unmac_wrapper_from_dir_context_cleanup(&ctx);
  if (err<0) {
    fprintf(stderr,"%s: Failed to write %d-byte file.\n",dstpath,ctx.dst.c);
    return -2;
  }
  return 0;
}

/* Convert directory: Decide strategy.
 */
 
static int unmac_convert_directory(const char *dstpath,const char *srcpath) {
  /* Allowed output formats are MODERN, BINHEX, MACBINARY.
   * There is no default format.
   * MODERN: Recursively convert to modern format if we can detect it, or copy verbatim. Creates an output tree mirroring the input.
   * BINHEX,MACBINARY: Input should contain 3 children: data fork, resource fork, and finfo.
   * TODO: It would make sense to produce resource files from expanded directories here. Our 'res' unit doesn't do that yet, but do we want it?
   */
  int dstfmt=unmac_guess_format(dstpath,0,0,g.dstfmt);
  switch (dstfmt) {
    case FORMAT_MODERN: return unmac_modernize_dir(dstpath,srcpath);
    case FORMAT_BINHEX: return unmac_wrapper_from_dir(dstpath,srcpath,dstfmt);
    case FORMAT_MACBINARY: return unmac_wrapper_from_dir(dstpath,srcpath,dstfmt);
    default: {
        fprintf(stderr,"%s: Please indicate output format, one of: --dstfmt=modern --dstfmt=binhex --dstfmt=macbinary\n",g.exename);
        return -2;
      }
  }
  return -1;
}

/* Convert regular file: Dispatch based on explicit formats.
 * We'll return >0 if output was written to (dst), 0 if we handled it, or <0 for errors.
 * No decision-making here; we do what you ask for, or fail.
 */
 
static int unmac_convert_file_dispatch(
  struct sr_encoder *dst,
  const char *dstpath,
  int dstfmt,
  const char *srcpath,
  int srcfmt,
  const void *src,int srcc
) {
  int err;
  
  switch (srcfmt) {
    case FORMAT_RESOURCES: switch (dstfmt) {
        case FORMAT_DIRECTORY: if ((err=unmac_convert_directory_resources(dstpath,src,srcc,srcpath,0))<0) return err; return 0;
        case FORMAT_MODERN: if ((err=unmac_convert_directory_resources(dstpath,src,srcc,srcpath,1))<0) return err; return 0;
      } break;
    case FORMAT_BINHEX: switch (dstfmt) {
        case FORMAT_DIRECTORY: if ((err=unmac_convert_directory_binhex(dstpath,src,srcc,srcpath))<0) return err; return 0;
        case FORMAT_RESOURCES: if ((err=binhex_decode(0,dst,0,src,srcc,srcpath))<0) return err; return 1;
        case FORMAT_DATAFORK: if ((err=binhex_decode(dst,0,0,src,srcc,srcpath))<0) return err; return 1;
        case FORMAT_FINFO: {
            struct binhex_finfo finfo={0};
            if ((err=binhex_decode(0,0,&finfo,src,srcc,srcpath))<0) return err;
            char mb[128];
            int mbc=binhex_finfo_to_macbinary(mb,sizeof(mb),&finfo);
            if ((mbc<1)||(mbc>sizeof(mb))) return -1;
            if (sr_encode_raw(dst,mb,mbc)<0) return -1;
          } return 1;
      } break;
    case FORMAT_MACBINARY: switch (dstfmt) {
        case FORMAT_DIRECTORY: if ((err=unmac_convert_directory_macbinary(dstpath,src,srcc,srcpath))<0) return err; return 0;
        case FORMAT_RESOURCES: if ((err=macbinary_decode(0,0,dst,src,srcc))<0) return err; return 1;
        case FORMAT_DATAFORK: if ((err=macbinary_decode(0,dst,0,src,srcc))<0) return err; return 1;
        case FORMAT_FINFO: if ((err=macbinary_decode(dst,0,0,src,srcc))<0) return err; return 1;
      } break;
  }
  
  // Anything else can go to generic modernize, if requested.
  // We do not mangle the path in this a-la-carte case.
  if (dstfmt==FORMAT_MODERN) {
    err=unmac_modernize(dst,src,srcc,srcfmt,srcpath,0);
    if (err<0) {
      if (err!=-2) fprintf(stderr,"%s: Conversion failed.\n",srcpath);
      return -2;
    }
    if (!err) { // Noop is an error, since this is the a la carte case.
      fprintf(stderr,"%s: No supported modern format for source format %d.\n",srcpath,srcfmt);
      return -2;
    }
    return 1;
  }
  
  fprintf(stderr,"%s: No conversion found for input format %d to output format %d.\n",srcpath,srcfmt,dstfmt);
  return -2;
}

/* Convert regular file: Decide strategy.
 */
 
static int unmac_convert_file(const char *dstpath,const char *srcpath) {
  
  /* First acquire the input file.
   */
  void *src=0;
  int srcc=file_read(&src,srcpath);
  if (srcc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",srcpath);
    return -2;
  }
  
  /* Initial guess at the formats.
   */
  int srcfmt=unmac_guess_format(srcpath,src,srcc,g.srcfmt);
  int dstfmt=unmac_guess_format(dstpath,0,0,g.dstfmt);
  
  /* If we didn't get (srcfmt) from that, there's nothing we can do.
   */
  if (srcfmt==FORMAT_EMPTY) {
    fprintf(stderr,"%s: Unable to determine input format. Try with '--srcfmt=FORMAT'.\n",srcpath);
    free(src);
    return -2;
  }
  
  /* If (dstfmt) isn't established, likely enough, can we infer a default from (srcfmt)?
   */
  if (dstfmt==FORMAT_EMPTY) {
    switch (srcfmt) {
      case FORMAT_RESOURCES: dstfmt=FORMAT_DIRECTORY; break; // Resource fork => unpack to directory.
      case FORMAT_BINHEX: dstfmt=FORMAT_DIRECTORY; break; // BinHex => unpack to 3-file directory.
      case FORMAT_MACBINARY: dstfmt=FORMAT_DIRECTORY; break; // MacBinary => unpack to 3-file directory.
    }
    if (dstfmt==FORMAT_EMPTY) {
      fprintf(stderr,"%s: Unable to determine output format. Try with '--dstfmt=FORMAT'.\n",srcpath);
      free(src);
      return -2;
    }
  }
  
  /* Call out for the conversion dispatch.
   * Some combinations produce regular files and some directories.
   * Dispatcher returns >0 if our output encoder was used, then we write the file.
   * If it returns 0, we assume it's taken care of.
   */
  struct sr_encoder dst={0};
  int err=unmac_convert_file_dispatch(&dst,dstpath,dstfmt,srcpath,srcfmt,src,srcc);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error converting from format %d to format %d.\n",srcpath,srcfmt,dstfmt);
    free(src);
    sr_encoder_cleanup(&dst);
    return -2;
  }
  
  if (err>0) {
    if (file_write(dstpath,dst.v,dst.c)<0) {
      fprintf(stderr,"%s: Failed to write %d-byte file.\n",dstpath,dst.c);
      free(src);
      sr_encoder_cleanup(&dst);
      return -2;
    }
  }
  
  sr_encoder_cleanup(&dst);
  free(src);
  return 0;
}

/* Convert, main entry point.
 */
 
int unmac_main_convert() {

  if (!g.dstpath||!g.srcpath) {
    fprintf(stderr,"%s: Input and output path required.\n",g.exename);
    return -2;
  }
  
  if (file_get_type(g.dstpath)) {
    fprintf(stderr,"%s: Output file already exists.\n",g.dstpath);
    return -2;
  }
  
  char srcftype=file_get_type(g.srcpath);
  switch (srcftype) {
    case 'f': return unmac_convert_file(g.dstpath,g.srcpath);
    case 'd': return unmac_convert_directory(g.dstpath,g.srcpath);
    case 0: fprintf(stderr,"%s: File not found.\n",g.srcpath); return -2;
    default: fprintf(stderr,"%s: Expected directory or regular file.\n",g.srcpath); return -2;
  }
}
