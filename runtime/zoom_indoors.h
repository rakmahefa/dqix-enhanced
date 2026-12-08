/* Zoom indoors (the port plan's M3): the switch. The flight starter's
 * wrap is in zoom_indoors.c, named in wrap.txt. */
#ifndef DQIX_ZOOM_INDOORS_H
#define DQIX_ZOOM_INDOORS_H

/* settings.ini's zoom_indoors, off by default (Game > Zoom indoors,
 * shown once switched on - the experimental rule). */
void zoom_indoors_set(int on);
int zoom_indoors_enabled(void);

/* the flight starter (named in wrap.txt; the generated code calls it,
 * and tests/datawave's harness too). */
struct Cpu;
void wrap_zoom_indoors(struct Cpu* c);

#endif
