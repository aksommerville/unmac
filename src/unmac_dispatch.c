#include "unmac.h"

/* Normalize suffix.
 */
 
int unmac_normalize_suffix(char *dst,int dsta,const char *path,int pathc) {
  if (!dst||(dsta<0)) dsta=0;
  if (!path) pathc=0; else if (pathc<0) { pathc=0; while (path[pathc]) pathc++; }
  const char *src=path+pathc;
  int srcc=0;
  for (;;) {
    src--;
    srcc++;
    if (srcc>pathc) return 0; // No dot in the path.
    if (src[0]=='/') return 0; // No dot in the basename.
    if (src[0]=='.') break; // Got it!
  }
  if (srcc>dsta) return srcc;
  int i=srcc;
  while (i-->0) {
    if ((src[i]>='A')&&(src[i]<='Z')) dst[i]=src[i]+0x20;
    else if ((src[i]<0x20)||(src[i]>=0x7f)) dst[i]='?';
    else dst[i]=src[i];
  }
  if (srcc<dsta) dst[srcc]=0;
  return srcc;
}

/* Guess format of file object.
 */
 
int unmac_guess_format(const char *path,const void *src,int srcc,const char *hint) {

  /* First, if there's a hint and we recognize it, that's the answer.
   * So users can always override our selection.
   */
  if (hint&&hint[0]) {
    int fmt=unmac_format_from_hint(hint);
    if (fmt!=FORMAT_EMPTY) return fmt;
  }
  
  /* Trust suffixes before examining content.
   */
  if (path&&path[0]) {
    int fmt=unmac_format_from_path(path,-1);
    if (fmt!=FORMAT_EMPTY) return fmt;
  }
  
  /* Finally, look for signatures.
   */
  return unmac_format_from_content(src,srcc);
}

/* Format for known Mac file types.
 */
 
int unmac_format_from_ostype(const char *ostype) {
  if (!memcmp(ostype,"rsrc",4)) return FORMAT_RESOURCES;
  if (!memcmp(ostype,"TEXT",4)) return FORMAT_TEXT;
  // "APPL" could arguably be called RESOURCES; that's true for 68k apps. PPC apps put code in the data fork and not sure if the type changed.
  //TODO MacBinary, BinHex, StuffIt, and CompactPro probably have distinct ostypes?
  return FORMAT_EMPTY;
}

/* Format for unmac's hints.
 */
 
int unmac_format_from_hint(const char *hint) {
  if (!hint||!hint[0]) return FORMAT_EMPTY;
  char norm[16];
  int c=0;
  while (hint[c]) c++;
  if (c>sizeof(norm)) return FORMAT_EMPTY;
  int i=c;
  while (i-->0) {
    if ((hint[i]>='A')&&(hint[i]<='Z')) norm[i]=hint[i]+0x20;
    else norm[i]=hint[i];
  }
  switch (c) {
    case 9: {
        if (!memcmp(norm,"macbinary",9)) return FORMAT_MACBINARY;
        if (!memcmp(norm,"resources",9)) return FORMAT_RESOURCES;
        if (!memcmp(norm,"directory",9)) return FORMAT_DIRECTORY;
      } break;
    case 6: {
        if (!memcmp(norm,"binhex",6)) return FORMAT_BINHEX;
        if (!memcmp(norm,"modern",6)) return FORMAT_MODERN;
      } break;
    case 5: {
        if (!memcmp(norm,"finfo",5)) return FORMAT_FINFO;
      } break;
    case 4: {
        if (!memcmp(norm,"rsrc",4)) return FORMAT_RESOURCES;
        if (!memcmp(norm,"data",4)) return FORMAT_DATAFORK;
      } break;
    case 3: {
        if (!memcmp(norm,"bin",3)) return FORMAT_MACBINARY;
        if (!memcmp(norm,"res",3)) return FORMAT_RESOURCES;
        if (!memcmp(norm,"dir",3)) return FORMAT_DIRECTORY;
        if (!memcmp(norm,"hqx",3)) return FORMAT_BINHEX;
      } break;
    case 1: switch (norm[0]) {
        case 'd': return FORMAT_DIRECTORY;
      } break;
  }
  return FORMAT_EMPTY;
}

/* Format for known path suffixes.
 */

