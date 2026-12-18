#include "unmac.h"
#include <sys/stat.h>

/* Describe regular file.
 */
 
static int unmac_describe_file(const char *path) {
  struct file *file=file_new_read(path,-1);
  if (!file) {
    fprintf(stderr,"%s: Failed to read file.\n",path);
    return -2;
  }
  
  int format=unmac_guess_format(file);
  switch (format) {
    
    case FORMAT_EMPTY: {
        fprintf(stdout,"%s: Empty\n",path);
      } break;
      
    case FORMAT_DIRECTORY: { // Really shouldn't happen; we checked for directories earlier.
        fprintf(stdout,"%s: Directory?\n",path);
      } break;
      
    case FORMAT_BINARY: {
        fprintf(stdout,"%s: %d bytes binary.\n",path,file->datac);
      } break;
      
    case FORMAT_TEXT: {
        fprintf(stdout,"%s: %d bytes text.\n",path,file->datac);
      } break;
      
    case FORMAT_RESOURCES: {
        //TODO Gather a summary like count of resources.
        fprintf(stdout,"%s: Resources.\n",path);
      } break;
      
    case FORMAT_BINHEX: {
        //TODO Grab some facts about the inner file.
        fprintf(stdout,"%s: BinHex.\n",path);
      } break;
      
    case FORMAT_MACBINARY: {
        //TODO Grab some facts about the inner file.
        fprintf(stdout,"%s: MacBinary.\n",path);
      } break;
      
    case FORMAT_COMPACTPRO: {
        //TODO Grab some facts about the inner file.
        fprintf(stdout,"%s: CompactPro.\n",path);
      } break;
      
    case FORMAT_STUFFIT: {
        //TODO Grab some facts about the inner file.
        fprintf(stdout,"%s: StuffIt.\n",path);
      } break;
      
    case FORMAT_HFS: {
        //TODO Count of files etc.
        fprintf(stdout,"%s: HFS disk image.\n",path);
      } break;
      
    default: {
        fprintf(stdout,"%s: Unknown format.\n",path);
      }
  }
  file_del(file);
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
