/* convert_unpack.c
 * Conversions that produce a directory from a single file.
 * Resource, BinHex, MacBinary.
 */

#include "unmac.h"

/* Unpack resources callback.
 */
 
struct unmac_resctx {
  const char *dstroot;
  const char *refname;
  int modernize;
  char pvtype[4]; // Detect type changes, so we can make the directory first.
};

static int unmac_convert_directory_resources_cb(
  const void *type,uint16_t rid,
  const void *v,int c,
  const char *name,int namec,
  uint8_t attr,
  void *userdata
) {
  struct unmac_resctx *ctx=userdata;
  
  /* Compose the output file's path.
   */
  char sanetype[12];
  int sanetypec=unmac_sanitize_file_name(sanetype,sizeof(sanetype),type,4);
  if ((sanetypec<1)||(sanetypec>sizeof(sanetype))) return -1;
  char dstpath[1024];
  int dstpathc=snprintf(dstpath,sizeof(dstpath),"%s/%.*s/%d",ctx->dstroot,sanetypec,sanetype,rid);
  if ((dstpathc<1)||(dstpathc>=sizeof(dstpath))) return -1;
  if (namec) {
    dstpath[dstpathc++]='-';
    int err=unmac_sanitize_file_name(dstpath+dstpathc,sizeof(dstpath)-dstpathc,name,namec);
    if (dstpathc>=sizeof(dstpath)-err) return -1;
    dstpathc+=err;
  }
  
  /* If modernizing, try that and swap out (v,c) on success.
   * May append to (dstpath) too.
   */
  struct sr_encoder tmp={0};
  if (ctx->modernize) {
    int srcfmt=unmac_format_from_ostype(type);
    const char *sfx=0;
    int err=unmac_modernize(&tmp,v,c,srcfmt,ctx->refname,&sfx);
    if (err>=0) {
      int sfxc=0;
      if (sfx) while (sfx[sfxc]) sfxc++;
      if (dstpathc<sizeof(dstpath)-sfxc) {
        memcpy(dstpath+dstpathc,sfx,sfxc);
        dstpathc+=sfxc;
        dstpath[dstpathc]=0;
      }
      v=tmp.v;
      c=tmp.c;
    }
  }
  
  /* When the type changes, make a directory for it.
   * Resources are always reported grouped by type.
   */
  if (memcmp(ctx->pvtype,type,4)) {
    memcpy(ctx->pvtype,type,4);
    int sepp=-1;
    int p=dstpathc;
    while (p-->0) {
      if (dstpath[p]=='/') {
        sepp=p;
        break;
      }
    }
    if (sepp>=0) {
      dstpath[sepp]=0;
      if (dir_mkdir(dstpath)<0) {
        fprintf(stderr,"%s: mkdir failed\n",dstpath);
        sr_encoder_cleanup(&tmp);
        return -2;
      }
      dstpath[sepp]='/';
    }
  }
  
  /* And finally, write it out.
   */
  if (file_write(dstpath,v,c)<0) {
    fprintf(stderr,"%s: Failed to write %d-byte file.\n",dstpath,c);
    sr_encoder_cleanup(&tmp);
    return -2;
  }
  sr_encoder_cleanup(&tmp);
  return 0;
}

/* From resources.
 */
 
int unmac_convert_directory_resources(const char *dstpath,const void *src,int srcc,const char *refname,int modernize) {

  struct resfork *resfork=resfork_new_borrow(src,srcc);
  if (!resfork) {
    fprintf(stderr,"%s: Failed to decode resource fork.\n",refname);
    return -2;
  }
  
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    resfork_del(resfork);
    return -2;
  }
  
  struct unmac_resctx ctx={
    .dstroot=dstpath,
    .refname=refname,
    .modernize=modernize,
  };
  int err=resfork_for_each(resfork,unmac_convert_directory_resources_cb,&ctx);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error unpacking resource fork.\n",refname);
    dir_rmrf(dstpath);
    resfork_del(resfork);
    return -2;
  }
  
  resfork_del(resfork);
  return 0;
}

/* Create a regular file under existing directory (dstpath), if serial data is not empty.
 */
 
static int unmac_write_with_suffix(const char *dstpath,const char *refname,const char *suffix,const void *src,int srcc) {
  if (!src||(srcc<1)) return 0;
  
  const char *base=refname;
  int basec=0;
  int p=0;
  for (;refname[p];p++) {
    if (refname[p]=='/') {
      base=refname+p+1;
      basec=0;
    } else {
      basec++;
    }
  }
  char path[1024];
  int pathc=snprintf(path,sizeof(path),"%s/%.*s%s",dstpath,basec,base,suffix);
  if ((pathc<1)||(pathc>=sizeof(path))) return -1;
  
  return file_write(path,src,srcc);
}

/* From BinHex.
 */
 
int unmac_convert_directory_binhex(const char *dstpath,const void *src,int srcc,const char *refname) {
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    return -2;
  }
  struct sr_encoder data={0},res={0};
  struct binhex_finfo bhfinfo={0};
  char finfo[128]={0};
  int finfoc=0;
  int err=binhex_decode(&data,&res,&bhfinfo,src,srcc,refname);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Failed to decode MacBinary.\n",refname);
    err=-2;
    goto _done_;
  }
  finfoc=binhex_finfo_to_macbinary(finfo,sizeof(finfo),&bhfinfo);
  if ((finfoc<0)||(finfoc>sizeof(finfo))) finfoc=0;
  if (
    (unmac_write_with_suffix(dstpath,refname,".finfo",finfo,finfoc)<0)||
    (unmac_write_with_suffix(dstpath,refname,".data",data.v,data.c)<0)||
    (unmac_write_with_suffix(dstpath,refname,".rsrc",res.v,res.c)<0)
  ) {
    fprintf(stderr,"%s: Failed to write files.\n",dstpath);
    err=-2;
    goto _done_;
  }
 _done_:
  if (err<0) {
    dir_rmrf(dstpath);
  }
  sr_encoder_cleanup(&data);
  sr_encoder_cleanup(&res);
  return err;
}

/* From MacBinary.
 */
 
int unmac_convert_directory_macbinary(const char *dstpath,const void *src,int srcc,const char *refname) {
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    return -2;
  }
  struct sr_encoder finfo={0},data={0},res={0};
  int err=macbinary_decode(&finfo,&data,&res,src,srcc);
  if (err<0) {
    fprintf(stderr,"%s: Failed to decode MacBinary.\n",refname);
    err=-2;
    goto _done_;
  }
  if (
    (unmac_write_with_suffix(dstpath,refname,".finfo",finfo.v,finfo.c)<0)||
    (unmac_write_with_suffix(dstpath,refname,".data",data.v,data.c)<0)||
    (unmac_write_with_suffix(dstpath,refname,".rsrc",res.v,res.c)<0)
  ) {
    fprintf(stderr,"%s: Failed to write files.\n",dstpath);
    err=-2;
    goto _done_;
  }
 _done_:
  if (err<0) {
    dir_rmrf(dstpath);
  }
  sr_encoder_cleanup(&finfo);
  sr_encoder_cleanup(&data);
  sr_encoder_cleanup(&res);
  return err;
}