int unmac_format_from_path(const char *path,int pathc) {
  if (!path) return FORMAT_EMPTY;
  if (pathc<0) { pathc=0; while (path[pathc]) pathc++; }
  
  /* Find and normalize the suffix.
   * Also split out basename and parent dir.
   */
  const char *presfx=0,*dir=0,*base=path;
  int sfxc=0,pathp=0,dirc=0,basec=0;
  for (;pathp<pathc;pathp++) {
    if (path[pathp]=='/') {
      presfx=0;
      sfxc=0;
      dir=base;
      dirc=basec;
      base=path+pathp+1;
      basec=0;
    } else if (path[pathp]=='.') {
      presfx=path+pathp+1;
      sfxc=0;
      basec++;
    } else if (presfx) {
      sfxc++;
      basec++;
    } else {
      basec++;
    }
  }
  
  /* If the basename starts with a digit, we might be looking at resources in an extracted directory.
   * Consider the immediate parent's basename, against known resource types.
   */
  if (dirc&&basec&&(base[0]>='0')&&(base[0]<='9')) {
    #define _(str,tag) if ((dirc==sizeof(str)-1)&&!memcmp(dir,str,dirc)) return FORMAT_##tag;
    _("PICT",PICT)
    _("ICON",ICON)
    _("cicn",cicn)
    _("ics4",ics4)
    _("ics8",ics8)
    _("icl4",icl4)
    _("icl8",icl8)
    _("ICN%23",ICN) _("ICN#",ICN) _("ICN_",ICN)
    _("ics%23",ics) _("ics#",ics) _("ics_",ics)
    _("icns",icns)
    _("CURS",CURS)
    _("PAT%20",PAT) _("PAT ",PAT) _("PAT",PAT) _("PAT_",PAT)
    _("PAT%23",PAT_) _("PAT#",PAT_)
    _("POST",POST)
    _("SICN",SICN)
    _("crsr",crsr)
    _("ppat",ppat)
    _("snd%20",snd) _("snd ",snd) _("snd",snd) _("snd_",snd)
    _("FOND",FOND)
    _("FONT",FONT)
    _("NFNT",NFNT)
    _("clut",clut)
    _("pltt",pltt)
    _("movv",movv)
    _("sfnt",sfnt)
    _("TMPL",TMPL)
    _("STR%20",STR) _("STR ",STR) _("STR",STR) _("STR_",STR)
    _("STR%23",STR_) _("STR#",STR_)
    _("styl",styl)
    _("wstr",wstr)
    #undef _
  }
  
  /* If we have a suffix, normalize it and check against known ones.
   */
  char sfx[16];
  if ((sfxc>0)&&(sfxc<=sizeof(sfx))) {
    int i=sfxc;
    while (i-->0) {
      if ((presfx[i]>='A')&&(presfx[i]<='Z')) sfx[i]=presfx[i]+0x20;
      else sfx[i]=presfx[i];
    }
    switch (sfxc) {
      case 1: switch (sfx[0]) {
        } break;
      case 2: {
        } break;
      case 3: {
          if (!memcmp(sfx,"bin",3)) return FORMAT_MACBINARY;
          if (!memcmp(sfx,"hqx",3)) return FORMAT_BINHEX;
          if (!memcmp(sfx,"sit",3)) return FORMAT_STUFFIT;
          if (!memcmp(sfx,"cpt",3)) return FORMAT_COMPACTPRO;
          if (!memcmp(sfx,"res",3)) return FORMAT_RESOURCES;
          if (!memcmp(sfx,"txt",3)) return FORMAT_TEXT;
        } break;
      case 4: {
          if (!memcmp(sfx,"rsrc",4)) return FORMAT_RESOURCES;
        } break;
    }
  }
  
  return FORMAT_EMPTY;
}

/* Format from content.
 */
 
int unmac_format_from_content(const void *src,int srcc) {
  if (!src) return FORMAT_EMPTY;
  if (srcc<1) return FORMAT_EMPTY;
  const uint8_t *SRC=src;
  
  /* Start by checking unambiguous signatures.
   */
  if ((srcc>=0x6a)&&!memcmp(SRC+0x66,"mBIN",4)) return FORMAT_MACBINARY;
  
  /* CompactPro always starts with 0x01, but that's not enough of a signature for my taste.
   */
  //TODO StuffIt and HFS. And other things?
  
  /* BinHex 4 has not so much a signature as a goofy convention for the first line.
   * I'm told this is pretty safe to assume.
   */
  if ((srcc>=45)&&!memcmp(src,"(This file must be converted with BinHex 4.0)",45)) return FORMAT_BINHEX;
  
  /* Fuzzy test for MacBinary 1 and 2, which lack a clear signature.
   * First byte ("version") must be zero, second byte is name length, and confirm zero/nonzero for all 63 name bytes.
   * MacBinary doesn't explicitly require the extra name bytes to be zero, but I think that's a safe assumption.
   */
  if ((srcc>=65)&&!SRC[0]) {
    int namelen=SRC[1];
    if ((namelen>0)&&(namelen<=31)) { // MacOS file names are limited to 31 bytes, despite there being 63 bytes available here.
      const uint8_t *name=SRC+2;
      int i=namelen,ok=1;
      for (;i-->0;name++) if (!*name) { ok=0; break; }
      if (ok) {
        for (i=63-namelen;i-->0;name++) if (*name) { ok=0; break; }
        if (ok) return FORMAT_MACBINARY;
      }
    }
  }
  
  /* Check up to 256 bytes.
   * Any low bytes except HT,LF,CR, call it BINARY.
   * Otherwise TEXT.
   */
  int ckc=256;
  if (ckc>srcc) ckc=srcc;
  for (;ckc-->0;SRC++) if (*SRC<0x20) {
    if ((*SRC==0x09)||(*SRC==0x0a)||(*SRC==0x0d)) continue;
    return FORMAT_BINARY;
  }
  return FORMAT_TEXT;
}
