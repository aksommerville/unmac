#include "compactpro.h"
#include "crc.h"
#include "util/serial.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <limits.h>

/* Stash error message and return <0.
 */
 
static int cpt_reader_fail(struct cpt_reader *reader,const char *fmt,...) {
  if (reader->error<0) return reader->error;
  if (fmt&&fmt[0]) {
    va_list vargs;
    va_start(vargs,fmt);
    reader->msgc=vsnprintf(reader->msg,sizeof(reader->msg),fmt,vargs);
    if ((reader->msgc<0)||(reader->msgc>=sizeof(reader->msg))) reader->msgc=0;
    while (reader->msgc&&((unsigned char)reader->msg[reader->msgc-1]<=0x20)) reader->msgc--; // In case I accidentally include an LF.
  }
  return reader->error=-1;
}

/* Init.
 */
 
int cpt_reader_init(struct cpt_reader *reader,const void *src,int srcc) {
  if (!reader||!src) return -1;
  memset(reader,0,sizeof(struct cpt_reader));
  const uint8_t *SRC=src;
  
  // 8-byte initial header.
  if (srcc<8) return cpt_reader_fail(reader,"Unexpected EOF.");
  if (SRC[0]!=0x01) return cpt_reader_fail(reader,"Signature mismatch.");
  reader->volume_number=SRC[1];
  reader->cross_volume_magic=(SRC[2]<<8)|SRC[3];
  reader->p=(SRC[4]<<8)|(SRC[5]<<16)|(SRC[6]<<8)|SRC[7];
  if ((reader->p<0)||(reader->p>srcc-7)) return cpt_reader_fail(reader,"Invalid initial offset 0x%08x.",reader->p);
  reader->v=src;
  reader->c=srcc;
  
  // Secondary header of at least 7 bytes.
  uint32_t hcrc=(SRC[reader->p]<<24)|(SRC[reader->p+1]<<16)|(SRC[reader->p+2]<<8)|SRC[reader->p+3];
  reader->p+=4;
  //TODO validate crc?
  reader->filec=(SRC[reader->p]<<8)|SRC[reader->p+1];
  reader->p+=2;
  int cmtlen=SRC[reader->p++];
  if (reader->p>srcc-cmtlen) return cpt_reader_fail(reader,"Unexpected EOF.");
  reader->cmt=(char*)(SRC+reader->p);
  reader->cmtc=cmtlen;
  reader->p+=cmtlen;
  
  return 0;
}

/* Next.
 */
 
int cpt_reader_next(struct cpt_file *file,struct cpt_reader *reader) {
  if (reader->error<0) return reader->error;
  if (reader->p>=reader->c) return 0;
  int namelen=reader->v[reader->p++];
  #define RD32 ({ \
    int _v=(reader->v[reader->p]<<24)|(reader->v[reader->p+1]<<16)|(reader->v[reader->p+2]<<8)|reader->v[reader->p+3]; \
    reader->p+=4; \
    (_v); \
  })
  
  if (namelen&0x80) { // Directory.
    namelen&=0x7f;
    file->ftype='d';
    if (reader->p>reader->c-namelen) return cpt_reader_fail(reader,"Unexpected EOF.");
    file->name=(char*)(reader->v+reader->p);
    reader->p+=namelen;
    file->namec=namelen;
    if (reader->p>reader->c-2) return cpt_reader_fail(reader,"Unexpected EOF.");
    file->size=(reader->v[reader->p]<<8)|reader->v[reader->p+1];
    reader->p+=2;
    
  } else { // File.
    file->ftype='f';
    if (reader->p>reader->c-namelen) return cpt_reader_fail(reader,"Unexpected EOF.");
    file->name=(char*)(reader->v+reader->p);
    reader->p+=namelen;
    file->namec=namelen;
    if (reader->p>reader->c-45) return cpt_reader_fail(reader,"Unexpected EOF.");
    file->volume_number=reader->v[reader->p++];
    file->offset=RD32;
    memcpy(file->type,reader->v+reader->p,4); reader->p+=4;
    memcpy(file->creator,reader->v+reader->p,4); reader->p+=4;
    file->ctime=RD32;
    file->mtime=RD32;
    file->flags=(reader->v[reader->p]<<8)|reader->v[reader->p+1]; reader->p+=2;
    file->crc=RD32;
    file->cptflags=(reader->v[reader->p]<<8)|reader->v[reader->p+1]; reader->p+=2;
    file->rcu=RD32;
    file->dcu=RD32;
    file->rcc=RD32;
    file->dcc=RD32;
    
    if ((file->offset<0)||(file->offset>reader->c-file->rcc-file->dcc)) {
      return cpt_reader_fail(reader,
        "Invalid chunk position %d with lengths %d,%d in %d-byte file.\n",
        file->offset,file->rcc,file->dcc,reader->c
      );
    }
  }
  #undef RD32
  return 1;
}

