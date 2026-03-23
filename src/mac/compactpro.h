/* compactpro.h
 */
 
#ifndef COMPACTPRO_H
#define COMPACTPRO_H

#include <stdint.h>

struct sr_encoder;

struct cpt_reader {
  int error;
  char msg[256]; // May be populated on errors.
  int msgc;
  int volume_number; // Second byte of file. Usually 1.
  int cross_volume_magic; // Third and fourth bytes of file. Usage unknown.
  int filec;
  const char *cmt; // Points directly into input; unvalidated.
  int cmtc;
  const uint8_t *v;
  int p,c;
};

struct cpt_file {
  const char *name;
  int namec;
  char ftype; // 'f' or 'd'
  int size; // Count of nested members for a directory.
  // Only meaningful for type 'f':
  uint8_t volume_number;
  int offset;
  char type[4];
  char creator[4];
  int ctime,mtime; // Seconds since 1904
  uint16_t flags;
  uint32_t crc;
  uint16_t cptflags;
  int rcu,dcu,rcc,dcc; // (u)ncompressed and (c)ompressed length of (r)esource and (d)ata fork
};

/* Init returns >=0 on success. If successful, it's ready to start delivering files.
 * Next returns >0 if it populates (file), 0 at EOF, or <0 if malformed.
 * You must hold (src) constant during iteration.
 * Errors are sticky. Once something fails, nothing else will work.
 *
 * You must watch the (size) of directory entries. Push the directory when it appears, and pop after its (size) expires.
 */
int cpt_reader_init(struct cpt_reader *reader,const void *src,int srcc);
int cpt_reader_next(struct cpt_file *file,struct cpt_reader *reader);

/* Decompress both forks of one file into two encoders.
 */
int cpt_unpack_file(struct sr_encoder *data,struct sr_encoder *res,struct cpt_reader *reader,struct cpt_file *file);

/* Generate a 128-byte MacBinary finfo block.
 */
int cpt_finfo_from_file(void *dst,int dsta,struct cpt_reader *reader,struct cpt_file *file);

/* (uncompressed_size) may be zero if you don't know. Otherwise we stop after producing that much.
 */
int cpt_decode_rle(struct sr_encoder *dst,const void *src,int srcc);
int cpt_decode_lzhrle(struct sr_encoder *dst,const void *src,int srcc,int uncompressed_size);

#endif
