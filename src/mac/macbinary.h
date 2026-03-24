/* macbinary.h
 * MacBinary v3.
 * This is a dead-simple format that just packs Finder Info, Data Fork, and Resource Fork together.
 * We produce version 3 and consume 1, 2, or 3. All are backward-compatible.
 * There's a partially-supported extension to store Finder comments as a fourth chunk.
 * We don't produce that, but safely ignore when decoding.
 *
 * unmac's "finfo" chunks are deliberately identical to a MacBinary 3 header.
 */
 
#ifndef MACBINARY_H
#define MACBINARY_H

#include <stdint.h>

struct sr_encoder;

// Flags. Don't ask me what they mean.
#define MAC_FLAG_isAlias              0x8000
#define MAC_FLAG_isInvisible          0x4000
#define MAC_FLAG_hasBundle            0x2000
#define MAC_FLAG_nameLocked           0x1000
#define MAC_FLAG_isStationery         0x0800
#define MAC_FLAG_hasCustomIcon        0x0400
#define MAC_FLAG_reserved             0x0200
#define MAC_FLAG_hasBeenInited        0x0100 /* sic "Inited" */
#define MAC_FLAG_hasNoInits           0x0080
#define MAC_FLAG_isShared             0x0040
#define MAC_FLAG_requiresSwitchLaunch 0x0020
#define MAC_FLAG_ColorReserved        0x0010 /* sic uppercase */
#define MAC_FLAG_color3               0x0008
#define MAC_FLAG_color2               0x0004
#define MAC_FLAG_color1               0x0002
#define MAC_FLAG_isOnDesk             0x0001

/* The MacBinary header, split out for easier consumption.
 */
struct macbinary_finfo {
  char name[64]; // Limit 63; always NUL-terminated. Spec says limit 31 but we allow 63.
  int namec; // 1..63
  char type[4];
  char creator[4];
  uint16_t flags;
  uint16_t vertpos;
  uint16_t horzpos;
  uint16_t folderid;
  uint8_t protect; // 0,1
  uint32_t datac;
  uint32_t resc;
  uint32_t ctime;
  uint32_t mtime;
  uint16_t commentc; // A fourth chunk that we don't support.
  char signature[4]; // "mBIN" or zeroes
  uint8_t name_script;
  uint8_t extended_flags;
  uint32_t unpacked_size; // Zero; never used.
  uint16_t extra_header; // Zero; never used.
  uint8_t version; // 129=v2, 130=v3
  uint8_t min_version; // 129=v2, 130=v3
  uint16_t crc;
};

/* Encoding computes the correct CRC for you, and otherwise copies what's in the struct verbatim.
 * Decoding, (dst->crc) is the declared CRC. Check against the first 124 bytes of (src) if you want to assert it.
 */
int macbinary_finfo_decode(struct macbinary_finfo *dst,const void *src,int srcc);
int macbinary_finfo_encode(void *dst,int dsta,const struct macbinary_finfo *src);

/* Any of (finfo,data,res) may be null.
 */
int macbinary_decode(
  struct sr_encoder *finfo,
  struct sr_encoder *data,
  struct sr_encoder *res,
  const void *src,int srcc
);

/* If you provide (finfo), it must be 128 bytes.
 * We will overwrite its (datac,resc,crc) and keep the rest verbatim, even if malformed.
 * If (finfo) is empty, we'll make up something reasonable.
 */
int macbinary_encode(
  struct sr_encoder *dst,
  const void *finfo,int finfoc,
  const void *data,int datac,
  const void *res,int resc
);

#endif
