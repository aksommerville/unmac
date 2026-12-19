/* pict.h
 * Decoder for a narrow but hopefully common subset of PICT files.
 * (NB: PICT resources are also PICT files).
 * We only decode images with exactly one CopyBits command.
 * All other commands, and the file's header, are basically ignored.
 */
 
#ifndef PICT_H
#define PICT_H

#include <stdint.h>

struct pict_pixmap {
  void *v; // Safe to yoink before deletion, but don't do anything else with the pixmap after yoinking.
  int w,h,stride;
  int pixelsize;
  uint8_t *ctab;
  int ctabc; // In colors. Size in bytes is (ctabc*3). Rounds up to suit (pixelsize), but may always be zero.
};

void pict_pixmap_del(struct pict_pixmap *pixmap);

/* Decode PICT file or resource into a new pixmap.
 * If (refname), we promise to log failures to stderr.
 * Input must contain exactly one CopyBits command (0x90,0x91,0x98,0x99,0x9a,0x9b); we'll fail if not.
 */
struct pict_pixmap *pict_decode(const void *src,int srcc,const char *refname);

/* cicn and PICT are not the same thing, but cicn is identical to the interesting part of PICT.
 * We can handle both.
 */
struct pict_pixmap *cicn_decode(const void *src,int srcc,const char *refname);

/* Pixels are initially zero, stride is the minimum, and (ctab) unset.
 * We permit odd strides; QuickDraw did not.
 * (pixelsize) must be 1, 4, 8, 16, or 32. There were no 2 or 24 bit pixmaps in QuickDraw.
 */
struct pict_pixmap *pict_pixmap_new(int w,int h,int pixelsize);

/* Allocates an all-zeroes (ctab) if necessary, appropriate to (pixelsize).
 * If we already have one, we leave it untouched.
 */
int pict_pixmap_require_ctab(struct pict_pixmap *pixmap);

/* Opcodes.
 ***********************************************************************/

