/* file.h
 * A file can be either a regular file, directory, or a 3-part Mac file.
 * Whichever it is, it can be referenced by a single path.
 *
 * Mac files are special, they may contain three forks: Data, Resource, and Finfo.
 * On disk we'll follow a convention for Mac files:
 *    BASENAME       : Data fork
 *    BASENAME.rsrc  : Resource fork
 *    BASENAME.finfo : Finder Info. Or is it "File Info"? It's not a fork by Apple's standards, it's fs metadata.
 * It's unlikely that a file intended to be used as a data fork would have the suffix ".rsrc". That was used in the Mac days for resource-only files.
 *
 * Directories are presumed to contain regular files, but they may follow that Mac convention too.
 * Directories in memory contain the content of every file under them. They can be massively expensive.
 *
 * Finfo is exactly 128 bytes, following the MacBinary format.
 * Every MacBinary file starts with a verbatim finfo, the way we use them.
 */
 
#ifndef FILE_H
#define FILE_H

struct file {
  char mode; // [fdm]
  char *path; // Just the basename, if we're owned by a directory.
  int pathc;
  void *data; // Regular file, or data fork of Mac file.
  int datac;
  void *res,*finfo; // Mac file only.
  int resc,finfoc;
  struct file **childv; // Directory only.
  int childc,childa;
  struct file *parent; // WEAK, OPTIONAL, must be a directory.
  int scratch1; // Processors can use for whatever.
};

void file_cleanup(struct file *file);
void file_del(struct file *file);

struct file *file_new_empty(const char *path,int pathc,char mode);
struct file *file_new_read(const char *path,int pathc);

int file_set_path(struct file *file,const char *src,int srcc);
int file_set_data(struct file *file,const void *src,int srcc);
int file_set_res(struct file *file,const void *src,int srcc);
int file_set_finfo(struct file *file,const void *src,int srcc);
int file_handoff_data(struct file *file,void *src,int srcc);
int file_handoff_res(struct file *file,void *src,int srcc);
int file_handoff_finfo(struct file *file,void *src,int srcc);

int file_is_ancestor(const struct file *ancestor,const struct file *descendant); // Files *are* ancestors of themselves.
int file_add_child(struct file *parent,struct file *child); // HANDOFF
int file_remove_child(struct file *parent,struct file *child); // Deletes child.
int file_remove_child_at(struct file *parent,int p); // Deletes child.
struct file *file_yoink_child_at(struct file *parent,int p); // HANDOFF
struct file *file_spawn_empty(struct file *file,const char *base,int basec,char mode); // => WEAK
struct file *file_spawn_read(struct file *file,const char *base,int basec); // => WEAK

int file_get_full_path(char *dst,int dsta,const struct file *file);

/* Regular files just write out (data) and clobber anything at (path).
 * Mac files delete anything existing at all three paths, then write any that aren't empty.
 * Directories create the whole tree. Must not exist initially.
 * We use this awkward "_to_disk" name because fs.h also has "file_" functions. Ooops.
 */
int file_write_to_disk(struct file *file);

/* Simple assertions. If they fail, it's always with -2, and we log the reason.
 */
int file_assert_mode(struct file *file,char mode);
int file_assert_mac_or_regular(struct file *file);

#endif
