#include "unmac.h"

#define RD16(v) ((((uint8_t*)(v))[0]<<8)|((uint8_t*)(v))[1])
#define RD32(v) ((((uint8_t*)(v))[0]<<24)|(((uint8_t*)(v))[1]<<16)|(((uint8_t*)(v))[2]<<8)|((uint8_t*)(v))[3])

/* Internal definition of resfork container.
 */
 
struct resfork {
  const uint8_t *v;
  int c;
  int ownv;
  
  // (heap) and (toc) point into (v).
  const uint8_t *heap,*toc;
  int heapc,tocc;
  
  struct res {
    uint8_t type[4];
    uint16_t rid;
    const char *name; // Points into (v).
    int namec;
    const void *v; // Points into (v).
    int c;
    uint8_t attr; // Not sure what the bits mean. Surely knowable, if we ever care.
  } *resv;
  int resc,resa;
};

/* Cleanup.
 */
 
void resfork_del(struct resfork *resfork) {
  if (!resfork) return;
  if (resfork->v&&resfork->ownv) free((void*)resfork->v);
  if (resfork->resv) free(resfork->resv);
  free(resfork);
}

/* Add a resource.
 * They aren't sorted, tho they naturally group by type.
 * (serial) and (name) must belong to the master serial so we can borrow.
 */
 
static int resfork_add_res(struct resfork *resfork,const void *type,int rid,int attr,const void *serial,int serialc,const char *name,int namec) {
  if (resfork->resc>=resfork->resa) {
    int na=resfork->resa+256;
    if (na>INT_MAX/sizeof(struct res)) return -1;
    void *nv=realloc(resfork->resv,sizeof(struct res)*na);
    if (!nv) return -1;
    resfork->resv=nv;
    resfork->resa=na;
  }
  struct res *res=resfork->resv+resfork->resc++;
  memcpy(res->type,type,4);
  res->rid=rid;
  res->attr=attr;
  res->v=serial;
  res->c=serialc;
  res->name=name;
  res->namec=namec;
  return 0;
}

/* Add a reflist, ie multiple resources of one type.
 * Each entry is 12 bytes.
 */
 
static int resfork_add_reflist(struct resfork *resfork,const void *type,const uint8_t *src,int resc,const uint8_t *names,int namesc) {
  char repr[16]; int reprc=unmac_repr_ostype(repr,sizeof(repr),type);
  for (;resc-->0;src+=12) {
    int rid=RD16(src);
    int namep=RD16(src+2);
    int attr=src[4];
    int heapp=(src[5]<<16)|(src[6]<<8)|src[7];
    // [8..11] reserved, ignore.
    
    const char *name=0;
    int namec=0;
    if (!(namep&0x8000)) {
      if (namep>=namesc) return -1;
      namec=names[namep++];
      if (namep>namesc-namec) return -1;
      name=(char*)(names+namep);
    }
    
    if (heapp>resfork->heapc-4) return -1;
    int serialc=RD32(resfork->heap+heapp);
    heapp+=4;
    if ((serialc<0)||(heapp>resfork->heapc-serialc)) return -1;
    const void *serial=resfork->heap+heapp;
    
    if (resfork_add_res(resfork,type,rid,attr,serial,serialc,name,namec)<0) return -1;
  }
  return 0;
}

/* Initialize, after assigning (v,c).
 */
 
