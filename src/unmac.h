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

#endif
