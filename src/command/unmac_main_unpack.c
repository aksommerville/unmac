#include "unmac.h"

#if 0 /*XXX These must move into the "convert" command. */

/* Unpack BinHex.
 * We may produce up to 3 files.
 */
 
static int unmac_unpack_binhex(const char *dstpath,struct file *srcfile) {
  struct sr_encoder data={0};
  struct sr_encoder res={0};
  struct binhex_finfo finfo={0};
  struct file *dstfile=0;
  int err;
  
  if ((err=binhex_decode(&data,&res,&finfo,srcfile->data,srcfile->datac,srcfile->path))<0) goto _done_;
  dstfile=file_new_empty(dstpath,-1,'m');
  if (!dstfile) { err=-1; goto _done_; }
  file_handoff_data(dstfile,data.v,data.c); data.v=0;
  file_handoff_res(dstfile,res.v,res.c); res.v=0;
  {
    uint8_t mbfinfo[128]={0};
    if (binhex_finfo_to_macbinary(mbfinfo,sizeof(mbfinfo),&finfo)!=sizeof(mbfinfo)) {
      err=-1;
      goto _done_;
    }
    if ((err=file_set_finfo(dstfile,mbfinfo,sizeof(mbfinfo)))<0) goto _done_;
  }
  
  err=file_write_to_disk(dstfile);
  
 _done_:;
  sr_encoder_cleanup(&data);
  sr_encoder_cleanup(&res);
  file_del(dstfile);
  return err;
}

/* Unpack MacBinary.
 * We may produce up to 3 files.
 */
 
static int unmac_unpack_macbinary(const char *dstpath,struct file *srcfile) {
  struct sr_encoder data={0};
  struct sr_encoder res={0};
  struct sr_encoder finfo={0};
  struct file *dstfile=0;
  int err;
  
  if ((err=macbinary_decode(&finfo,&data,&res,srcfile->data,srcfile->datac))<0) goto _done_;
  dstfile=file_new_empty(dstpath,-1,'m');
  if (!dstfile) { err=-1; goto _done_; }
  file_handoff_data(dstfile,data.v,data.c); data.v=0;
  file_handoff_res(dstfile,res.v,res.c); res.v=0;
  file_handoff_finfo(dstfile,finfo.v,finfo.c); finfo.v=0;
  
  err=file_write_to_disk(dstfile);
  
 _done_:;
  sr_encoder_cleanup(&data);
  sr_encoder_cleanup(&res);
  sr_encoder_cleanup(&finfo);
  file_del(dstfile);
  return err;
}

/* Unpack resources: context and callback.
 */
 
struct unmac_unpack_resources_context {
  const char *dstpath;
  char pvtype[4];
};

static int unmac_unpack_resources_cb(const void *type,uint16_t rid,const void *v,int c,const char *name,int namec,uint8_t attr,void *userdata) {
  struct unmac_unpack_resources_context *ctx=userdata;
  
  char trepr[16];
  int treprc=unmac_repr_ostype(trepr,sizeof(trepr),type);
  if ((treprc<1)||(treprc>sizeof(trepr))) return -1;
  
  // Make the type directory if we need to.
  // We'll assume that there is never a leading "\0\0\0\0" type, because that would be insane.
  if (memcmp(ctx->pvtype,type,4)) {
    memcpy(ctx->pvtype,type,4);
    char path[1024];
    int pathc=snprintf(path,sizeof(path),"%s/%.*s",ctx->dstpath,treprc,trepr);
    if ((pathc<1)||(pathc>=sizeof(path))) return -1;
    if (dir_mkdir(path)<0) return -1;
  }
  
  char path[1024];
  int pathc=snprintf(path,sizeof(path),"%s/%.*s/%d",ctx->dstpath,treprc,trepr,rid);
  if ((pathc<1)||(pathc>=sizeof(path))) return -1;
  if (namec) {
    path[pathc++]='-';
    int err=unmac_sanitize_file_name(path+pathc,sizeof(path)-pathc,name,namec);
    if ((err<0)||(pathc>=sizeof(path)-err)) return -1;
    pathc+=err;
    path[pathc]=0;
  }
  
  if (file_write(path,v,c)<0) {
    fprintf(stderr,"%s: Failed to write %d-byte resource.\n",path,c);
    return -2;
  }
  return 0;
}

/* Unpack a resource fork.
 * We'll produce a file for each resource, potentially thousands of them, in the named directory.
 */
 
static int unmac_unpack_resources(const char *dstpath,struct file *srcfile) {
  
  if (file_get_type(dstpath)) {
    fprintf(stderr,"%s: Output file already exists.\n",dstpath);
    return -2;
  }
  
  const void *v=srcfile->res;
  int c=srcfile->resc;
  if (!c) {
    v=srcfile->data;
    c=srcfile->datac;
  }
  struct resfork *resfork=resfork_new_borrow(v,c);
  if (!resfork) {
    fprintf(stderr,"%.*s: Failed to decode resource fork.\n",srcfile->pathc,srcfile->path);
    return -2;
  }
  
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    resfork_del(resfork);
    return -2;
  }
  
  struct unmac_unpack_resources_context ctx={
    .dstpath=dstpath,
  };
  int err=resfork_for_each(resfork,unmac_unpack_resources_cb,&ctx);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error writing out resources.\n",dstpath);
    resfork_del(resfork);
    dir_rmrf(dstpath);
    return -2;
  }
  
  resfork_del(resfork);
  return 0;
}

/* Unpack an HFS image, StuffIt archive, or CompactPro archive.
 * (dstpath) is a directory that we'll create.
 */
 
static int unmac_unpack_hfs(const char *dstpath,struct file *srcfile) {
  /* I kind of doubt that I'll ever implement this.
   * Obviously, a whole filesystem decoder is a pretty big deal.
   * And hfsutils does pretty much everything I could want already.
   */
  fprintf(stderr,"TODO %s\n",__func__);
  return -2;
}
 
static int unmac_unpack_compactpro(const char *dstpath,struct file *srcfile) {
  /* unar handles compactpro. I don't think we need to.
   */
  fprintf(stderr,"TODO %s\n",__func__);
  return -2;
}
 
static int unmac_unpack_stuffit(const char *dstpath,struct file *srcfile) {
  /* unar handles stuffit. I don't think we need to.
   */
  fprintf(stderr,"TODO %s\n",__func__);
  return -2;
}

/* Main entry point.
 */
 
int unmac_main_unpack() {
  
  if (!g.dstpath||!g.srcpath) {
    fprintf(stderr,"%s: Input and output path required.\n",g.exename);
    return -2;
  }
  
  struct file *srcfile=file_new_read(g.srcpath,-1);
  if (!srcfile) {
    fprintf(stderr,"%s: Failed to read file.\n",g.srcpath);
    return -1;
  }
  
  int srcfmt=unmac_guess_format(srcfile);
  int err=-1;
  switch (srcfmt) {
    case FORMAT_RESOURCES: err=unmac_unpack_resources(g.dstpath,srcfile); break;
    case FORMAT_BINHEX: err=unmac_unpack_binhex(g.dstpath,srcfile); break;
    case FORMAT_MACBINARY: err=unmac_unpack_macbinary(g.dstpath,srcfile); break;
    case FORMAT_COMPACTPRO: err=unmac_unpack_compactpro(g.dstpath,srcfile); break;
    case FORMAT_STUFFIT: err=unmac_unpack_stuffit(g.dstpath,srcfile); break;
    case FORMAT_HFS: err=unmac_unpack_hfs(g.dstpath,srcfile); break;
  }
  
  file_del(srcfile);
  return err;
}

#endif
