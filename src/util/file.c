#include "file.h"
#include "fs.h"
#include "unmac.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>

/* Cleanup.
 */
 
static void file_cleanup_inner(struct file *file) {
  if (file->parent) {
    fprintf(stderr,"!!! file %p '%.*s' being deleted with parent %p still assigned !!!\n",file,file->pathc,file->path,file->parent);
  }
  if (file->childv) {
    while (file->childc-->0) {
      struct file *child=file->childv[file->childc];
      child->parent=0;
      file_del(child);
    }
    free(file->childv);
  }
  if (file->path) free(file->path);
  if (file->data) free(file->data);
  if (file->res) free(file->res);
  if (file->finfo) free(file->finfo);
}
 
void file_cleanup(struct file *file) {
  if (!file) return;
  file_cleanup_inner(file);
  memset(file,0,sizeof(struct file));
}

void file_del(struct file *file) {
  if (!file) return;
  file_cleanup_inner(file);
  free(file);
}

/* New.
 */

struct file *file_new_empty(const char *path,int pathc,char mode) {
  switch (mode) {
    case 'f': case 'd': case 'm': break;
    default: return 0;
  }
  struct file *file=calloc(1,sizeof(struct file));
  if (!file) return 0;
  file->mode=mode;
  if (file_set_path(file,path,pathc)<0) { file_del(file); return 0; }
  return file;
}

/* Callback reading directory.
 */
 
static int file_read_dir_cb(const char *path,const char *base,char type,void *userdata) {
  struct file *parent=userdata;
  if (!type) type=file_get_type(path);
  if ((type!='f')&&(type!='d')) return 0; // Ignore special files.
  if (!file_spawn_read(parent,base,-1)) return -1;
  return 0;
}

/* New, from disk.
 */
 
struct file *file_new_read(const char *path,int pathc) {
  struct file *file=file_new_empty(path,pathc,'f'); // 'f' until we determine otherwise.
  if (!file) return 0;
  switch (file_get_type(file->path)) {
    case 'f': { // Could be regular file or mac file.
        char subpath[1024];
        if (file->pathc>sizeof(subpath)-7) { file_del(file); return 0; }
        memcpy(subpath,file->path,file->pathc);
        memcpy(subpath+file->pathc,".rsrc",6);
        if (file_get_type(subpath)=='f') { file->mode='m'; break; }
        memcpy(subpath+file->pathc,".finfo",7);
        if (file_get_type(subpath)=='f') { file->mode='m'; break; }
      } break;
    case 'd': file->mode='d'; break;
    default: file_del(file); return 0;
  }
  switch (file->mode) {
    case 'f': {
        if ((file->datac=file_read(&file->data,file->path))<0) {
          file_del(file);
          return 0;
        }
      } break;
    case 'd': {
        if (dir_read(file->path,file_read_dir_cb,file)<0) {
          file_del(file);
          return 0;
        }
      } break;
    case 'm': {
        // All three forks are optional. At least one must exist, for us to have gotten 'm' in the first place.
        if ((file->datac=file_read(&file->data,file->path))<0) file->datac=0;
        char subpath[1024];
        if (file->pathc>sizeof(subpath)-7) { file_del(file); return 0; }
        memcpy(subpath,file->path,file->pathc);
        memcpy(subpath+file->pathc,".rsrc",6);
        if ((file->resc=file_read(&file->res,subpath))<0) file->resc=0;
        memcpy(subpath+file->pathc,".finfo",7);
        if ((file->finfoc=file_read(&file->finfo,subpath))<0) file->finfoc=0;
      } break;
    default: file_del(file); return 0;
  }
  return file;
}

/* Data accessors.
 */

int file_set_path(struct file *file,const char *src,int srcc) {
  if (!file) return -1;
  if (!src) srcc=0; else if (srcc<0) { srcc=0; while (src[srcc]) srcc++; }
  char *nv=0;
  if (srcc) {
    if (!(nv=malloc(srcc+1))) return -1;
    memcpy(nv,src,srcc);
    nv[srcc]=0;
  }
  if (file->path) free(file->path);
  file->path=nv;
  file->pathc=srcc;
  return 0;
}

int file_set_data(struct file *file,const void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  void *nv=0;
  if (srcc) {
    if (!(nv=malloc(srcc))) return -1;
    memcpy(nv,src,srcc);
  }
  if (file->data) free(file->data);
  file->data=nv;
  file->datac=srcc;
  return 0;
}

int file_set_res(struct file *file,const void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  void *nv=0;
  if (srcc) {
    if (!(nv=malloc(srcc))) return -1;
    memcpy(nv,src,srcc);
  }
  if (file->res) free(file->res);
  file->res=nv;
  file->resc=srcc;
  return 0;
}

int file_set_finfo(struct file *file,const void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  void *nv=0;
  if (srcc) {
    if (!(nv=malloc(srcc))) return -1;
    memcpy(nv,src,srcc);
  }
  if (file->finfo) free(file->finfo);
  file->finfo=nv;
  file->finfoc=srcc;
  return 0;
}

int file_handoff_data(struct file *file,void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  if (file->data) free(file->data);
  file->data=src;
  file->datac=srcc;
  return 0;
}

int file_handoff_res(struct file *file,void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  if (file->res) free(file->res);
  file->res=src;
  file->resc=srcc;
  return 0;
}

int file_handoff_finfo(struct file *file,void *src,int srcc) {
  if (!file||(srcc<0)||(srcc&&!src)) return -1;
  if (file->finfo) free(file->finfo);
  file->finfo=src;
  file->finfoc=srcc;
  return 0;
}

