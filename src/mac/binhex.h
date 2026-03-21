/* binhex.h
 * BinHex 4.0, ie "hqx".
 * It's basically Base64 but a different alphabet and some Maccy quirks.
 */
 
#ifndef BINHEX_H
#define BINHEX_H

struct sr_encoder;

struct binhex_finfo {
  const char *name; // On decode, points into the original serial.
  int namec;
  char type[4];
  char creator[4];
  uint16_t flags;
};

/* (finfo) comes straight off the header. We validate its shape but not content.
 * So you'll want to check that (name,type,creator) are ASCII before using.
 * Any of (data,res,finfo) may be null if you're not interested in that part.
 * CRCs are only checked if (refname) provided, and if they mismatch, we log it but still report success.
 */
int binhex_decode(
  struct sr_encoder *data,
  struct sr_encoder *res,
  struct binhex_finfo *finfo,
  const void *src,int srcc,
  const char *refname
);

int binhex_encode(
  struct sr_encoder *dst,
  const void *data,int datac,
  const void *res,int resc,
  const struct binhex_finfo *finfo /* OPTIONAL */
);

/* Piecemeal operations, probably only interesting internally.
 ***************************************************************************/
 
int binhex_crc(const void *src,int srcc); // => 0..0xffff

int binhex_decode_base64ish(struct sr_encoder *dst,const void *src,int srcc,const char *refname);
int binhex_decode_rle(struct sr_encoder *dst,const void *src,int srcc,const char *refname);
int binhex_split_parts(
  struct sr_encoder *data,
  struct sr_encoder *res,
  struct binhex_finfo *finfo,
  const void *src,int srcc,
  const char *refname
);

#endif
