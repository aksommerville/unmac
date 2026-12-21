/* pixmap.h
 * Live RGB images, decoded from PICT, cicn, or the like.
 * We expand to 32-bit RGBA during decode, and we do simple blitting.
 */
 
#ifndef PIXMAP_H
#define PIXMAP_H

#include <stdint.h>

/* My best guess at the standard system color tables.
 * Reduced to 24-bit RGB, same arrangement as a PNG PLTE.
 * Copied from https://lospec.com/palette-list/macintosh-8-bit-system-palette
 */
extern const uint8_t mac_ctab_4[16*3];
extern const uint8_t mac_ctab_8[256*3];

/* The live pixmap object.
 **********************************************************************/

struct pixmap {
  uint32_t *v; // Always ABGR, and stride is always the minimum ie (w).
  int w,h;
  int x0,y0; // Origin offset.
  
// In PICT, the fields are all mixed up. We have to scan thru the bounds and region to get to the pixels.
// We don't do anything with these fields except retain them for you.
  int dstx,dsty,dstw,dsth;
  int srcx,srcy,srcw,srch;
  int mode;
};

void pixmap_del(struct pixmap *pixmap);

/* Allocates and zeroes pixels.
 */
struct pixmap *pixmap_new(int w,int h);

/* Copy a portion of one pixmap onto another.
 * Results undefined if (dst) and (src) are the same pixmap.
 * No alpha blending but we do check zero/nonzero in the alpha channel.
 */
void pixmap_blit(
  struct pixmap *dst,
  const struct pixmap *src,
  int dstx,int dsty,
  int srcx,int srcy,
  int w,int h
);

/* Decoding.
 * We'll try to accept all the standard resource formats for graphics, except PICT.
 * PICT is its own thing, and it calls into here for individual commands.
 ********************************************************************/

// Unmac's format constants for the loose icon resources are aliased as serial formats:
#define PIXMAP_SFMT_ICON           0x15
#define PIXMAP_SFMT_cicn           0x16
#define PIXMAP_SFMT_ics4           0x17
#define PIXMAP_SFMT_ics8           0x18
#define PIXMAP_SFMT_icl4           0x19
#define PIXMAP_SFMT_icl8           0x1a
#define PIXMAP_SFMT_ICN            0x1b
#define PIXMAP_SFMT_ics            0x1c
#define PIXMAP_SFMT_icns           0x1d
#define PIXMAP_SFMT_CURS           0x1e
#define PIXMAP_SFMT_PAT            0x1f
#define PIXMAP_SFMT_PAT_           0x20
#define PIXMAP_SFMT_SICN           0x22
#define PIXMAP_SFMT_crsr           0x23
#define PIXMAP_SFMT_ppat           0x24
#define PIXMAP_SFMT_clut           0x2c
#define PIXMAP_SFMT_pltt           0x2d
// The 6 PICT commands that use pixmaps are aliased as serial formats:
#define PIXMAP_SFMT_BitsRect       0x90
#define PIXMAP_SFMT_BitsRgn        0x91
#define PIXMAP_SFMT_PackBitsRect   0x98
#define PIXMAP_SFMT_PackBitsRgn    0x99
#define PIXMAP_SFMT_DirectBitsRect 0x9a
#define PIXMAP_SFMT_DirectBitsRgn  0x9b

/* Decode a pixmap from serial data.
 * On success, we return the length of (src) consumed, and populate (*result) with a new pixmap.
 */
int pixmap_decode(
  struct pixmap **result,
  const void *src,int srcc,
  int sfmt,
  const char *refname
);

#endif
