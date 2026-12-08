/* Keep gathering spots (the port plan's M2): the switch. The emptying
 * function's wrap is in gathering_spots.c, named in wrap.txt. */
#ifndef DQIX_GATHERING_SPOTS_H
#define DQIX_GATHERING_SPOTS_H

/* settings.ini's gathering_spots, off by default (Game > Keep gathering
 * spots, shown once switched on - the experimental rule). */
void gathering_spots_set(int on);
int gathering_spots_enabled(void);

/* the emptying function (named in wrap.txt; the generated code calls it,
 * and tests/convenience's harness too). */
struct Cpu;
void wrap_gathering_spots(struct Cpu* c);

#endif