/*
File header
| Offset | Size | Meaning | 
|:-----------|:---------|:------------| 
| 0 | 1 | Name length and type flag. The highest bit of this field is zero for a file entry. | 
| 1 | N | File name with the length indicated above | 
| N+1 | 1 | Volume number (meaning not entirely clear) | 
| N+2 | 4 | Offset to file data from beginning of file | 
| N+6 | 4 | Mac OS file type | 
| N+10 | 4 | Mac OS file creator | 
| N+14 | 4 | Creation date in classic Mac OS format (seconds since 1904) | 
| N+18 | 4 | Modification date in classic Mac OS format (seconds since 1904) | 
| N+22 | 2 | Mac OS Finder flags | 
| N+24 | 4 | Uncompressed file data CRC. This is calculated for the concaternation of the resource and data forks. | 
| N+28 | 2 | File flags (see below) | 
| N+30 | 4 | Resource fork uncompressed length | 
| N+34 | 4 | Data fork uncompressed length | 
| N+38 | 4 | Resource fork compressed length | 
| N+42 | 4 | Data fork compressed length |

The flags field contains at least the following bits:

| Bit | Meaning | 
|:--------|:------------| 
| 0 | File is encrypted (the algorithm for this is unknown) | 
| 1 | Resource fork uses LZH compression | 
| 2 | Data fork uses LZH compression |

Directory header
| Offset | Size | Meaning | 
|:-----------|:---------|:------------| 
| 0 | 1 | Name length and type flag. The highest bit of this field is one for a directory entry. | 
| 1 | N | Directory name with the length indicated above | 
| N+1 | 2 | Total number of files and directory in this directory, counting files in sub-directories |
*/

/* Unpack file.
 */
 
int cpt_unpack_file(struct sr_encoder *data,struct sr_encoder *res,struct cpt_reader *reader,struct cpt_file *file) {
  if (!reader||!file) return -1;
  if (file->ftype!='f') return -1;
  if (file->offset<8) return -1;
  if ((file->rcc<0)||(file->dcc<0)) return -1;
  int complen=file->rcc+file->dcc;
  if ((complen<0)||(file->offset>reader->c-complen)) return -1;
  
  //TODO We don't really need to abort the whole read in this case. Should we proceed anyway?
  if (file->cptflags&0x0001) return cpt_reader_fail(reader,"Archive contains an encrypted file. Encryption algorithm is unknown.");
  
  if (res&&file->rcc) {
    const void *rsrc=reader->v+file->offset;
    if (file->cptflags&0x0002) {
      if (cpt_decode_lzhrle(res,rsrc,file->rcc,file->rcu)<0) return -1;
    } else {
      if (cpt_decode_rle(res,rsrc,file->rcc)<0) return -1;
    }
  }
  
  if (data&&file->dcc) {
    const void *dsrc=reader->v+file->offset+file->rcc;
    if (file->cptflags&0x0004) {
      if (cpt_decode_lzhrle(data,dsrc,file->dcc,file->dcu)<0) return -1;
    } else {
      if (cpt_decode_rle(data,dsrc,file->dcc)<0) return -1;
    }
  }
  
  return 0;
}

/* Generate finfo.
 */
 
