#include "unmac.h"

/* Callback for a resource fork.
 */
 
static int unmac_list_cb_res(const void *type,uint16_t rid,const void *v,int c,const char *name,int namec,uint8_t attr,void *userdata) {
  char sanetype[4];
  memcpy(sanetype,type,4);
  unmac_sanitize_string_in_place(sanetype,4,4);
  char sanename[256];
  if ((namec<0)||(namec>sizeof(sanename))) {
    namec=0;
  } else {
    memcpy(sanename,name,namec);
    unmac_sanitize_string_in_place(sanename,namec,sizeof(sanename));
  }
  fprintf(stdout,"  %.4s %6d %6d '%.*s'\n",sanetype,(int16_t)rid,c,namec,sanename);
  return 0;
}

/* Decode and print details from an encoded MacBinary header.
 * Also use this for BinHex, since we have a convenient converter.
 */
 
static int unmac_list_macbinary(const void *serial128,const char *path,int filelen,const char *fmtname) {
  struct macbinary_finfo finfo={0};
  if (macbinary_finfo_decode(&finfo,serial128,128)<0) return -1;
  finfo.namec=unmac_sanitize_string_in_place(finfo.name,finfo.namec,sizeof(finfo.name));
  unmac_sanitize_string_in_place(finfo.type,4,4);
  unmac_sanitize_string_in_place(finfo.creator,4,4);
  unmac_sanitize_string_in_place(finfo.signature,4,4);
  fprintf(stdout,"%s: %d bytes %s:\n",path,filelen,fmtname);
  fprintf(stdout,"      name: '%.*s'\n",finfo.namec,finfo.name);
  fprintf(stdout,"      type: '%.4s'\n",finfo.type);
  fprintf(stdout,"   creator: '%.4s'\n",finfo.creator);
  fprintf(stdout,"     flags: 0x%04x\n",finfo.flags);
  fprintf(stdout,"      data: %d\n",finfo.datac);
  fprintf(stdout,"       res: %d\n",finfo.resc);
  // That's all BinHex gets.
  // MacBinary has a bunch more that might be interesting: ctime,mtime,commentc,extended_flags,version...
  return 0;
}

/* List regular file.
 */
 
static int unmac_list_file(const char *path) {
  void *serial=0;
  int serialc=file_read(&serial,path);
  if (serialc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",path);
    return -2;
  }
  
  int format=unmac_guess_format(path,serial,serialc,g.srcfmt);
  switch (format) {

    // RESOURCES: Dump a list of every resource.
    case FORMAT_RESOURCES: {
        struct resfork *resfork=resfork_new_borrow(serial,serialc);
        if (!resfork) goto _decode_fail_;
        fprintf(stdout,"%s: Resource fork:\n",path);
        resfork_for_each(resfork,unmac_list_cb_res,0);
        resfork_del(resfork);
      } break;
      
    // BINHEX and MACBINARY: Show finfo in more detail than 'describe'.
    case FORMAT_BINHEX: {
        struct binhex_finfo finfo={0};
        if (binhex_decode(0,0,&finfo,serial,serialc,path)<0) goto _decode_fail_;
        char mb[128];
        int mbc=binhex_finfo_to_macbinary(mb,sizeof(mb),&finfo);
        if (mbc!=128) goto _decode_fail_;
        if (unmac_list_macbinary(mb,path,serialc,"BinHex")<0) goto _decode_fail_;
      } break;
    case FORMAT_MACBINARY: {
        if (serialc<128) goto _decode_fail_;
        if (unmac_list_macbinary(serial,path,serialc,"MacBinary")<0) goto _decode_fail_;
      } break;
      
    // COMPACTPRO, STUFFIT, and HFS should show a listing. But we're not doing those.

    // Simple answers.
    case FORMAT_EMPTY: fprintf(stdout,"%s: Empty.\n",path); break;
    case FORMAT_BINARY: fprintf(stdout,"%s: Unknown binary, %d bytes.\n",path,serialc); break;
    case FORMAT_TEXT: fprintf(stdout,"%s: Text, %d bytes.\n",path,serialc); break;
    default: _decode_fail_: fprintf(stdout,"%s: Unknown format or failed to decode, %d bytes.\n",path,serialc); break;
  }
  
  free(serial);
  return 0;
}

/* List directory.
 */
 
static int unmac_list_dir_cb(const char *path,const char *base,char ftype,void *userdata) {
  if (!ftype) ftype=file_get_type(path);
  switch (ftype) {
    // Should we do anything useful with the regular files? We could unmac_list_file() them? Or try to infer type and report that?
    // But I'm thinking unconstrained recursive walk of a directory is already dangerous. Need to cut it off somewhere.
    case 'f': fprintf(stdout,"%s\n",path); return 0;
    case 'd': return dir_read(path,unmac_list_dir_cb,0);
    default: fprintf(stdout,"%s: Unexpected file type '%c'\n",path,ftype); return 0;
  }
}
 
static int unmac_list_dir(const char *path) {
  return dir_read(path,unmac_list_dir_cb,0);
}

/* Main entry point.
 */
 
int unmac_main_list() {
  if (!g.srcpath) {
    fprintf(stderr,"%s: Input path required.\n",g.exename);
    return -2;
  }
  char ftype=file_get_type(g.srcpath);
  switch (ftype) {
    case 0: fprintf(stderr,"%s: Failed to stat.\n",g.exename); return -2;
    case 'f': return unmac_list_file(g.srcpath);
    case 'd': return unmac_list_dir(g.srcpath);
    default: fprintf(stderr,"%s: Unexpected file type '%c'\n",g.exename,ftype); return -2;
  }
}
