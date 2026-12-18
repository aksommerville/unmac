#include "unmac.h"
#include "mac/binhex.h"
#include "mac/macbinary.h"
#include "mac/compactpro.h"
#include "mac/stuffit.h"
#include "mac/hfs.h"

/* Normalize suffix.
 */
 
int unmac_normalize_suffix(char *dst,int dsta,const char *path,int pathc) {
  if (!dst||(dsta<0)) dsta=0;
  if (!path) pathc=0; else if (pathc<0) { pathc=0; while (path[pathc]) pathc++; }
  const char *src=path+pathc;
  int srcc=0;
  for (;;) {
    src--;
    srcc++;
    if (srcc>pathc) return 0; // No dot in the path.
    if (src[0]=='/') return 0; // No dot in the basename.
    if (src[0]=='.') break; // Got it!
  }
  if (srcc>dsta) return srcc;
  int i=srcc;
  while (i-->0) {
    if ((src[i]>='A')&&(src[i]<='Z')) dst[i]=src[i]+0x20;
    else if ((src[i]<0x20)||(src[i]>=0x7f)) dst[i]='?';
    else dst[i]=src[i];
  }
  if (srcc<dsta) dst[srcc]=0;
  return srcc;
}

/* Guess format of file object.
 */
 
int unmac_guess_format(struct file *file) {
  if (!file) return FORMAT_EMPTY;
  if (file->mode=='d') return FORMAT_DIRECTORY;
  
  if (file->mode=='m') {
    //TODO If (finfo) exists, read the type out of that, maybe we recognize it.
    if (file->resc) return FORMAT_RESOURCES;
  }
  
  //TODO If there are formats knowable by suffix or OSType, which can be empty, check for those first.
  if (!file->datac) return FORMAT_EMPTY;
  
  //TODO MacBinary 2+ has a fairly distinctive signature.
  //TODO Other less reliable signatures.
  //TODO Distinguish text from binary.
  
  return FORMAT_BINARY;
}

#if 0 /*XXX dispatchers, from first attempt */

/* BinHex.
 */
 
int binhex_decode_file(struct file **dst,struct file *src) {
  if (file_assert_mode(src,'f')<0) return -2;
  
  struct sr_encoder data={0},res={0};
  struct binhex_finfo finfo={0};
  int err=binhex_decode(&data,&res,&finfo,src->data,src->datac,src->path);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%.*s: Unspecified error decoding BinHex.\n",src->pathc,src->path);
    sr_encoder_cleanup(&data);
    sr_encoder_cleanup(&res);
    return -2;
  }
  
  if (!(*dst=file_new_empty(src->path,src->pathc,'m'))) {
    sr_encoder_cleanup(&data);
    sr_encoder_cleanup(&res);
    return -1;
  }
  if ((err=file_handoff_data(*dst,data.v,data.c))>=0) {
    data.v=0; data.c=0;
    if ((err=file_handoff_res(*dst,res.v,res.c))>=0) {
      res.v=0; res.c=0;
      char finfoserial[128];
      int finfoserialc=binhex_finfo_to_macbinary(finfoserial,sizeof(finfoserial),&finfo);
      if ((finfoserialc<0)||(finfoserialc>sizeof(finfoserial))) {
        err=-1;
      } else {
        err=file_set_finfo(*dst,finfoserial,finfoserialc);
      }
    }
  }
  sr_encoder_cleanup(&data);
  sr_encoder_cleanup(&res);
  if (err<0) return -1;
  return 1;
}