int cpt_finfo_from_file(void *dst,int dsta,struct cpt_reader *reader,struct cpt_file *file) {
  if (!dst||(dsta<128)) return 128;
  uint8_t *DST=dst;
  
  DST[0]=0; // Version, always zero.
  
  if (file->namec>=63) DST[1]=63;
  else DST[1]=file->namec;
  memcpy(DST+2,file->name,DST[1]);
  memset(DST+2+DST[1],0,63-DST[1]);
  
  memcpy(DST+65,file->type,4);
  memcpy(DST+69,file->creator,4);
  
  DST[73]=file->flags>>8; // LSB in [101].
  
  memset(DST+74,0,7); // Reserved, Vertical, Horizontal, Folder ID: All zero.
  DST[81]=0; // 0x01=protected
  DST[82]=0; // Reserved, zero.
  
  DST[83]=file->dcu>>24;
  DST[84]=file->dcu>>16;
  DST[85]=file->dcu>>8;
  DST[86]=file->dcu;
  DST[87]=file->rcu>>24;
  DST[88]=file->rcu>>16;
  DST[89]=file->rcu>>8;
  DST[90]=file->rcu;
  DST[91]=file->ctime>>24;
  DST[92]=file->ctime>>16;
  DST[93]=file->ctime>>8;
  DST[94]=file->ctime;
  DST[95]=file->mtime>>24;
  DST[96]=file->mtime>>16;
  DST[97]=file->mtime>>8;
  DST[98]=file->mtime;
  DST[99]=DST[100]=0; // Comment Length. We don't use it, so zero.
  DST[101]=file->flags; // MSB in [73].
  
  memcpy(DST+102,"mBIN",4); // Signature, but only pertinent to v3.
  DST[106]=0; // Script of file name.
  DST[107]=0; // Extended Finder flags.
  memset(DST+108,0,14); // Some extension things we don't use.
  DST[122]=130; // MacBinary version (130=v3)
  DST[123]=129; // Minimum version (129=v2). Since this field didn't exist in v1, v1 doesn't get named.
  
  int crc=crc_macb(dst,124,0);
  DST[124]=crc>>8;
  DST[125]=crc;
  DST[126]=DST[127]=0;

  return 128;
}

/* Decode plain RLE.
 * [0x81,0x82] marks a command.
 * If followed by 0x00, emit (0x81,0x82) literally.
 * Otherwise emit N-1 of the last byte emitted.
 */
 
int cpt_decode_rle(struct sr_encoder *dst,const void *src,int srcc) {
  uint8_t subject=0x00;
  const uint8_t *SRC=src;
  int srcp=0;
  while (srcp<srcc) {
    const uint8_t *verbatim=SRC+srcp;
    int verbatimc=0;
    while ((srcp<srcc)&&(SRC[srcp]!=0x81)) { srcp++; verbatimc++; }
    if (verbatimc) {
      if (sr_encode_raw(dst,verbatim,verbatimc)<0) return -1;
      if (srcp>=srcc) break;
      subject=verbatim[verbatimc-1];
    }
    srcp++; // Skip the 0x81.
    if ((srcp>srcc-2)||(SRC[srcp]!=0x82)) { // Not an introducer. Emit the 0x81 and carry on.
      if (sr_encode_u8(dst,0x81)<0) return -1;
      subject=0x81;
      continue;
    }
    srcp++; // Skip the 0x82.
    int repc=SRC[srcp++];
    if (!repc) { // Literal 0x81,0x82.
      if (sr_encode_u8(dst,0x81)<0) return -1;
      if (sr_encode_u8(dst,0x82)<0) return -1;
      subject=0x82;
      continue;
    }
    while (repc-->0) {
      if (sr_encode_u8(dst,subject)<0) return -1;
    }
  }
  return 0;
}

/* Decompressor context.
 */
 
struct node {
  int len; // bits
  int encoded;
  int decoded;
};
 
struct cpt_decoder {
  struct sr_encoder *dst;
  const uint8_t *src;
  int srcc;
  int srcp;
  uint8_t srcmask;
  
