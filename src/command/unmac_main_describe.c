#include "unmac.h"
#include <sys/stat.h>

/* Digest of a resource fork.
 */
 
struct unmac_res_digest {
  int resc;
  int typec;
  char pvtype[4];
};

static int unmac_cb_res_digest(const void *type,uint16_t rid,const void *v,int c,const char *name,int namec,uint8_t attr,void *userdata) {
  struct unmac_res_digest *digest=userdata;
  digest->resc++;
  // Types are naturally grouped before reporting, so we only need to look for changes of type.
  if (memcmp(type,digest->pvtype,4)) {
    memcpy(digest->pvtype,type,4);
    digest->typec++;
  }
  return 0;
}

/* Describe regular file.
 */
 
static int unmac_describe_file(const char *path) {

  void *serial=0;
  int serialc=file_read(&serial,path);
  if (serialc<0) {
    fprintf(stderr,"%s: Failed to read file.\n",path);
    return -2;
  }
  
  int format=unmac_guess_format(path,serial,serialc,0);
  switch (format) {
    
    case FORMAT_EMPTY: {
        fprintf(stdout,"%s: Empty\n",path);
      } break;
      
    case FORMAT_BINARY: {
        fprintf(stdout,"%s: %d bytes binary.\n",path,serialc);
      } break;
      
    case FORMAT_TEXT: {
        fprintf(stdout,"%s: %d bytes text.\n",path,serialc);
      } break;
      
    case FORMAT_RESOURCES: {
        struct resfork *resfork=resfork_new_borrow(serial,serialc);
        if (resfork) {
          struct unmac_res_digest digest={0};
          resfork_for_each(resfork,unmac_cb_res_digest,&digest);
          resfork_del(resfork);
          fprintf(stdout,"%s: Resources, %d bytes total. %d resources of %d distinct types.\n",path,serialc,digest.resc,digest.typec);
        } else {
          fprintf(stdout,"%s: Resources, %d bytes total. Failed to decode.\n",path,serialc);
        }
      } break;
      
    case FORMAT_BINHEX: {
        struct binhex_finfo finfo={0};
        if (binhex_decode(0,0,&finfo,serial,serialc,path)>=0) {
          unmac_sanitize_string_in_place(finfo.type,4,4);
          unmac_sanitize_string_in_place(finfo.creator,4,4);
          finfo.namec=unmac_sanitize_string_in_place(finfo.name,finfo.namec,sizeof(finfo.name));
          fprintf(stderr,
            "%s: %d bytes BinHex. flags=0x%04x type='%.4s' creator='%.4s' name='%.*s' data=%d res=%d\n",
            path,serialc,finfo.flags,finfo.type,finfo.creator,finfo.namec,finfo.name,finfo.datac,finfo.resc
          );
        } else {
          fprintf(stdout,"%s: %d bytes alleged BinHex, but decode failed.\n",path,serialc);
        }
      } break;
      
    case FORMAT_MACBINARY: {
        struct macbinary_finfo finfo={0};
        if ((serialc>=128)&&(macbinary_finfo_decode(&finfo,serial,128)>=0)) {
          unmac_sanitize_string_in_place(finfo.type,4,4);
          unmac_sanitize_string_in_place(finfo.creator,4,4);
          finfo.namec=unmac_sanitize_string_in_place(finfo.name,finfo.namec,sizeof(finfo.name));
          fprintf(stderr,
            "%s: %d bytes MacBinary. flags=0x%04x type='%.4s' creator='%.4s' name='%.*s' data=%d res=%d\n",
            path,serialc,finfo.flags,finfo.type,finfo.creator,finfo.namec,finfo.name,finfo.datac,finfo.resc
          );
        } else {
          fprintf(stdout,"%s: %d bytes alleged MacBinary, but decode failed.\n",path,serialc);
        }
      } break;
      
    case FORMAT_COMPACTPRO: {
        fprintf(stdout,"%s: CompactPro. Use 'unar' to extract; unmac won't be doing that.\n",path);
      } break;
      
    case FORMAT_STUFFIT: {
        fprintf(stdout,"%s: StuffIt. Use 'unar' to extract; unmac won't be doing that.\n",path);
      } break;
      
    case FORMAT_HFS: {
        fprintf(stdout,"%s: HFS disk image. Use 'hfsutils' to extract; unmac won't be doing that.\n",path);
      } break;
      
    default: {
        fprintf(stdout,"%s: Unknown format.\n",path);
      }
  }
  free(serial);
  return 0;
}

/* Describe directory.
 */
 
struct unmac_dirdesc {
  int filec;
  int dirc;
  int otherc;
  int total; // Sum of file sizes, saturate at INT_MAX.
};

static int unmac_describe_dir_cb(const char *path,const char *base,char ftype,void *userdata) {
  struct unmac_dirdesc *dirdesc=userdata;
  struct stat st={0};
  if (stat(path,&st)<0) return -1;
  if (S_ISREG(st.st_mode)) {
    dirdesc->filec++;
    if (dirdesc->total>INT_MAX-st.st_size) dirdesc->total=INT_MAX;
    else dirdesc->total+=st.st_size;
  } else if (S_ISDIR(st.st_mode)) {
    dirdesc->dirc++;
    return dir_read(path,unmac_describe_dir_cb,dirdesc);
  } else {
    dirdesc->otherc++;
  }
  return 0;
}
 
static int unmac_describe_dir(const char *path) {
  struct unmac_dirdesc dirdesc={0};
  int err=dir_read(path,unmac_describe_dir_cb,&dirdesc);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error reading directory.\n",path);
    return -2;
  }
  char lendesc[32];
  int lendescc;
  int n;
  if ((dirdesc.total<0)||(dirdesc.total>=INT_MAX)) {
    lendescc=snprintf(lendesc,sizeof(lendesc),"(overflow; >2GB)");
  } else if (n=dirdesc.total>>30) {
    lendescc=snprintf(lendesc,sizeof(lendesc),"%d GB",n);
  } else if (n=dirdesc.total>>20) {
    lendescc=snprintf(lendesc,sizeof(lendesc),"%d MB",n);
  } else if (n=dirdesc.total>>10) {
    lendescc=snprintf(lendesc,sizeof(lendesc),"%d kB",n);
  } else {
    lendescc=snprintf(lendesc,sizeof(lendesc),"%d B",n);
  }
  if ((lendescc<0)||(lendescc>=sizeof(lendesc))) lendescc=0;
  fprintf(stdout,
    "%s: Directory containing %d files totalling %.*s in %d sub-directories. %d unexpected-type files.\n",
    path,dirdesc.filec,lendescc,lendesc,dirdesc.dirc,dirdesc.otherc
  );
  return 0;
}

/* Main entry point.
 */
 
int unmac_main_describe() {
  if (!g.srcpath) {
    fprintf(stderr,"%s: Input path required.\n",g.exename);
    return -2;
  }
  // We could just file_new_read() it, but that would be massively wasteful for directories.
  char ftype=file_get_type(g.srcpath);
  if (!ftype) {
    fprintf(stderr,"%s: No such file or failed to stat.\n",g.srcpath);
    return -2;
  }
  if (ftype=='f') {
    return unmac_describe_file(g.srcpath);
  }
  if (ftype=='d') {
    return unmac_describe_dir(g.srcpath);
  }
  fprintf(stderr,"%s: Expected directory or regular file.\n",g.srcpath);
  return -2;
}
