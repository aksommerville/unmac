#include "unmac.h"

const char *exename="unmac";

/* Main.
 */
 
int main(int argc,char **argv) {

  /* Read the command line.
   */
  if ((argc>0)&&argv&&argv[0]&&argv[0][0]) exename=argv[0];
  const char *dstpath=0;
  const char *srcpath=0;
  int argi=1;
  while (argi<argc) {
    const char *arg=argv[argi++];
    if (!arg||!arg[0]) continue;
    
    // Positional?
    if (arg[0]!='-') {
      if (srcpath) {
        fprintf(stderr,"%s: Unexpected argument '%s'\n",exename,arg);
        return 1;
      }
      srcpath=arg;
      continue;
    }
    
    // Known options, grab a la carte by prefix.
    if (!memcmp(arg,"-o",2)) {
      if (dstpath) {
        fprintf(stderr,"%s: Multiple output paths.\n",exename);
        return 1;
      }
      dstpath=arg+2;
      continue;
    }
    
    fprintf(stderr,"%s: Unexpected option '%s'\n",exename,arg);
    return 1;
  }
  if (!dstpath||!srcpath) {
    fprintf(stderr,"%s: Must supply input and output paths.\n",exename);
    return 1;
  }
  
  /* Acquire the input file.
   */
  struct file *src=file_new_read(srcpath,-1);
  if (!src) {
    fprintf(stderr,"%s: Failed to read input file.\n",srcpath);
    return 1;
  }
  
  /* Canonicalize incrementally per path.
   */
  int srcpathc=0;
  while (srcpath[srcpathc]) srcpathc++;
  int sepp=path_split(srcpath,srcpathc);
  const char *base=srcpath+sepp+1;
  int basec=srcpathc-sepp-1;
  while (basec) {
    char sfx[16];
    int sfxc=unmac_normalize_suffix(sfx,sizeof(sfx),base,basec);
    if ((sfxc<1)||(sfxc>sizeof(sfx))) break;
    basec-=sfxc;
    struct file *next=0;
    int err=0;
         if ((sfxc==4)&&!memcmp(sfx,".hqx",4)) err=binhex_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".bin",4)) err=macbinary_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".cpt",4)) err=compactpro_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".sit",4)) err=stuffit_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".img",4)) err=diskimage_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".dmg",4)) err=diskimage_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".hfs",4)) err=diskimage_decode_file(&next,src);
    if (err<0) {
      if (err!=-2) fprintf(stderr,"%s: Failed to unpack input (at suffix '%.*s').\n",srcpath,sfxc,sfx);
      return 1;
    }
    if (!err) {
      file_del(next);
      break;
    }
    if (next) {
      file_del(src);
      src=next;
    }
  }
  
  /* Compose a list of steps based on (dstpath)'s suffixes.
   */
  int dstpathc=0;
  while (dstpath[dstpathc]) dstpathc++;
  sepp=path_split(dstpath,dstpathc);
  base=dstpath+sepp+1;
  basec=dstpathc-sepp-1;
  #define STEP_LIMIT 16
  struct step {
    char sfx[16];
    int sfxc;
  } stepv[STEP_LIMIT];
  struct step *step=stepv+STEP_LIMIT;
  int stepc=0;
  while (basec&&(stepc<STEP_LIMIT)) {
    struct step *nextstep=step-1;
    nextstep->sfxc=unmac_normalize_suffix(nextstep->sfx,sizeof(nextstep->sfx),base,basec);
    if ((nextstep->sfxc<1)||(nextstep->sfxc>sizeof(nextstep->sfx))) break;
    basec-=nextstep->sfxc;
    step--;
    stepc++;
  }
  #undef STEP_LIMIT
  
  /* Run the collected steps in order.
   */
  for (;stepc-->0;step++) {
    struct file *next=0;
    int err=0;
         if ((step->sfxc==4)&&!memcmp(step->sfx,".hqx",4)) err=binhex_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".bin",4)) err=macbinary_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".cpt",4)) err=compactpro_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".sit",4)) err=stuffit_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".img",4)) err=diskimage_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".dmg",4)) err=diskimage_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".hfs",4)) err=diskimage_encode_file(&next,src);
    else fprintf(stderr,"%s: Ignoring unknown suffix '%.*s'\n",dstpath,step->sfxc,step->sfx);
    if (err<0) {
      if (err!=-2) fprintf(stderr,"%s: Unspecified error encoding to '%.*s'\n",srcpath,step->sfxc,step->sfx);
      return 1;
    }
    if (!err) {
      file_del(next);
      break;
    }
    if (next) {
      file_del(src);
      src=next;
    }
  }
  
  /* Now we have the output in (src). Write it out.
   */
  if (file_set_path(src,dstpath,-1)<0) return 1;
  int err=file_write_to_disk(src);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Failed to write output.\n",src->path);
    return 1;
  }
  return 0;
}
