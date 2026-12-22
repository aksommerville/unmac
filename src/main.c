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
    "  convert        Convert a file from one format to another.\n"
    "  describe       One-line description of INPUT.\n"
    "  list           Detail content of an archive or wrapper.\n"
    "  applymasks     Rewrite PICT PNGs in place where we determine one is a mask of another.\n"
    "\n"
    "OPTIONS for convert:\n"
    "  --srcfmt=FORMAT    Input format. If not specified, we infer from path or content, or fail.\n"
    "  --dstfmt=FORMAT    Output format. If not specified, we infer from path, take the obvious choice, or fail.\n"
    "\n"
    "FORMAT:\n"
    "  macbinary,bin     MacBinary.\n"
    "  binhex,hqx        BinHex.\n"
    "  rsrc,res          Resource fork from BinHex or MacBinary.\n"
    "  data              Data fork from BinHex or MacBinary.\n"
    "  finfo             128-byte File Info chunk from BinHex or MacBinary.\n"
    "  modern            Opinionated conversion of an entire extracted resource fork.\n"
    "  d,dir,directory   Indicate that a directory is expected.\n"
    "\n"
    "EXAMPLES:\n"
    "  Extract data fork from a MacBinary archive:               unmac convert -omyfile.data myfile.bin\n"
    "  Extract MacBinary archive to a directory with 3 children: unmac convert -omyfile.d myfile.bin\n"
    "  Extract all resources from a resource fork:               unmac convert -omyfile.d myfile.rsrc\n"
    "  Convert extracted resources to modern formats:            unmac convert -omyfile.cvt.d myfile.d --dstfmt=modern\n"
    "\n"
    "Note that StuffIt, CompactPro, and HFS are not supported.\n"
    "Originally planned to, but they're complicated and other perfectly adequate tools exist.\n"
    "Use `unar` for StuffIt or CompactPro, and `hfsutils` for HFS.\n"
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
  
  if ((kc==6)&&!memcmp(k,"dstfmt",6)) {
    if (g.dstfmt) {
      fprintf(stderr,"%s: Multiple output formats.\n",g.exename);
      return -2;
    }
    g.dstfmt=v;
    return 0;
  }
  
  if ((kc==6)&&!memcmp(k,"srcfmt",6)) {
    if (g.srcfmt) {
      fprintf(stderr,"%s: Multiple input formats.\n",g.exename);
      return -2;
    }
    g.srcfmt=v;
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
  
  if (0) { // XXX Show the command, because I'm debugging while running from a multi-entry script.
    fprintf(stderr,">> %s",g.exename);
    int i=1; for (;i<argc;i++) fprintf(stderr," %s",argv[i]);
    fprintf(stderr,"\n");
  }
  
  #define _(tag) if (!strcmp(g.command,#tag)) err=unmac_main_##tag();
       _(help)
  else _(describe)
  else _(list)
  else _(convert)
  else _(applymasks)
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
