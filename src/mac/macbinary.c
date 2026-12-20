#include "unmac.h"
#include "macbinary.h"
#include "crc.h"
#include "util/serial.h"
#include <string.h>
#include <stdio.h>
#include <limits.h>

/* Decode header.
 */
 
int macbinary_finfo_decode(struct macbinary_finfo *dst,const void *src,int srcc) {
  if (!dst||!src||(srcc<128)) return -1;
  memset(dst,0,sizeof(struct macbinary_finfo));
  const uint8_t *SRC=src;
  #define R16(p) ((SRC[p]<<8)|SRC[p+1])
  #define R32(p) ((SRC[p]<<24)|(SRC[p+1]<<16)|(SRC[p+2]<<8)|SRC[p+3])
  
  if (SRC[0]) return -1; // Old version number; must be zero.
  if (SRC[74]) return -1; // Reserved; must be zero.
  if (SRC[82]) return -1; // Reserved; must be zero.
  // 108..115 are also zero, but must be ignored.
  
  // Spec says name must not exceed 31, but there's 63 bytes here so that's what we allow.
  if ((dst->namec=SRC[1])>63) return -1;
  memcpy(dst->name,SRC+2,dst->namec);
  
  memcpy(dst->type,SRC+65,4);
  memcpy(dst->creator,SRC+69,4);
  dst->flags=(SRC[73]<<8)|SRC[101];
  dst->vertpos=R16(75);
  dst->horzpos=R16(77);
  dst->folderid=R16(79);
  dst->protect=SRC[81];
  dst->datac=R32(83);
  dst->resc=R32(87);
  dst->ctime=R32(91);
  dst->mtime=R32(95);
  dst->commentc=R16(99);
  memcpy(dst->signature,SRC+102,4);
  dst->name_script=SRC[106];
  dst->unpacked_size=R32(116);
  dst->extra_header=R16(120);
  dst->version=SRC[122];
  dst->min_version=SRC[123];
  dst->crc=R16(124);
  dst->extended_flags=SRC[107];
  
  #undef R16
  #undef R32
  return 128;
}

/* Encode header.
 */
 
int macbinary_finfo_encode(void *dst,int dsta,const struct macbinary_finfo *src) {
  if (!src) return -1;
  if ((src->namec<0)||(src->namec>63)) return -1;
  if (!dst||(dsta<0)) return 128;
  uint8_t *DST=dst;
  #define W16(p,fld) { DST[p]=src->fld>>8; DST[p+1]=src->fld; }
  #define W32(p,fld) { DST[p]=src->fld>>24; DST[p+1]=src->fld>>16; DST[p+2]=src->fld>>8; DST[p+3]=src->fld; }
  DST[0]=0; // Constant. "Version" in v1 but never used as such.
  DST[1]=src->namec;
  memcpy(DST+2,src->name,src->namec);
  memset(DST+2+src->namec,0,64-src->namec);
  memcpy(DST+65,src->type,4);
  memcpy(DST+69,src->creator,4);
  DST[73]=src->flags>>8; // LSB in [101].
  DST[74]=0; // Constant.
  W16(75,vertpos)
  W16(77,horzpos)
  W16(79,folderid)
  DST[81]=src->protect;
  DST[82]=0; // Constant.
  W32(83,datac)
  W32(87,resc)
  W32(91,ctime)
  W32(95,mtime)
  W16(99,commentc)
  DST[101]=src->flags; // MSB in [73].
  memcpy(DST+102,src->signature,4);
  DST[106]=src->name_script;
  DST[107]=src->extended_flags;
  memset(DST+108,0,8); // Reserved.
  W32(116,unpacked_size)
  W16(120,extra_header)
  DST[122]=src->version;
  DST[123]=src->min_version;
  uint16_t crc=crc_macb(dst,124,0);
  DST[124]=crc>>8;
  DST[125]=crc;
  DST[126]=DST[127]=0;
  #undef W16
  #undef W32
  return 128;
}

