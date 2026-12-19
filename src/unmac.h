#ifndef UNMAC_H
#define UNMAC_H

#include "util/fs.h"
#include "util/serial.h"
#include "util/file.h"
#include "mac/binhex.h"
#include "mac/macbinary.h"
#include "mac/stuffit.h"
#include "mac/compactpro.h"
#include "mac/hfs.h"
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
  struct option {
    const char *k,*v;
    int kc,vc;
  } optv[OPTV_LIMIT];
  int optc;
  int forks_data,forks_res,forks_finfo; // --forks
  
} g;

int unmac_main_describe();
int unmac_main_list();
int unmac_main_unpack();
int unmac_main_binhex();
int unmac_main_macbinary();
int unmac_main_compactpro();
int unmac_main_stuffit();
int unmac_main_hfs();
int unmac_main_convert();

/* Returns some suffix of (path), forced to lowercase, starting with a dot or empty.
 * Will not touch (path)'s dirname, nor will it ever be the entire basename.
 * Length of the returned suffix always matches the length of its source in (path).
 */
int unmac_normalize_suffix(char *dst,int dsta,const char *path,int pathc);

/* Use all available clues to guess what kind of thing this file is.
 * I don't think we need to get super involved in format detection, beyond the archives and such that we know how to process.
 */
int unmac_guess_format(struct file *file);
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

/* 0 (FORMAT_EMPTY) for unknown ostype or path.
 * From content, we only call it EMPTY if it really is; BINARY is the usual fallback.
 */
int unmac_format_from_ostype(const char *ostype/*4*/);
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

int unmac_png_from_pict(struct sr_encoder *dst,const void *src,int srcc,const char *refname);
int unmac_png_from_cicn(struct sr_encoder *dst,const void *src,int srcc,const char *refname);
int unmac_png_from_icon(struct sr_encoder *dst,const void *src,int srcc,int w,int pixelsize,int mask,const char *refname);

/* Human-readable text from a ResEdit "TMPL" template.
 * We don't offer the reverse, but it wouldn't be hard.
 */
int unmac_decode_tmpl(struct sr_encoder *dst,const void *src,int srcc,const char *refname);

#endif
