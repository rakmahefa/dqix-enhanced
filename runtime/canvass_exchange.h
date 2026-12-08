/* Tag-mode exchange grace (the port plan's M2): the switch. The all-sent
 * checker's wrap is in canvass_exchange.c, named in wrap.txt. */
#ifndef DQIX_CANVASS_EXCHANGE_H
#define DQIX_CANVASS_EXCHANGE_H

/* settings.ini's canvass_grace, off by default (Game > Tag-mode exchange
 * grace, shown once switched on - the experimental rule). */
void canvass_grace_set(int on);
int canvass_grace_enabled(void);

/* the all-sent checker (named in wrap.txt; the generated code calls it,
 * and tests/convenience's harness too). */
struct Cpu;
void wrap_canvass_exchange(struct Cpu* c);

#endif
