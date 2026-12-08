/* Skip intros (the port plan's M1, docs/PORTS.md): the switch. The boot
 * sequence's wrap itself is in skip_intros.c, named in wrap.txt. */
#ifndef DQIX_SKIP_INTROS_H
#define DQIX_SKIP_INTROS_H

/* settings.ini's skip_intros, off by default (Game > Skip intros, shown
 * once switched on - the experimental rule, as the Journal). */
void skip_intros_set(int on);
int skip_intros_enabled(void);

/* the boot sequence's wrap (named in wrap.txt; the generated code calls
 * it, and tests/skip_intros' harness too). */
struct Cpu;
void wrap_skip_intros(struct Cpu* c);

#endif