/* Test ancestry.
 */

int file_is_ancestor(const struct file *ancestor,const struct file *descendant) {
  if (!ancestor) return 0;
  for (;descendant;descendant=descendant->parent) {
    if (ancestor==descendant) return 1;
  }
  return 0;
}

/* Add child to directory.
 */
 
int file_add_child(struct file *parent,struct file *child) {
  if (!parent||!child) return -1;
  if (child->parent) return -1;
  if (parent->mode!='d') return -1;
  if (file_is_ancestor(child,parent)) return -1;
  if (parent->childc>=parent->childa) {
    int na=parent->childa+16;
    if (na>INT_MAX/sizeof(void*)) return -1;
    void *nv=realloc(parent->childv,sizeof(void*)*na);
    if (!nv) return -1;
    parent->childv=nv;
    parent->childa=na;
  }
  parent->childv[parent->childc++]=child;
  child->parent=parent;
  return 0;
}

/* Remove child.
 */
 
int file_remove_child(struct file *parent,struct file *child) {
  if (!parent||!child) return -1;
  int i=parent->childc;
  while (i-->0) {
    if (parent->childv[i]==child) return file_remove_child_at(parent,i);
  }
  return -1;
}

int file_remove_child_at(struct file *parent,int p) {
  if (!parent) return -1;
  if ((p<0)||(p>=parent->childc)) return -1;
  struct file *child=parent->childv[p];
  parent->childc--;
  memmove(parent->childv+p,parent->childv+p+1,sizeof(void*)*(parent->childc-p));
  child->parent=0;
  file_del(child);
  return 0;
}

struct file *file_yoink_child_at(struct file *parent,int p) {
  if (!parent) return 0;
  if ((p<0)||(p>=parent->childc)) return 0;
  struct file *child=parent->childv[p];
  parent->childc--;
  memmove(parent->childv+p,parent->childv+p+1,sizeof(void*)*(parent->childc-p));
  child->parent=0;
  return child;
}

/* Spawn child.
 */

struct file *file_spawn_empty(struct file *file,const char *base,int basec,char mode) {
  struct file *child=file_new_empty(base,basec,mode);
  if (!child) return 0;
  if (file_add_child(file,child)<0) {
    file_del(child);
    return 0;
  }
  return child;
}

struct file *file_spawn_read(struct file *file,const char *base,int basec) {
  char path[1024];
  int pathc=path_join(path,sizeof(path),file->path,file->pathc,base,basec);
  if ((pathc<1)||(pathc>=sizeof(path))) return 0;
  struct file *child=file_new_read(path,pathc);
  if (!child) return 0;
  if (file_add_child(file,child)<0) {
    file_del(child);
    return 0;
  }
  file_set_path(child,base,basec);
  return child;
}

/* Full path, including parents.
 */
 
int file_get_full_path(char *dst,int dsta,const struct file *file) {
  int dstc=0;
  if (file) {
    if (file->parent) {
      dstc=file_get_full_path(dst,dsta,file->parent);
      if (dstc<0) return dstc;
      if (dstc<dsta) dst[dstc]='/';
      dstc++;
    }
    if (dstc<=dsta-file->pathc) memcpy(dst+dstc,file->path,file->pathc);
    dstc+=file->pathc;
  }
  if (dstc<dsta) dst[dstc]=0;
  return dstc;
}

/* Write.
 */
 
int file_write_to_disk(struct file *file) {
  if (!file) return -1;
  char path[1024];
  int pathc=file_get_full_path(path,sizeof(path),file);
  if ((pathc<1)||(pathc>=sizeof(path))) return -1;
  switch (file->mode) {
  
    case 'f': return file_write(path,file->data,file->datac);
    
    case 'd': {
        if (dir_mkdir(path)<0) return -1;
        struct file **childp=file->childv;
        int i=file->childc;
        for (;i-->0;childp++) {
          int err=file_write_to_disk(*childp);
          if (err<0) return err;
        }
      } return 0;
      
    case 'm': {
        char subpath[1024];
        if (pathc>sizeof(subpath)-7) return -1;
        if (g.forks_data) {
          unlink(path);
          if (file->datac&&(file_write(path,file->data,file->datac)<0)) return -1;
        }
        memcpy(subpath,path,pathc);
        if (g.forks_res) {
          memcpy(subpath+pathc,".rsrc",6);
          unlink(subpath);
          if (file->resc&&(file_write(subpath,file->res,file->resc)<0)) return -1;
        }
        if (g.forks_finfo) {
          memcpy(subpath+pathc,".finfo",7);
          unlink(subpath);
          if (file->finfoc&&(file_write(subpath,file->finfo,file->finfoc)<0)) return -1;
        }
      } return 0;
  }
  return -1;
}

/* Assertions.
 */
 
int file_assert_mode(struct file *file,char mode) {
  if (!file) {
    fprintf(stderr,"Null file.\n");
    return -2;
  }
  if (file->mode!=mode) {
    fprintf(stderr,"%.*s: Expected mode '%c' but found mode '%c'.\n",file->pathc,file->path,mode,file->mode);
    return -2;
  }
  return 0;
}

int file_assert_mac_or_regular(struct file *file) {
  if (!file) {
    fprintf(stderr,"Null file.\n");
    return -2;
  }
  if ((file->mode!='f')&&(file->mode!='m')) {
    fprintf(stderr,"%.*s: Expected Mac or Regular file, found mode '%c'.\n",file->pathc,file->path,file->mode);
    return -2;
  }
  return 0;
}
