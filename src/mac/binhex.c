#include "util/serial.h"
#include "binhex.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Convert finfo.
 */
 
int binhex_finfo_from_macbinary(struct binhex_finfo *finfo,const void *src,int srcc) {
  if (!finfo) return -1;
  if (!src) srcc=0;
  memset(finfo,0,sizeof(struct binhex_finfo));
  const uint8_t *SRC=src;
  int srcp=0;
  srcp++; // MacBinary version, don't record.
  if (srcp<srcc) { // Name.
    int namelen=SRC[srcp++];
    if (namelen>63) return -1;
    if (namelen>BINHEX_NAME_LIMIT) return -1;
    if (srcp>srcc-namelen) return -1;
    memcpy(finfo->name,SRC+srcp,namelen);
    finfo->namec=namelen;
    if (namelen<BINHEX_NAME_LIMIT) finfo->name[namelen]=0;
    srcp+=63;
  }
  if (srcp>srcc-4) return 0;
  memcpy(finfo->type,SRC+srcp,4);
  srcp+=4;
  if (srcp>srcc-4) return 0;
  memcpy(finfo->creator,SRC+srcp,4);
  srcp+=4;
  if (srcp>=srcc) return 0;
  finfo->flags=SRC[srcp++];
  return 0;
}
  
int binhex_finfo_to_macbinary(void *dst,int dsta,const struct binhex_finfo *finfo) {
  if (!dst||(dsta<128)||!finfo) return -1;
  uint8_t *DST=dst;
  int dstc=0;
  DST[dstc++]=0; // version
  if (finfo->namec>63) return -1;
  DST[dstc++]=finfo->namec;
  memcpy(DST+dstc,finfo->name,finfo->namec);
  dstc+=finfo->namec;
  memset(DST+dstc,0,63-finfo->namec);
  dstc=65;
  memcpy(DST+dstc,finfo->type,4);
  dstc+=4;
  memcpy(DST+dstc,finfo->creator,4);
  dstc+=4;
  DST[dstc++]=finfo->flags;
  memset(DST+dstc,0,9);
  dstc+=9;
  DST[dstc++]=finfo->datac>>24;
  DST[dstc++]=finfo->datac>>16;
  DST[dstc++]=finfo->datac>>8;
  DST[dstc++]=finfo->datac;
  DST[dstc++]=finfo->resc>>24;
  DST[dstc++]=finfo->resc>>16;
  DST[dstc++]=finfo->resc>>8;
  DST[dstc++]=finfo->resc;
  memset(DST+dstc,0,128-dstc);
  return 128;
}

/* Alphabet.
 */

const char alphabet[64]={
  0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,
  0x29,0x2a,0x2b,0x2c,0x2d,0x30,0x31,0x32,
  0x33,0x34,0x35,0x36,0x38,0x39,0x40,0x41,
  0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
  0x4a,0x4b,0x4c,0x4d,0x4e,0x50,0x51,0x52,
  0x53,0x54,0x55,0x56,0x58,0x59,0x5a,0x5b,
  0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x68,
  0x69,0x6a,0x6b,0x6c,0x6d,0x70,0x71,0x72,
};

static int binhex_digit_eval(char src) {
  int lo=0,hi=64;
  while (lo<hi) {
    int ck=(lo+hi)>>1;
    char q=alphabet[ck];
         if (src<q) hi=ck;
    else if (src>q) lo=ck+1;
    else return ck;
  }
  return -1;
}

/* CRC.
 */
 
static uint16_t binhex_crc_inner(uint16_t crc,const void *src,int srcc) {
  const uint8_t *SRC=src;
  for (;srcc-->0;SRC++) {
    uint8_t intake=*SRC;
    int i=8; for (;i-->0;intake<<=1) {
      int carry=crc&0x8000;
      crc<<=1;
      crc|=intake>>7;
      if (carry) crc^=0x1021;
    }
  }
  return crc;
}

int binhex_crc(const void *src,int srcc) {
  uint16_t crc=binhex_crc_inner(0,src,srcc);
  return binhex_crc_inner(crc,"\0\0",2); // Don't ask me, I just work here.
}

/* Decode from portable text to binary, the base64-like conversion.
 * RLE is not resolved in this pass.
 */
 