int binhex_encode_file(struct file **dst,struct file *src) {
  if (file_assert_mac_or_regular(src)<0) return -2;
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

/* MacBinary.
 */
 
int macbinary_decode_file(struct file **dst,struct file *src) {
  if (file_assert_mac_or_regular(src)<0) return -2;
  
  struct sr_encoder finfo={0},data={0},res={0};
  if (macbinary_decode(&finfo,&data,&res,src->data,src->datac)<0) {
    fprintf(stderr,"%.*s: Failed to decode MacBinary.\n",src->pathc,src->path);
    sr_encoder_cleanup(&finfo);
    sr_encoder_cleanup(&data);
    sr_encoder_cleanup(&res);
    return -2;
  }
  
  // Take name from (finfo). Or default to (src)'s.
  const char *name=src->path;
  int namec=src->pathc;
  if (finfo.c==128) {
    const uint8_t *fv=finfo.v;
    if ((fv[1]>=1)&&(fv[1]<=31)) {
      name=(char*)(fv+2);
      namec=fv[1];
    }
  }
  
  if (!(*dst=file_new_empty(name,namec,'m'))) {
    sr_encoder_cleanup(&finfo);
    sr_encoder_cleanup(&data);
    sr_encoder_cleanup(&res);
    return -1;
  }
  // Yoink all three encoders.
  (*dst)->data=data.v;
  (*dst)->datac=data.c;
  (*dst)->res=res.v;
  (*dst)->resc=res.c;
  (*dst)->finfo=finfo.v;
  (*dst)->finfoc=finfo.c;
  
  return 1;
}

int macbinary_encode_file(struct file **dst,struct file *src) {
  // (src) can be a regular file, tho that's a little weird. It's usually 'm'.
  if (file_assert_mac_or_regular(src)<0) return -2;
  
  struct sr_encoder tmp={0};
  if (macbinary_encode(&tmp,src->finfo,src->finfoc,src->data,src->datac,src->res,src->resc)<0) {
    sr_encoder_cleanup(&tmp);
    fprintf(stderr,"%.*s: Failed to encode MacBinary.\n",src->pathc,src->path);
    return -2;
  }
  
  if (!(*dst=file_new_empty(src->path,src->pathc,'f'))) {
    sr_encoder_cleanup(&tmp);
    return -1;
  }
  (*dst)->data=tmp.v;
  (*dst)->datac=tmp.c;

  return 1;
}

/* CompactPro.
 */
 
static void compactpro_decrement_scratch1(struct file *file) {
  for (;file;file=file->parent) {
    file->scratch1--;
  }
}
 
int compactpro_decode_file(struct file **dst,struct file *src) {
  if (file_assert_mac_or_regular(src)<0) return -2;
  struct cpt_reader reader={0};
  if (cpt_reader_init(&reader,src->data,src->datac)<0) {
    if (reader.msgc) {
      fprintf(stderr,"%.*s: %.*s\n",src->pathc,src->path,reader.msgc,reader.msg);
    } else {
      fprintf(stderr,"%.*s: Failed to initialize CompactPro decoder.\n",src->pathc,src->path);
    }
    return -2;
  }

  if (!(*dst=file_new_empty(src->path,src->pathc,'d'))) return -1;
  struct file *dir=*dst;
  dir->scratch1=reader.filec;

  struct cpt_file file;
  int err;
  while ((err=cpt_reader_next(&file,&reader))>0) {
    compactpro_decrement_scratch1(dir);
    if ((dir->scratch1<0)&&dir->parent) dir=dir->parent;
    switch (file.ftype) {
    
      case 'f': {
          /**fprintf(stderr,
            "file '%.*s' vol=%d off=%d t='%.4s' c='%.4s' ct=%d mt=%d flag=0x%04x crc=0x%08x cptflag=0x%04x lens=%d,%d,%d,%d\n",
            file.namec,file.name,file.volume_number,file.offset,file.type,file.creator,
            file.ctime,file.mtime,file.flags,file.crc,file.cptflags,file.rcu,file.dcu,file.rcc,file.dcc
          );/**/
          struct sr_encoder data={0},res={0};
          if (cpt_unpack_file(&data,&res,&reader,&file)<0) {
            if (reader.msgc) fprintf(stderr,"%.*s: %.*s\n",src->pathc,src->path,reader.msgc,reader.msg);
            else fprintf(stderr,"%.*s: Unspecified error unpacking CompactPro archive member '%.*s'.\n",src->pathc,src->path,file.namec,file.name);
            sr_encoder_cleanup(&data);
            sr_encoder_cleanup(&res);
            return -2;
          }
          struct file *dstf=file_spawn_empty(dir,file.name,file.namec,'m');
          if (!dstf) return -1;
          if ((err=file_handoff_data(dstf,data.v,data.c))>=0) {
            data.v=0; data.c=0;
            if ((err=file_handoff_res(dstf,res.v,res.c))>=0) {
              res.v=0; res.c=0;
              char finfo[128];
              int finfoc=cpt_finfo_from_file(finfo,sizeof(finfo),&reader,&file);
              if ((finfoc>0)&&(finfoc<=sizeof(finfo))) {
                err=file_set_finfo(dstf,finfo,finfoc);
              }
            }
          }
          sr_encoder_cleanup(&data);
          sr_encoder_cleanup(&res);
          if (err<0) return err;
        } break;
        
      case 'd': {
          struct file *ndir=file_spawn_empty(dir,file.name,file.namec,'d');
          if (!ndir) return -1;
          ndir->scratch1=file.size;
          dir=ndir;
        } break;
      default: return -1;
    }
  }
  if (err<0) {
    if (reader.msgc) {
      fprintf(stderr,"%.*s: %.*s\n",src->pathc,src->path,reader.msgc,reader.msg);
    } else {
      fprintf(stderr,"%.*s: Failed to initialize CompactPro decoder.\n",src->pathc,src->path);
    }
    return -2;
  }
  return 1;
}

int compactpro_encode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

/* StuffIt.
 */
 
int stuffit_decode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

int stuffit_encode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

/* Disk images, assuming HFS if unspecified.
 */
 
int diskimage_decode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

int diskimage_encode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}
#endif
