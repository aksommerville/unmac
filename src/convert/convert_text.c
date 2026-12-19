#include "unmac.h"

/* Text from TMPL.
 */
 
int unmac_decode_tmpl(struct sr_encoder *dst,const void *src,int srcc,const char *refname) {
  /* Input is dead simple. Zero or more of:
   *    1 Name length.
   *  ... Name.
   *    4 Type.
   */
  const uint8_t *SRC=src;
  int srcp=0;
  while (srcp<srcc) {
    int namec=SRC[srcp++];
    if (srcp>srcc-namec-4) break;
    const char *name=(char*)(SRC+srcp);
    srcp+=namec;
    const char *type=(char*)(SRC+srcp);
    srcp+=4;
    if (sr_encode_fmt(dst,"%.4s %.*s\n",type,namec,name)<0) return -1;
  }
  // If we stopped short, hexdump whatever's left on one line.
  if (srcp<srcc) {
    if (sr_encode_u8(dst,'#')<0) return -1;
    for (;srcp<srcc;srcp++) {
      if (sr_encode_fmt(dst," %02x",SRC[srcp])<0) return -1;
    }
    if (sr_encode_u8(dst,0x0a)<0) return -1;
  }
  return 0;
}