  struct node literalv[256];
  struct node lengthv[64];
  struct node offsetv[128];
  int literalc,lengthc,offsetc;
};

static void cpt_decoder_cleanup(struct cpt_decoder *decoder) {
}

/* Decode a lengths table.
 */
 
static int cpt_decode_table(struct node *dst,int dsta,struct cpt_decoder *decoder) {

  // First unpack from the source into a table of up to (dsta) lengths, no more than 256.
  if (decoder->srcp>=decoder->srcc) return -1;
  int len=decoder->src[decoder->srcp++];
  if (decoder->srcp>decoder->srcc-len) return -1;
  if (len<<1>dsta) return -1;
  int lengthv[256]={0};
  int lengthc=0;
  while (len-->0) {
    uint8_t v=decoder->src[decoder->srcp++];
    lengthv[lengthc++]=v>>4;
    lengthv[lengthc++]=v&15;
  }
  
  /* Then we'll turn these lengths into a searchable list, sorted by (len,encoded).
   */
  int dstc=0;
  uint32_t nextcode=0;
  int length=1;
  for (;length<16;length++) {
    int ch=0;
    for (;ch<lengthc;ch++) {
      if (lengthv[ch]!=length) continue;
      if (nextcode>=1<<length) return -1;
      struct node *node=dst+dstc++;
      node->len=length;
      node->encoded=nextcode;
      node->decoded=ch;
      nextcode++;
    }
    nextcode<<=1;
  }
  
  return dstc;
}

/* Read some big-endian bits off the source.
 */
 
static int cpt_decode_bits(struct cpt_decoder *decoder,int size) {
  if ((size<1)||(size>31)) return -1;
  int dst=0;
  while (size-->0) {
    if (decoder->srcp>=decoder->srcc) return -1;
    dst<<=1;
    if (decoder->src[decoder->srcp]&decoder->srcmask) dst|=1;
    if (decoder->srcmask>1) decoder->srcmask>>=1;
    else if (++(decoder->srcp)>=decoder->srcc) return -1;
    else decoder->srcmask=0x80;
  }
  return dst;
}

/* Read a variable-length word, resolving against the given table.
 */
 
static int cpt_decode_shannonfaro(struct cpt_decoder *decoder,const struct node *nodev,int nodec) {
  if (nodec<1) return -1;
  int len=nodev[0].len;
  int encoded=cpt_decode_bits(decoder,len);
  if (encoded<0) return -1;
  for (;;) {
    if (len>nodev[nodec-1].len) return -1; // Too long, stop looking.
    
    int lo=0,hi=nodec;
    while (lo<hi) {
      int ck=(lo+hi)>>1;
      const struct node *q=nodev+ck;
           if (len<q->len) hi=ck;
      else if (len>q->len) lo=ck+1;
      else if (encoded<q->encoded) hi=ck;
      else if (encoded>q->encoded) lo=ck+1;
      else {
        //fprintf(stderr,"matched code 0x%08x length %d = 0x%08x\n",q->encoded,q->len,q->decoded);
        return q->decoded;
      }
    }
    
    // No match. Take another bit.
    len++;
    encoded<<=1;
    if (decoder->src[decoder->srcp]&decoder->srcmask) encoded|=1;
    if (decoder->srcmask>1) decoder->srcmask>>=1;
    else if (++(decoder->srcp)>=decoder->srcc) return -1;
    else decoder->srcmask=0x80;
  }
}

/* Decode RLE wrapped in LZH. Main entry point for decompression.
 */
 