static int resfork_init(struct resfork *resfork) {
  if (resfork->c<1) return 0; // Call empty ok. The intent is obvious.
  
  /* Fork starts with a 16-byte header: Two offsets followed by two lengths.
   */
  if (resfork->c<16) return -1;
  int heapp=RD32(resfork->v+0);
  int tocp=RD32(resfork->v+4);
  int heapc=RD32(resfork->v+8);
  int tocc=RD32(resfork->v+12);
  if ((heapp<16)||(heapc<0)||(tocc<0)||(tocp<heapp+heapc)||(tocp>resfork->c-tocc)) return -1;
  resfork->heap=resfork->v+heapp;
  resfork->heapc=heapc;
  resfork->toc=resfork->v+tocp;
  resfork->tocc=tocc;
  
  /* TOC must be at least 30 bytes, and contains further pointers.
   * The first 24 bytes are garbage; space for Resource Manager to overwrite with live data.
   * I wonder if that live data ever slipped back into files on a write, and could be used to exfiltrate data...
   */
  if (resfork->tocc<30) return -1;
  int typesp=RD16(resfork->toc+24); // within (toc)
  int namesp=RD16(resfork->toc+26); // within (toc)
  int typec=RD16(resfork->toc+28)+1;
  int typesp_for_survey_purposes=typesp;
  if (typesp==28) {
    //TODO I've been getting 28 for typesp in every file. That's impossible, it overlaps (typec).
    // Finding that if we bump it to 30 everything works out, but what's going on here?
    // Well actually, we need the unadjusted value for computing Reference List offsets, a few lines later.
    // ...it happens in every file and this cudgel seems to fix it and do no harm. ok. Carry on.
    //fprintf(stderr,"%s: Bumping typesp from 28 to 30. No idea why this happens.\n",__func__);
    typesp=30;
  }
  if ((typesp<30)||(typesp>resfork->tocc)||(namesp>resfork->tocc)) return -1;
  if (typesp+typec*8>resfork->tocc) return -1;
  const uint8_t *names=resfork->toc+namesp;
  int namesc=resfork->tocc-namesp;
  
  /* Iterate types.
   */
  int typei=0,typerp=typesp;
  for (;typei<typec;typei++,typerp+=8) {
    const void *restype=resfork->toc+typerp;
    int resc=RD16(resfork->toc+typerp+4)+1;
    int reflistp=RD16(resfork->toc+typerp+6)+typesp_for_survey_purposes;
    if (reflistp+resc*12>resfork->tocc) return -1;
    if (resfork_add_reflist(resfork,restype,resfork->toc+reflistp,resc,names,namesc)<0) return -1;
  }
  
  return 0;
}

/* New.
 */
 
static struct resfork *resfork_new_incomplete() {
  struct resfork *resfork=calloc(1,sizeof(struct resfork));
  if (!resfork) return 0;
  return resfork;
}

struct resfork *resfork_new_borrow(const void *serial,int serialc) {
  if ((serialc<0)||(serialc&&!serial)) return 0;
  struct resfork *resfork=resfork_new_incomplete();
  if (!resfork) return 0;
  resfork->v=serial;
  resfork->c=serialc;
  resfork->ownv=0;
  if (resfork_init(resfork)<0) {
    resfork_del(resfork);
    return 0;
  }
  return resfork;
}

struct resfork *resfork_new_copy(const void *serial,int serialc) {
  if ((serialc<0)||(serialc&&!serial)) return 0;
  struct resfork *resfork=resfork_new_incomplete();
  if (!resfork) return 0;
  if (serialc) {
    if (!(resfork->v=malloc(serialc))) {
      resfork_del(resfork);
      return 0;
    }
    memcpy((void*)resfork->v,serial,serialc);
    resfork->c=serialc;
    resfork->ownv=1;
  }
  if (resfork_init(resfork)<0) {
    resfork_del(resfork);
    return 0;
  }
  return resfork;
}

struct resfork *resfork_new_handoff(void *serial,int serialc) {
  if ((serialc<0)||(serialc&&!serial)) return 0;
  struct resfork *resfork=resfork_new_incomplete();
  if (!resfork) return 0;
  resfork->v=serial;
  resfork->c=serialc;
  resfork->ownv=1;
  if (resfork_init(resfork)<0) {
    resfork_del(resfork);
    return 0;
  }
  return resfork;
}

/* Iterate resources.
 */
 
int resfork_for_each(
  struct resfork *resfork,
  int (*cb)(const void *type,uint16_t rid,const void *v,int c,const char *name,int namec,uint8_t attr,void *userdata),
  void *userdata
) {
  if (!resfork||!cb) return -1;
  const struct res *res=resfork->resv;
  int i=resfork->resc,err;
  for (;i-->0;res++) {
    if (err=cb(res->type,res->rid,res->v,res->c,res->name,res->namec,res->attr,userdata)) return err;
  }
  return 0;
}
