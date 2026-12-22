#include "unmac.h"

/* Modernize in memory, the main dispatcher.
 */
 
int unmac_modernize(struct sr_encoder *dst,const void *src,int srcc,int srcfmt,const char *srcpath,void *sfxpp) {
  int dstc0=dst->c;
  int err=-1;
  #define SFX(s) { if (sfxpp) *(const void**)sfxpp=(s); }
  switch (srcfmt) {
  
    // PICT is its own thing.
    case FORMAT_PICT: {
        SFX(".png")
        if ((err=unmac_png_from_pict(dst,src,srcc,srcpath))<0) return err;
      } return 1;
    
    // Other graphics resources all go thru the "pixmap" unit.
    case FORMAT_ICON: case FORMAT_ics4: case FORMAT_ics8: case FORMAT_icl4: case FORMAT_icl8:
    case FORMAT_ICN: case FORMAT_ics: case FORMAT_cicn:
    //case FORMAT_icns:
    //case FORMAT_SICN:
    //case FORMAT_CURS: case FORMAT_crsr:
    //case FORMAT_ppat: case FORMAT_PAT: case FORMAT_PAT_: 
    case FORMAT_clut: case FORMAT_pltt: {
        SFX(".png")
        if ((err=unmac_png_from_icon(dst,src,srcc,srcpath,srcfmt))<0) return err;
      } return 1;
    
    // TMPL is its own thing, my own invention (but not surprising).
    case FORMAT_TMPL: {
        SFX(".retmpl")
        if ((err=unmac_decode_tmpl(dst,src,srcc,srcpath))<0) return err;
      } return 1;
    
    // snd can convert to WAV if it's a single format-one buffer command, as it always is.
    case FORMAT_snd: {
        SFX(".wav")
        if ((err=unmac_wav_from_snd(dst,src,srcc,srcpath))<0) return err;
      } return 1;
    
    case FORMAT_FOND: break;//TODO
    case FORMAT_FONT: break;//TODO
    case FORMAT_NFNT: break;//TODO
    case FORMAT_movv: break;//TODO
    case FORMAT_sfnt: break;//TODO
    case FORMAT_STR: break;//TODO
    case FORMAT_STR_: break;//TODO
    case FORMAT_styl: break;//TODO
    case FORMAT_wstr: break;//TODO
  }
  #undef SFX
  return 0;
}

/* Convert one regular file.
 */

int unmac_modernize_file(const char *dstpath,const char *srcpath) {

  void *serial=0;
  int serialc=file_read(&serial,srcpath);
  if (serialc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",srcpath);
    return -2;
  }
  
  int format=unmac_guess_format(srcpath,serial,serialc,g.srcfmt);
  const char *sfx=0;
  struct sr_encoder cvt={0};
  int err=unmac_modernize(&cvt,serial,serialc,format,srcpath,&sfx);
  if (err<0) { // Eat errors from modernizer and try again verbatim.
    fprintf(stderr,"%s:WARNING: Conversion failed. Will copy verbatim.\n",srcpath);
    err=0;
    sr_encoder_cleanup(&cvt);
    memset(&cvt,0,sizeof(struct sr_encoder));
  } else if (!err) { // Modernizer explicitly noop'd; quietly emit verbatim.
    sr_encoder_cleanup(&cvt);
    memset(&cvt,0,sizeof(struct sr_encoder));
  }
  
  char extrapath[1024];
  const void *towrite=serial;
  int towritec=serialc;
  if (cvt.c) {
    towrite=cvt.v;
    towritec=cvt.c;
    if (sfx&&sfx[0]) {
      int extrapathc=snprintf(extrapath,sizeof(extrapath),"%s%s",dstpath,sfx);
      if ((extrapathc<1)||(extrapathc>=sizeof(extrapath))) {
        sr_encoder_cleanup(&cvt);
        free(serial);
        return -1;
      }
      dstpath=extrapath;
    }
  }
  
  if (file_write(dstpath,towrite,towritec)<0) {
    fprintf(stderr,"%s: Failed to write %d-byte file.\n",dstpath,towritec);
    free(serial);
    sr_encoder_cleanup(&cvt);
    return -2;
  }
  free(serial);
  sr_encoder_cleanup(&cvt);
  return 0;
}

/* Convert directory.
 */
 
static int unmac_modernize_dir_cb(const char *path,const char *base,char ftype,void *userdata) {
  const char *dstroot=userdata;
  if (!ftype) ftype=file_get_type(path);
  char dstpath[1024];
  int dstpathc=snprintf(dstpath,sizeof(dstpath),"%s/%s",dstroot,base);
  if ((dstpathc<1)||(dstpathc>=sizeof(dstpath))) return -1;
  if (ftype=='f') {
    return unmac_modernize_file(dstpath,path);
  } else if (ftype=='d') {
    return unmac_modernize_dir(dstpath,path);
  } else {
    fprintf(stderr,"%s: Ignoring input file due to unexpected type '%c'\n",path,ftype);
  }
  return 0;
}

int unmac_modernize_dir(const char *dstpath,const char *srcpath) {
  if (dir_mkdir(dstpath)<0) {
    fprintf(stderr,"%s: mkdir failed\n",dstpath);
    return -2;
  }
  int err=dir_read(srcpath,unmac_modernize_dir_cb,(void*)dstpath);
  if (err<0) {
    dir_rmrf(dstpath);
    return err;
  }
  return 0;
}