int cpt_decode_lzhrle(struct sr_encoder *dst,const void *src,int srcc,int uncompressed_size) {

  int stopp=INT_MAX;
  if (uncompressed_size>0) stopp=dst->c+uncompressed_size;
  struct cpt_decoder decoder={
    .dst=dst,
    .src=src,
    .srcc=srcc,
    .srcmask=0x80,
  };
  int err=0;
  uint8_t *buf=calloc(8,1024);
  if (!buf) return -1;
  int bufp=0;
  
  if ((decoder.literalc=cpt_decode_table(decoder.literalv,256,&decoder))<0) { err=decoder.literalc; goto _done_; }
  if ((decoder.lengthc=cpt_decode_table(decoder.lengthv,64,&decoder))<0) { err=decoder.lengthc; goto _done_; }
  if ((decoder.offsetc=cpt_decode_table(decoder.offsetv,128,&decoder))<0) { err=decoder.offsetc; goto _done_; }
  int blockstart=decoder.srcp;
  
  int tokenc=0;
  for (;;) {
    if (dst->c>=stopp) break;
    int isliteral=cpt_decode_bits(&decoder,1);
    if (isliteral<0) {
      if (decoder.srcp>=decoder.srcc) break;
      fprintf(stderr,"cpt failed to read flag bit %d:0x%02x/%d\n",decoder.srcp,decoder.srcmask,decoder.srcc);
      goto _done_;
    }
    
    if (isliteral) {
      int v=cpt_decode_shannonfaro(&decoder,decoder.literalv,decoder.literalc);
      if (v<0) {
        fprintf(stderr,"cpt failed to read literal around %d:0x%02x/%d\n",decoder.srcp,decoder.srcmask,decoder.srcc);
        err=v;
        goto _done_;
      }
      if ((err=sr_encode_u8(decoder.dst,v))<0) goto _done_;
      buf[bufp++]=v; if (bufp>=8192) bufp=0;
      tokenc+=2;
      
    } else {
      int length=cpt_decode_shannonfaro(&decoder,decoder.lengthv,decoder.lengthc);
      int offset=cpt_decode_shannonfaro(&decoder,decoder.offsetv,decoder.offsetc);
      if ((length<0)||(offset<0)) {
        if (decoder.srcp>=decoder.srcc) break; // EOF, it's fine, relax.
        fprintf(stderr,"cpt failed to read self-reference around %d:0x%02x/%d\n",decoder.srcp,decoder.srcmask,decoder.srcc);
        goto _done_;
      }
      offset<<=6;
      int v=cpt_decode_bits(&decoder,6);
      if (v<0) {
        if (decoder.srcp>=decoder.srcc) break; // EOF, it's fine, relax.
        fprintf(stderr,"cpt failed to read self-reference inline around %d:0x%02x/%d\n",decoder.srcp,decoder.srcmask,decoder.srcc);
        goto _done_;
      }
      offset|=v;
      int cpp=bufp-offset;
      int i=length; for (;i-->0;cpp++) {
        uint8_t n=buf[cpp&8191];
        if ((err=sr_encode_u8(dst,n))<0) goto _done_;
        buf[bufp++]=n; if (bufp>=8192) bufp=0;
      }
      tokenc+=3;
    }
    
    if (tokenc>=0x1fff0) {
      tokenc=0;
      if (decoder.srcmask!=0x80) {
        decoder.srcmask=0x80;
        decoder.srcp++;
      }
      if ((decoder.srcp-blockstart)&1) decoder.srcp+=3;
      else decoder.srcp+=2;
      if ((decoder.literalc=cpt_decode_table(decoder.literalv,256,&decoder))<0) { err=decoder.literalc; goto _done_; }
      if ((decoder.lengthc=cpt_decode_table(decoder.lengthv,64,&decoder))<0) { err=decoder.lengthc; goto _done_; }
      if ((decoder.offsetc=cpt_decode_table(decoder.offsetv,128,&decoder))<0) { err=decoder.offsetc; goto _done_; }
      blockstart=decoder.srcp;
    }
  }
  
 _done_:;
  free(buf);
  if (err<0) {
    fprintf(stderr,"cpt decode failed around %d:0x%02x/%d\n",decoder.srcp,decoder.srcmask,decoder.srcc);
  }
  cpt_decoder_cleanup(&decoder);
  if (err<0) return err;

  char *unrle=dst->v; // yoink
  int unrlec=dst->c;
  memset(dst,0,sizeof(struct sr_encoder));
  err=cpt_decode_rle(dst,unrle,unrlec);
  free(unrle);
  if (dst->c>stopp) dst->c=stopp;
  return err;
}