/* Decode.
 */
 
int macbinary_decode(
  struct sr_encoder *finfo,
  struct sr_encoder *data,
  struct sr_encoder *res,
  const void *src,int srcc
) {
  if (!src||(srcc<128)) return -1;
  const uint8_t *SRC=src;
  
  /* Decode the header, whether (finfo) exists or not.
   */
  struct macbinary_finfo hdr;
  if (macbinary_finfo_decode(&hdr,src,srcc)!=128) return -1;
  
  /* Pad data and resource lengths, confirm 31-bit and that they fit in the provided input.
   * It's OK if (src) has a tail.
   */
  int datalen=(hdr.datac+127)&~127;
  int reslen=(hdr.resc+127)&~127;
  int paylen=datalen+reslen;
  if ((datalen<0)||(reslen<0)||(paylen<0)||(128>srcc-paylen)) return -1;
  
  /* If version 2 or 3, validate CRC.
   * If it fails, just log it and carry on.
   */
  if (hdr.version>=129) {
    uint16_t crc=crc_macb(src,124,0);
    if (crc!=hdr.crc) {
      fprintf(stderr,"MacBinary CRC mismatch. Expected 0x%04x but computed 0x%04x. Proceeding anyway.\n",hdr.crc,crc);
    }
  }
  
  /* Copy chunks per provided output vectors.
   */
  if (finfo) {
    if (sr_encode_raw(finfo,src,128)<0) return -1;
  }
  if (data) {
    if (sr_encode_raw(data,SRC+128,hdr.datac)<0) return -1;
  }
  if (res) {
    if (sr_encode_raw(res,SRC+128+datalen,hdr.resc)<0) return -1;
  }

  return 0;
}

/* Encode.
 */

int macbinary_encode(
  struct sr_encoder *dst,
  const void *finfo,int finfoc, // 128 bytes or empty.
  const void *data,int datac,
  const void *res,int resc
) {

  // Carefully validate the length of everything.
  if (!dst) return -1;
  if (!finfo) finfoc=0; else if (finfoc!=128) return -1;
  if (!data) datac=0; else if (datac<0) return -1;
  if (!res) resc=0; else if (resc<0) return -1;
  if (datac>INT_MAX-resc) return -1;
  int datapad=(datac+127)&~127;
  int respad=(resc+127)&~127;
  if ((datapad<0)||(respad<0)) return -1;
  int paylen=datapad+respad;
  if ((paylen<0)||(paylen>INT_MAX-128)) return -1;
  
  /* Make up a header, or take it from (finfo).
   */
  struct macbinary_finfo hdr={0};
  if (finfoc) {
    if (macbinary_finfo_decode(&hdr,finfo,finfoc)!=128) return -1;
  } else {
    memcpy(hdr.name,"Untitled",8);
    hdr.namec=8;
    memcpy(hdr.type,"DATA",4);
    memcpy(hdr.creator,"????",4);
    memcpy(hdr.signature,"mBIN",4);
    hdr.version=130;
    hdr.min_version=129;
  }
  hdr.datac=datac;
  hdr.resc=resc;
  
  /* Reencode this header, and emit that.
   * Not what the caller gave us verbatim.
   * So we always emit correct lengths and CRC.
   */
  char rehdr[128];
  if (macbinary_finfo_encode(rehdr,128,&hdr)!=128) return -1;
  if (sr_encode_raw(dst,rehdr,128)<0) return -1;
  
  /* Then the two forks, padding to 128 bytes.
   */
  if (sr_encode_raw(dst,data,datac)<0) return -1;
  if (sr_encode_zero(dst,datapad-datac)<0) return -1;
  if (sr_encode_raw(dst,res,resc)<0) return -1;
  if (sr_encode_zero(dst,respad-resc)<0) return -1;

  return 0;
}