int binhex_decode_base64ish(struct sr_encoder *dst,const void *src,int srcc,const char *refname) {
  uint8_t intake[4]; // Resolved values ie 0..63
  int intakec=0;
  int srcp=0,lineno=1,started=0;
  for (;srcp<srcc;lineno++) {
    const char *line=(char*)src+srcp;
    int linec=0;
    while (srcp<srcc) {
      srcp++;
      if ((line[linec]==0x0d)||(line[linec]==0x0a)) break; // They'll be CR in real life, but permit LF too.
      linec++;
    }
    while (linec&&((unsigned char)line[linec-1]<=0x20)) linec--;
    while (linec&&((unsigned char)line[0]<=0x20)) { linec--; line++; }
    if (!linec) continue;
    // A line beginning with colon is required, to start things off.
    if (!started) {
      if (line[0]!=':') continue;
      started=1;
      line++;
      linec--;
      if (!linec) continue;
    }
    // If the line ends with colon, strip it and we'll stop after this line.
    int term=0;
    if (line[linec-1]==':') {
      term=1;
      linec--;
      if (!linec) break;
    }
    // Process the line.
    for (;linec-->0;line++) {
      int v=binhex_digit_eval(*line);
      if (v<0) {
        if (!refname) return -1;
        fprintf(stderr,"%s:%d: Unexpected character 0x%02x (%c)\n",refname,lineno,(unsigned char)*line,((*line>=0x20)&&(*line<0x7f))?*line:'?');
        return -2;
      }
      intake[intakec++]=v;
      if (intakec>=4) {
        uint8_t bin[3]={
          (intake[0]<<2)|(intake[1]>>4),
          (intake[1]<<4)|(intake[2]>>2),
          (intake[2]<<6)|intake[3],
        };
        if (sr_encode_raw(dst,bin,3)<0) return -1;
        intakec=0;
      }
    }
    if (term) break;
  }
  // Emit any trailing partial. It's fine to add spurious zeroes at the end.
  if (intakec>0) {
    intake[3]=0;
    if (intakec<3) intake[2]=0;
    if (intakec<2) intake[1]=0;
    uint8_t bin[3]={
      (intake[0]<<2)|(intake[1]>>4),
      (intake[1]<<4)|(intake[2]>>2),
      (intake[2]<<6)|intake[3],
    };
    if (sr_encode_raw(dst,bin,3)<0) return -1;
  }
  return 0;
}

/* Decode RLE.
 * Give us the output of binhex_decode_base64ish.
 */
 
int binhex_decode_rle(struct sr_encoder *dst,const void *src,int srcc,const char *refname) {
  const uint8_t *SRC=src;
  uint8_t subject=0x00;
  int srcp=0;
  while (srcp<srcc) {
    const uint8_t *sub=SRC+srcp;
    int cpc=0;
    while ((srcp<srcc)&&(SRC[srcp]!=0x90)) { cpc++; srcp++; }
    if (cpc) {
      if (sr_encode_raw(dst,sub,cpc)<0) return -1;
      if (srcp>=srcc) break;
      subject=sub[cpc-1];
    }
    if (SRC[srcp++]!=0x90) return -1; // oops
    if (srcp>=srcc) {
      if (!refname) return -1;
      fprintf(stderr,"%s: Illegal trailing 0x90 byte.\n",refname);
      return -2;
    }
    uint8_t repc=SRC[srcp++];
    if (repc) {
      int i=repc-1; while (i-->0) {
        if (sr_encode_u8(dst,subject)<0) return -1;
      }
    } else { // Zero length means a literal 0x90, which also becomes the new subject.
      if (sr_encode_u8(dst,0x90)<0) return -1;
      subject=0x90;
    }
  }
  return 0;
}

/* Split the serial data into its three parts.
 */
 