#define PICT_NOP                   0x0000 /* 0 */
#define PICT_Clip                  0x0001 /* ...:region */
#define PICT_BkPat                 0x0002 /* 8:pattern */
#define PICT_TxFont                0x0003 /* 2:fontid */
#define PICT_TxFace                0x0004 /* 1:style */
#define PICT_TxMode                0x0005 /* 2:mode */
#define PICT_SpExtra               0x0006 /* 4:fixed */
#define PICT_PnSize                0x0007 /* 2:w,2:h */
#define PICT_PnMode                0x0008 /* 2:mode */
#define PICT_PnPat                 0x0009 /* 8:pattern */
#define PICT_FillPat               0x000a /* 8:pattern */
#define PICT_OvSize                0x000b /* 2:w,2:h */
#define PICT_Origin                0x000c /* 2:x,2:y */
#define PICT_TxSize                0x000d /* 2 */
#define PICT_FgColor               0x000e /* 4 */
#define PICT_BkColor               0x000f /* 4 */
#define PICT_TxRatio               0x0010 /* 8 */
#define PICT_VersionOp             0x0011 /* 1: 1 or 2 */
#define PICT_BkPixPat              0x0012 /* ...:pixpat */
#define PICT_PnPixPat              0x0013 /* ...:pixpat */
#define PICT_FillPixPat            0x0014 /* ...:pixpat */
#define PICT_PnLocHFrac            0x0015 /* 2 */
#define PICT_ChExtra               0x0016 /* 2 */
#define PICT_RGBFgCol              0x001a /* 2:r,2:g,2:b */
#define PICT_RGBBkCol              0x001b /* 2:r,2:g,2:b */
#define PICT_HiliteMode            0x001c /* 0 */
#define PICT_HiliteColor           0x001d /* 2:r,2:g,2:b */
#define PICT_DefHilite             0x001e /* 0 */
#define PICT_OpColor               0x001f /* 2:r,2:g,2:b */
#define PICT_Line                  0x0020 /* 2:ax,2:ay,2:bx,2:by */
#define PICT_LineFrom              0x0021 /* 2:bx,2:by */
#define PICT_ShortLine             0x0022 /* 2:ax,2:ay,1:dx,1:dy */
#define PICT_ShortLineFrom         0x0023 /* 1:dx,1:dy */
#define PICT_LongText              0x0028 /* 2:x,2:y,1:len,...:text */
#define PICT_DHText                0x0029 /* 1:dx,1:len,...:text */
#define PICT_DVText                0x002a /* 1:dy,1:len,...:text */
#define PICT_DHDVText              0x002b /* 1:dx,1:dy,1:len,...:text */
#define PICT_fontName              0x002c /* 2:unknown,2:fontid,1:len,...:text */
#define PICT_lineJustify           0x002d /* 10 */
#define PICT_glyphState            0x002e /* 8 */
#define PICT_frameRect             0x0030 /* 2:left,2:top,2:right,2:bottom ; TODO confirm it's not (w,h) */
#define PICT_paintRect             0x0031
#define PICT_eraseRect             0x0032
#define PICT_invertRect            0x0033
#define PICT_fillRect              0x0034
#define PICT_frameSameRect         0x0038 /* 0 */
#define PICT_paintSameRect         0x0039 /* 0 */
#define PICT_eraseSameRect         0x003a /* 0 */
#define PICT_invertSameRect        0x003b /* 0 */
#define PICT_fillSameRect          0x003c /* 0 */
#define PICT_frameRRect            0x0040 /* 2:left,2:top,2:right,2:bottom ; TODO confirm it's not (w,h) */
#define PICT_paintRRect            0x0041
#define PICT_eraseRRect            0x0042
#define PICT_invertRRect           0x0043
#define PICT_fillRRect             0x0044
#define PICT_frameSameRRect        0x0048 /* 0 */
#define PICT_paintSameRRect        0x0049 /* 0 */
#define PICT_eraseSameRRect        0x004a /* 0 */
#define PICT_invertSameRRect       0x004b /* 0 */
#define PICT_fillSameRRect         0x004c /* 0 */
#define PICT_frameOval             0x0050 /* 2:left,2:top,2:right,2:bottom ; TODO confirm it's not (w,h) */
#define PICT_paintOval             0x0051
#define PICT_eraseOval             0x0052
#define PICT_invertOval            0x0053
#define PICT_fillOval              0x0054
#define PICT_frameSameOval         0x0058 /* 0 */
#define PICT_paintSameOval         0x0059 /* 0 */
#define PICT_eraseSameOval         0x005a /* 0 */
#define PICT_invertSameOval        0x005b /* 0 */
#define PICT_fillSameOval          0x005c /* 0 */
#define PICT_frameArc              0x0060 /* 2:left,2:top,2:right,2:bottom,2:angle,2:angle */
#define PICT_paintArc              0x0061
#define PICT_eraseArc              0x0062
#define PICT_invertArc             0x0063
#define PICT_fillArc               0x0064
#define PICT_frameSameArc          0x0068 /* 2:left,2:top,2:right,2:bottom */
#define PICT_paintSameArc          0x0069
#define PICT_eraseSameArc          0x006a
#define PICT_invertSameArc         0x006b
#define PICT_fillSameArc           0x006c
#define PICT_framePoly             0x0070 /* ... */
#define PICT_paintPoly             0x0071 /* ... */
#define PICT_erasePoly             0x0072 /* ... */
#define PICT_invertPoly            0x0073 /* ... */
#define PICT_fillPoly              0x0074 /* ... */
#define PICT_frameRgn              0x0080 /* ... */
#define PICT_paintRgn              0x0081 /* ... */
#define PICT_eraseRgn              0x0082 /* ... */
#define PICT_invertRgn             0x0083 /* ... */
#define PICT_fillRgn               0x0084 /* ... */
#define PICT_BitsRect              0x0090 /* pixmap,colortable,srcRect,dstRect,2:mode,pixdata */
#define PICT_BitsRgn               0x0091 /* pixmap,colortable,srcRect,dstRect,2:mode,maskRgn,pixdata */
#define PICT_PackBitsRect          0x0098 /* pixmap,colortable,srcRect,dstRect,2:mode,pixdata */
#define PICT_PackBitsRgn           0x0099 /* pixmap,colortable,srcRect,dstRect,2:mode,maskRgn,pixdata */
#define PICT_DirectBitsRect        0x009a /* pixmap,srcRect,dstRect,2:mode,pixdata */
#define PICT_DirectBitsRgn         0x009b /* pixmap,srcRect,dstRect,2:mode,maskRgn,pixdata */
#define PICT_ShortComment          0x00a0
#define PICT_LongComment           0x00a1
#define PICT_OpEndPic              0x00ff
#define PICT_Version               0x02ff
#define PICT_HeaderOp              0x0c00
#define PICT_CompressedQuickTime   0x8200
#define PICT_UncompressedQuickTime 0x8201

#endif

/*XXX First attempt, trying to decode PICT in the universal way.
 * This is just never going to work.
 * We would need to implement QuickDraw, and supply the standard fonts.
 * And it's all just a bloody mess.
 */
#if 0 

/* pict.h
 * Helpers for decoding PICT resource or file.
 */
 
#ifndef PICT_H
#define PICT_H

#include <stdint.h>

struct pict_decoder {
  const uint8_t *src;
  int srcc;
  int srcp;
  int version;
  int framex,framey,framew,frameh;
  //TODO
};

struct pict_command {
  int cmd;
  const uint8_t *argv;
  int argc;
};

/* Succeeds if it looks like we can start decoding.
 * (framex,y,w,h) will be set. (version) will not.
 */
int pict_decoder_init(struct pict_decoder *decoder,const void *src,int srcc);

/* Returns <0 if malformed, 0 at EOF, or >0 if (cmd) was populated.
 */
int pict_decode_next(struct pict_command *cmd,struct pict_decoder *decoder);

/* Returns encoded length of the arguments beginning at (src) for one of the several CopyBits-related commands.
 * (colortable,region,packed) are boolean, are those features present.
 * Applicable to: BitsRect,BitsRgn,PackBitsRect,PackBitsRgn,DirectBitsRect,DirectBitsRgn.
 */
int pict_measure_copybits_cmd(const void *src,int srcc,int colortable,int region,int packed);

#endif
#endif
