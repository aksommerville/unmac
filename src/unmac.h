#ifndef UNMAC_H
#define UNMAC_H

#include "util/fs.h"
#include "util/serial.h"
//#include "util/file.h"
#include "mac/binhex.h"
#include "mac/macbinary.h"
#include "mac/res.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>

#define OPTV_LIMIT 16

extern struct unmac {

  // Command line.
  const char *exename;
  const char *command;
  const char *dstpath;
  const char *srcpath;
  const char *dstfmt;
  const char *srcfmt;
  struct option {
    const char *k,*v;
    int kc,vc;
  } optv[OPTV_LIMIT];
  int optc;
  
} g;

int unmac_main_describe();
int unmac_main_list();
int unmac_main_convert();
int unmac_main_applymasks();

/* Returns some suffix of (path), forced to lowercase, starting with a dot or empty.
 * Will not touch (path)'s dirname, nor will it ever be the entire basename.
 * Length of the returned suffix always matches the length of its source in (path).
 */
int unmac_normalize_suffix(char *dst,int dsta,const char *path,int pathc);

/* Use all available clues to guess what kind of thing this file is.
 * (hint) is taken literally if known.
 * Then a suffix from (path), then if (path) looks like an extracted resource fork, use that.
 * Content is examined only as the last resort.
 */
int unmac_guess_format(const char *path,const void *src,int srcc,const char *hint);
#define FORMAT_EMPTY        0 /* Regular or Mac file, no data. And type not otherwise determinable. */
#define FORMAT_DIRECTORY    1 /* Directory. */
#define FORMAT_BINARY       2 /* Data fork only, format unknown and doesn't look like text. */
#define FORMAT_TEXT         3 /* Data fork only, text. */
#define FORMAT_RESOURCES    4 /* Non-empty resource fork. */
#define FORMAT_BINHEX       5
#define FORMAT_MACBINARY    6
#define FORMAT_COMPACTPRO   7
#define FORMAT_STUFFIT      8
#define FORMAT_HFS          9
#define FORMAT_DATAFORK    10
#define FORMAT_FINFO       11
#define FORMAT_MODERN      12 /* Hint as an output format, that we want opinionated conversion to modern formats. */
// Graphics resources:
#define FORMAT_PICT        20
#define FORMAT_ICON        21 /* 32x32 no mask */
#define FORMAT_cicn        22
#define FORMAT_ics4        23 /* 16x16, 4 bit */
#define FORMAT_ics8        24 /* 16x16, 8 bit */
#define FORMAT_icl4        25 /* 32x32, 4 bit */
#define FORMAT_icl8        26 /* 32x32, 8 bit */
#define FORMAT_ICN         27 /* 32x32 with mask */
#define FORMAT_ics         28 /* 16x16 with mask */
#define FORMAT_icns        29
#define FORMAT_CURS        30
#define FORMAT_PAT         31
#define FORMAT_PAT_        32
#define FORMAT_POST        33 /* PostScript */
#define FORMAT_SICN        34 /* 16x16 optional mask */
#define FORMAT_crsr        35 /* Color cursor */
#define FORMAT_ppat        36
// Exotic standard resources:
#define FORMAT_snd         40
#define FORMAT_FOND        41
#define FORMAT_FONT        42
#define FORMAT_NFNT        43
#define FORMAT_clut        44 /* Color table */
#define FORMAT_pltt        45 /* Color palette ("palette" vs "table"?) */
#define FORMAT_movv        46 /* QuickTime */
#define FORMAT_sfnt        47 /* "Outline font". TrueType? */
#define FORMAT_TMPL        48 /* ResEdit template. */
// Standard text resources:
#define FORMAT_STR         60
#define FORMAT_STR_        61
#define FORMAT_styl        62 /* Styled text */
#define FORMAT_wstr        63 /* String, 16-bit length */

/* 0 (FORMAT_EMPTY) for unknown ostype, hint, or path.
 * From content, we only call it EMPTY if it really is; BINARY is the usual fallback.
 */
int unmac_format_from_ostype(const char *ostype/*4*/);
int unmac_format_from_hint(const char *hint);
int unmac_format_from_path(const char *path,int pathc);
int unmac_format_from_content(const void *src,int srcc);

void unmac_dump_hex(const void *src,int srcc,const char *comment);

/* OSType aka ResType is four ASCII characters.
 * We tolerate four of anything.
 * When repr'd, we use URL escaping for any byte that isn't a letter, digit, or underscore.
 */
int unmac_repr_ostype(char *dst,int dsta,const void *src);
int unmac_eval_ostype(void *dst,const char *src,int srcc);

int unmac_sanitize_file_name(char *dst,int dsta,const char *src,int srcc);
int unmac_sanitize_string_in_place(char *v,int c,int limit); // => (c), unless the input was negative. We won't change length. (limit) as a safety convenience.

int unmac_png_from_pict(struct sr_encoder *dst,const void *src,int srcc,const char *refname);
int unmac_png_from_icon(struct sr_encoder *dst,const void *src,int srcc,const char *refname,int format);

/* Human-readable text from a ResEdit "TMPL" template.
 * We don't offer the reverse, but it wouldn't be hard.
 */
int unmac_decode_tmpl(struct sr_encoder *dst,const void *src,int srcc,const char *refname);

int unmac_wav_from_snd(struct sr_encoder *dst,const void *src,int srcc,const char *refname);

/* Modernize files.
 * For known data formats, convert to an equivalent modern format.
 * Mostly we're interested in graphics: PICT and icons convert to PNG.
 * I also plan to convert 'snd ' resources to WAV.
 * The in-memory version does not have a fallback; it fails if we don't have a conversion for (srcfmt).
 * It also optionally returns a new suffix in (*sfxpp), including the dot, to append to the output path.
 * unmac_modernize returns zero if noop, ie no known conversion, or >0 if converted.
 */
int unmac_modernize_dir(const char *dstpath,const char *srcpath);
int unmac_modernize_file(const char *dstpath,const char *srcpath);
int unmac_modernize(struct sr_encoder *dst,const void *src,int srcc,int srcfmt,const char *srcpath,void *sfxpp);

/* Unpack a resource fork into a big directory tree.
 * With (modernize), convert to modern formats where we can.
 */
int unmac_convert_directory_resources(const char *dstpath,const void *src,int srcc,const char *refname,int modernize);

/* Make a directory and the three unpacked children.
 */
int unmac_convert_directory_binhex(const char *dstpath,const void *src,int srcc,const char *refname);
int unmac_convert_directory_macbinary(const char *dstpath,const void *src,int srcc,const char *refname);

#endif
