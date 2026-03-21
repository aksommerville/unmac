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
      /*TODO general finfo
      if ((err=file_handoff_finfo(*dst,finfo.v,finfo.c))>=0) {
        finfo.v=0; finfo.c=0;
      }
      /**/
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
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

int macbinary_encode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
}

/* CompactPro.
 */
 
int compactpro_decode_file(struct file **dst,struct file *src) {
  fprintf(stderr,"TODO %s\n",__func__);//TODO
  return 0;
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
