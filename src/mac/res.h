/* res.h
 * Helpers for working with Macintosh resource forks.
 */
 
#ifndef RES_H
#define RES_H

struct resfork;

void resfork_del(struct resfork *resfork);

/* Ideally, create a resfork with "borrow", then you hold (serial) constant throughout its life.
 * Copy and handoff semantics available too if you want.
 * Avoid copy; resforks might be huge.
 */
struct resfork *resfork_new_borrow(const void *serial,int serialc);
struct resfork *resfork_new_copy(const void *serial,int serialc);
struct resfork *resfork_new_handoff(void *serial,int serialc);

/* Call for every resource or until you return nonzero.
 * (rid) are unsigned to us. When we give one in 32768..65535, to MacOS that's negative.
 * Nothing is explicitly sorted, but they do naturally group by (type).
 */
int resfork_for_each(
  struct resfork *resfork,
  int (*cb)(const void *type,uint16_t rid,const void *v,int c,const char *name,int namec,uint8_t attr,void *userdata),
  void *userdata
);

#endif
