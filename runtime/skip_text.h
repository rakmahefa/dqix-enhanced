/* Skip text (the port plan's M2): the switch. The print step's wrap is in
 * skip_text.c, named in wrap.txt. */
#ifndef DQIX_SKIP_TEXT_H
#define DQIX_SKIP_TEXT_H

/* settings.ini's skip_text, off by default (Game > Skip text, shown once
 * switched on - the experimental rule). */
void skip_text_set(int on);
int skip_text_enabled(void);

/* the message manager's print step (named in wrap.txt; the generated code
 * calls it, and tests/convenience's harness too). */
struct Cpu;
void wrap_skip_text(struct Cpu* c);

#endif