int binhex_split_parts(
  struct sr_encoder *data,
  struct sr_encoder *res,
  struct binhex_finfo *finfo,
  const void *src,int srcc,
  const char *refname
) {
  const uint8_t *SRC=src;
  int srcp=0;
  #define REQUIRE(addc) if (srcp>srcc-(addc)) { \
    if (!refname) return -1; \
    fprintf(stderr,"%s: Unexpected end of file decoding BinHex.\n",refname); \
    return -2; \
  }
  #define FAIL(fmt,...) { \
    if (!refname) return -1; \
    fprintf(stderr,"%s: "fmt"\n",refname,##__VA_ARGS__); \
    return -2; \
  }
  
  // Name, followed by a mysterious terminator.
  REQUIRE(1)
  int namec=SRC[srcp++];
  REQUIRE(namec)
  if (finfo) {
    memcpy(finfo->name,SRC+srcp,namec);
    finfo->namec=namec;
    if (namec<BINHEX_NAME_LIMIT) finfo->name[namec]=0;
  }
  srcp+=namec;
  REQUIRE(1)
  if (SRC[srcp++]) FAIL("Expected name terminator.")
  
  // Type, creator, flags, chunk lengths, header CRC.
  REQUIRE(20)
  if (finfo) memcpy(finfo->type,SRC+srcp,4); srcp+=4;
  if (finfo) memcpy(finfo->creator,SRC+srcp,4); srcp+=4;
  if (finfo) finfo->flags=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  int datac=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  int resc=(SRC[srcp]<<24)|(SRC[srcp+1]<<16)|(SRC[srcp+2]<<8)|SRC[srcp+3]; srcp+=4;
  if (finfo) finfo->datac=datac;
  if (finfo) finfo->resc=resc;
  uint16_t hcrc=(SRC[srcp]<<8)|SRC[srcp+1]; srcp+=2;
  if ((datac<0)||(resc<0)) FAIL("Impossible fork lengths %d,%d",datac,resc)
  REQUIRE(datac+2+resc+2)
  if (refname) {
    uint16_t hcrc_real=binhex_crc(src,srcp-2);
    if (hcrc_real!=hcrc) {
      fprintf(stderr,"%s:WARNING: Header CRC mismatch. Expected=0x%04x, computed=0x%04x. Proceeding anyway.\n",refname,hcrc,hcrc_real);
    }
  }
  
  // Get the forks, and validate CRCs if we have a log tag. Don't fail on CRCs.
  const uint8_t *datasrc=SRC+srcp;
  srcp+=datac;
  uint16_t dcrc=(SRC[srcp]<<8)|SRC[srcp+1];
  srcp+=2;
  const uint8_t *ressrc=SRC+srcp;
  srcp+=resc;
  uint16_t rcrc=(SRC[srcp]<<8)|SRC[srcp+1];
  srcp+=2;
  if (refname) {
    uint16_t dcrc_real=binhex_crc(datasrc,datac);
    uint16_t rcrc_real=binhex_crc(ressrc,resc);
    if ((dcrc!=dcrc_real)||(rcrc!=rcrc_real)) {
      fprintf(stderr,"%s:WARNING: CRC mismatch. Expected=(0x%04x,0x%04x), computed=(0x%04x,0x%04x). Proceeding anyway.\n",refname,dcrc,rcrc,dcrc_real,rcrc_real);
    }
  }
  
  // If we're within 4 bytes of the end, that's fine. Any further, issue a warning.
  if (refname&&(srcp<=srcc-4)) {
    fprintf(stderr,"%s:WARNING: Ignoring %d bytes trailer.\n",refname,srcc-srcp);
  }
  
  // Copy data and resource forks if an output vector is provided.
  if (data) {
    if (sr_encode_raw(data,datasrc,datac)<0) return -1;
  }
  if (res) {
    if (sr_encode_raw(res,ressrc,resc)<0) return -1;
  }
  
  #undef REQUIRE
  #undef FAIL
  return 0;
}

/* Decode, main entry point.
 */
 
int binhex_decode(
  struct sr_encoder *data,
  struct sr_encoder *res,
  struct binhex_finfo *finfo,
  const void *src,int srcc,
  const char *refname
) {
  struct sr_encoder tmpa={0},tmpb={0};
  int err=0;
  if ((err=binhex_decode_base64ish(&tmpa,src,srcc,refname))<0) goto _done_;
  if ((err=binhex_decode_rle(&tmpb,tmpa.v,tmpa.c,refname))<0) goto _done_;
  err=binhex_split_parts(data,res,finfo,tmpb.v,tmpb.c,refname);
 _done_:;
  sr_encoder_cleanup(&tmpa);
  sr_encoder_cleanup(&tmpb);
  return err;
}

/* Encode.
 */

int binhex_encode(
  struct sr_encoder *dst,
  const void *data,int datac,
  const void *res,int resc,
  const struct binhex_finfo *finfo
) {
  fprintf(stderr,"%s TODO. Input=%d,%d\n",__func__,datac,resc);
  return -2;
}
