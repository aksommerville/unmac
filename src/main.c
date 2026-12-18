#include "unmac.h"

struct unmac g={0};

/* Print usage.
 */
 
static int unmac_main_help() {
  fprintf(stderr,
    "\n"
    "Usage: %s COMMAND [OPTIONS] -oOUTPUT INPUT\n"
    "\n"
    "COMMAND:\n"
    "  help           Print this message.\n"
    "  describe       One-line description of INPUT.\n"
    "  list           Detail content of an archive or wrapper.\n"
    "  unpack         Decode or expand archives.\n"
    "  binhex         Wrap INPUT in BinHex 4.\n"
    "  macbinary      Wrap INPUT in MacBinary 3.\n"
    "  compactpro     Generate a CompactPro archive from INPUT.\n"
    "  stuffit        Generate StuffIt archive from INPUT.\n"
    "  hfs            Generate an HFS disk image from INPUT.\n"
    "\n"
    "OPTIONS:\n"
    "  --forks=data,res,finfo       Which forks to produce, if output is a Mac file.\n"
    "\n"
    "If INPUT.rsrc or INPUT.finfo exist, they are treated as INPUT's resource fork and metadata respectively.\n"
    "metadata is a 128-byte MacBinary 3 header.\n"
    "\n"
  ,g.exename);
}

/* Receive command-line option.
 */
 
static int unmac_configure_kv(const char *k,int kc,const char *v,int vc) {
  if (!k) kc=0; else if (kc<0) { kc=0; while (k[kc]) kc++; }
  if (!v) vc=0; else if (vc<0) { vc=0; while (v[vc]) vc++; }
  
  if (!v) {
    if ((kc>3)&&!memcmp(k,"no-",3)) {
      k+=3;
      kc-=3;
      v="0";
      vc=1;
    } else {
      v="1";
      vc=1;
    }
  }
  
  // "help" is a command, not an option. But allow "--help" because it's conventional.
  if ((kc==4)&&!memcmp(k,"help",4)) {
    g.command="help";
    return 0;
  }
  
  if ((kc==1)&&!memcmp(k,"o",1)) {
    if (g.dstpath) {
      fprintf(stderr,"%s: Multiple output paths.\n",g.exename);
      return -2;
    }
    g.dstpath=v;
    return 0;
  }
  
  if ((kc==5)&&!memcmp(k,"forks",5)) {
    g.forks_data=g.forks_res=g.forks_finfo=0;
    int vp=0;
    while (vp<vc) {
      const char *token=v+vp;
      int tokenc=0;
      while ((vp<vc)&&(v[vp++]!=',')) tokenc++;
      if (!tokenc) ;
      else if ((tokenc==4)&&!memcmp(token,"data",4)) g.forks_data=1;
      else if ((tokenc==3)&&!memcmp(token,"res",3)) g.forks_res=1;
      else if ((tokenc==4)&&!memcmp(token,"rsrc",4)) g.forks_res=1;
      else if ((tokenc==5)&&!memcmp(token,"finfo",5)) g.forks_finfo=1;
      else fprintf(stderr,"%s: Ignoring unexpected token '%.*s' to '--forks'.\n",g.exename,tokenc,token);
    }
    return 0;
  }
  
  /* All other options get recorded generically for lookup by the command handler.
   */
  if (g.optc>=OPTV_LIMIT) {
    fprintf(stderr,"%s: Too many command-line options, limit %d.\n",g.exename,OPTV_LIMIT);
    return -2;
  }
  g.optv[g.optc++]=(struct option){.k=k,.v=v,.kc=kc,.vc=vc};
  return 0;
}

/* Read command line.
 */
 
static int unmac_configure(int argc,char **argv) {

  g.forks_data=g.forks_res=g.forks_finfo=1;
  
  if ((argc>=1)&&argv&&argv[0]&&argv[0][0]) g.exename=argv[0];
  else g.exename="unmac";
  
  int argi=1,err;
  while (argi<argc) {
    const char *arg=argv[argi++];
    if (!arg||!arg[0]) continue;
    
    /* Positional arguments are command, then srcpath, then error.
     */
    if (arg[0]!='-') {
      if (!g.command) {
        g.command=arg;
        continue;
      } else if (!g.srcpath) {
        g.srcpath=arg;
        continue;
      } else {
        fprintf(stderr,"%s: Unexpected argument '%s'\n",g.exename,arg);
        return -2;
      }
    }
    
    if (arg[1]!='-') {
      const char *v=0;
      if (arg[2]) v=arg+2;
      else if ((argi<argc)&&argv[argi]&&argv[argi][0]&&(argv[argi][0]!='-')) v=argv[argi++];
      if ((err=unmac_configure_kv(arg+1,1,v,-1))<0) {
        if (err!=-2) fprintf(stderr,"%s: Unexpected short option '%c'\n",g.exename,arg[1]);
        return -2;
      }
      continue;
    }
    
    if ((arg[2]=='-')||!arg[2]) {
      fprintf(stderr,"%s: Unexpected argument '%s'\n",g.exename,arg);
      return -2;
    }
    const char *k=arg+2;
    int kc=0;
    while (k[kc]&&(k[kc]!='=')) kc++;
    const char *v=0;
    if (k[kc]=='=') v=k+kc+1;
    else if ((argi<argc)&&argv[argi]&&argv[argi][0]&&(argv[argi][0]!='-')) v=argv[argi++];
    if ((err=unmac_configure_kv(k,kc,v,-1))<0) {
      if (err!=-2) fprintf(stderr,"%s: Unexpected long option '%.*s' = '%s'\n",g.exename,kc,k,v);
      return -2;
    }
  }
  
  return 0;
}

/* Main.
 */
 
int main(int argc,char **argv) {
  int err=unmac_configure(argc,argv);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error reading command line.\n",g.exename);
    return 1;
  }
  
  if (!g.command) {
    unmac_main_help();
    return 1;
  }
  
  #define _(tag) if (!strcmp(g.command,#tag)) err=unmac_main_##tag();
       _(help)
  else _(describe)
  else _(list)
  else _(unpack)
  else _(binhex)
  else _(macbinary)
  else _(compactpro)
  else _(stuffit)
  else _(hfs)
  else {
    fprintf(stderr,"%s: Unknown command '%s'. Try '--help'.\n",g.exename,g.command);
    return 1;
  }
  #undef _
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Unspecified error running command '%s'\n",g.exename,g.command);
    return 1;
  }
  
  return 0;
}

#if 0 /*XXX Old way, with loose inference about what actions to perform. I want it more explicit. */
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
#endif
