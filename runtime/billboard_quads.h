/* Billboard quads (the port plan's M3): the switch. The two command
 * wraps are in billboard_quads.c, named in wrap.txt. */
#ifndef DQIX_BILLBOARD_QUADS_H
#define DQIX_BILLBOARD_QUADS_H

/* settings.ini's billboard_quads, off by default (Game > Billboard
 * quads, shown once switched on - the experimental rule). Their port
 * runs unconditionally; this fork's options model wants the switch. */
void billboard_quads_set(int on);
int billboard_quads_enabled(void);

/* the BBY node command and the shape command (named in wrap.txt; the
 * generated code calls them, and tests/datawave's harness too). */
struct Cpu;
void wrap_billboard_node(struct Cpu* c);
void wrap_billboard_shape(struct Cpu* c);

#endif
