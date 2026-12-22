#include "unmac.h"

/* Hex dump to stderr, for troubleshooting.
 */
 
void unmac_dump_hex(const void *src,int srcc,const char *comment) {
  const uint8_t *SRC=src;
  int srcp=0;
  if (comment) fprintf(stderr,"%s\n",comment);
  while (srcp<srcc) {
    fprintf(stderr,"%08x",srcp);
    int i=16;
    for (;i-->0;srcp++) {
      if (srcp>=srcc) break;
      fprintf(stderr," %02x",SRC[srcp]);
    }
    fprintf(stderr,"\n");
  }
  fprintf(stderr,"%08x\n",srcc);
}

/* Sanitize OSTypes for display or use in paths.
 */
 
int unmac_repr_ostype(char *dst,int dsta,const void *src) {
  const uint8_t *SRC=src;
  int dstc=0,srcp=0;
  for (;srcp<4;srcp++) {
    if (
      ((SRC[srcp]>='A')&&(SRC[srcp]<='Z'))||
      ((SRC[srcp]>='a')&&(SRC[srcp]<='z'))||
      ((SRC[srcp]>='0')&&(SRC[srcp]<='9'))||
      (SRC[srcp]=='_')
    ) {
      if (dstc<dsta) dst[dstc]=SRC[srcp];
      dstc++;
    } else {
      if (dstc<=dsta-3) {
        dst[dstc++]='%';
        dst[dstc++]="0123456789abcdef"[SRC[srcp]>>4];
        dst[dstc++]="0123456789abcdef"[SRC[srcp]&15];
      } else dstc++;
    }
  }
  if (dstc<dsta) dst[dstc]=0;
  return dstc;
}

int unmac_eval_ostype(void *dst,const char *src,int srcc) {
  char *DST=dst;
  int dstc=0,srcp=0;
  while (srcp<srcc) {
    if (dstc>=4) return -1;
    if ((src[srcp]=='%')&&(srcp<=srcc-3)) {
      int hi=sr_digit_eval(src[srcp+1]);
      int lo=sr_digit_eval(src[srcp+2]);
      if ((hi>=0)&&(lo>=0)&&(hi<16)&&(lo<16)) {
        DST[dstc++]=(hi<<4)|lo;
        srcp+=3;
        continue;
      }
    }
    DST[dstc++]=src[srcp++];
  }
  if (dstc<4) return -1;
  return 4;
}

/* Sanitize resource names for inclusion in a file name.
 */

int unmac_sanitize_file_name(char *dst,int dsta,const char *src,int srcc) {
  if (!src) {
    if (dst&&(dsta>=1)) dst[0]=0;
    return 0;
  }
  if (srcc<0) { srcc=0; while (src[srcc]) srcc++; }
  int dstc=0,srcp=0;
  while (srcp<srcc) {
    char ch=src[srcp++];
    if (
      ((ch>='a')&&(ch<='z'))||
      ((ch>='A')&&(ch<='Z'))||
      ((ch>='0')&&(ch<='9'))||
      (ch=='_')
    ) { // Letters, digits, and underscore are fine.
      if (dstc<dsta) dst[dstc]=ch;
      dstc++;
    } else { // Everything else, url-encode.
      if (dstc<=dsta-3) {
        dst[dstc+0]='%';
        dst[dstc+1]="0123456789abcdef"[(ch>>4)&15];
        dst[dstc+2]="0123456789abcdef"[ch&15];
      }
      dstc+=3;
    }
  }
  if (dstc<dsta) dst[dstc]=0;
  return dstc;
}

/* Sanitize string in place.
 */

int unmac_sanitize_string_in_place(char *v,int c,int limit) {
  if (!v) return 0;
  if (c<0) { c=0; while (v[c]&&(c<limit)) c++; }
  else if (c>limit) c=limit;
  int i=c;
  for (;i-->0;v++) {
    if ((*v<0x20)||(*v>0x7e)) *v='?';
  }
  return c;
}
