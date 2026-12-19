#include "unmac.h"

static int unmac_convert_directory(const char *dstpath,const char *srcpath);

/* Convert one regular file.
 */
 
static int unmac_convert_file(const char *dstpath,const char *srcpath) {

  struct file *srcfile=file_new_read(srcpath,-1);
  if (!srcfile) {
    fprintf(stderr,"%s: Failed to read file.\n",srcpath);
    return -2;
  }
  
  int format=unmac_guess_format(srcfile);
  int err=0;
  const char *sfx=0;
  struct sr_encoder cvt={0};
  switch (format) {
    case FORMAT_PICT: err=unmac_png_from_pict(&cvt,srcfile->data,srcfile->datac,srcpath); sfx=".png"; break;
    case FORMAT_ICON: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,32,1,0,srcpath); sfx=".png"; break;
    case FORMAT_cicn: break;//TODO This should work, but is currently defeating me: err=unmac_png_from_cicn(&cvt,srcfile->data,srcfile->datac,srcpath); sfx=".png"; break;
    case FORMAT_ics4: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,16,4,0,srcpath); sfx=".png"; break;
    case FORMAT_ics8: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,16,8,0,srcpath); sfx=".png"; break;
    case FORMAT_icl4: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,32,4,0,srcpath); sfx=".png"; break;
    case FORMAT_icl8: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,32,8,0,srcpath); sfx=".png"; break;
    case FORMAT_ICN: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,32,1,1,srcpath); sfx=".png"; break;
    case FORMAT_ics: err=unmac_png_from_icon(&cvt,srcfile->data,srcfile->datac,16,1,1,srcpath); sfx=".png"; break;
    case FORMAT_icns: break;//TODO
    case FORMAT_CURS: break;//TODO
    case FORMAT_PAT: break;//TODO
    case FORMAT_PAT_: break;//TODO
    case FORMAT_POST: break;//TODO
    case FORMAT_SICN: break;//TODO
    case FORMAT_crsr: break;//TODO
    case FORMAT_ppat: break;//TODO
    case FORMAT_snd: break;//TODO
    case FORMAT_FOND: break;//TODO
    case FORMAT_FONT: break;//TODO
    case FORMAT_NFNT: break;//TODO
    case FORMAT_clut: break;//TODO
    case FORMAT_pltt: break;//TODO
    case FORMAT_movv: break;//TODO
    case FORMAT_sfnt: break;//TODO
    case FORMAT_TMPL: err=unmac_decode_tmpl(&cvt,srcfile->data,srcfile->datac,srcpath); sfx=".retmpl"; break;
    case FORMAT_STR: break;//TODO
    case FORMAT_STR_: break;//TODO
    case FORMAT_styl: break;//TODO
    case FORMAT_wstr: break;//TODO
  }
  if (err<0) {
    fprintf(stderr,"%s:WARNING: Conversion failed. Will copy verbatim.\n",srcpath);
    sfx=0;
    sr_encoder_cleanup(&cvt);
    memset(&cvt,0,sizeof(struct sr_encoder));
  }
  
  char extrapath[1024];
  const void *towrite=srcfile->data;
  int towritec=srcfile->datac;
  if (cvt.c) {
    towrite=cvt.v;
    towritec=cvt.c;
    if (sfx&&sfx[0]) {
      int extrapathc=snprintf(extrapath,sizeof(extrapath),"%s%s",dstpath,sfx);
      if ((extrapathc<1)||(extrapathc>=sizeof(extrapath))) {
        sr_encoder_cleanup(&cvt);
        file_del(srcfile);
        return -1;
      }
      dstpath=extrapath;
    }
  }
  
  if (file_write(dstpath,towrite,towritec)<0) {
    fprintf(stderr,"%s: Failed to write %d-byte file.\n",dstpath,towritec);
    file_del(srcfile);
    sr_encoder_cleanup(&cvt);
    return -2;
  }
  file_del(srcfile);
  sr_encoder_cleanup(&cvt);
  return 0;
}

/* Convert directory.
 */
 
static int unmac_convert_directory_cb(const char *path,const char *base,char ftype,void *userdata) {
  const char *dstroot=userdata;
  if (!ftype) ftype=file_get_type(path);
  char dstpath[1024];
  int dstpathc=snprintf(dstpath,sizeof(dstpath),"%s/%s",dstroot,base);
  if ((dstpathc<1)||(dstpathc>=sizeof(dstpath))) return -1;
  if (ftype=='f') {
    return unmac_convert_file(dstpath,path);
  } else if (ftype=='d') {
    return unmac_convert_directory(dstpath,path);
  } else {
    fprintf(stderr,"%s: Ignoring input file due to unexpected type '%c'\n",path,ftype);
  }
  return 0;
}
 
static int unmac_convert_directory(const char *dstpath,const char *srcpath) {
  
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    return -2;
  }
  
  int err=dir_read(srcpath,unmac_convert_directory_cb,(void*)dstpath);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error during conversion.\n",srcpath);
    dir_rmrf(dstpath);
    return -2;
  }
  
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
