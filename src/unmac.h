#ifndef UNMAC_H
#define UNMAC_H

#include "util/fs.h"
#include "util/serial.h"
#include "util/file.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

extern const char *exename;

/* Returns some suffix of (path), forced to lowercase, starting with a dot or empty.
 * Will not touch (path)'s dirname, nor will it ever be the entire basename.
 * Length of the returned suffix always matches the length of its source in (path).
 */
int unmac_normalize_suffix(char *dst,int dsta,const char *path,int pathc);

/* Uniform conveniences for all conversions.
 * On success, these return >0 and produce a new file at (*dst).
 * In noop and error cases, these are allowed to leave a dummy object in (*dst), caller should delete it.
 */
int binhex_decode_file(struct file **dst,struct file *src);
int macbinary_decode_file(struct file **dst,struct file *src);
int compactpro_decode_file(struct file **dst,struct file *src);
int stuffit_decode_file(struct file **dst,struct file *src);
int diskimage_decode_file(struct file **dst,struct file *src);

int binhex_encode_file(struct file **dst,struct file *src);
int macbinary_encode_file(struct file **dst,struct file *src);
int compactpro_encode_file(struct file **dst,struct file *src);
int stuffit_encode_file(struct file **dst,struct file *src);
int diskimage_encode_file(struct file **dst,struct file *src);

#endif
