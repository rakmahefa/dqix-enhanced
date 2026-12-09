/* language.h - the language hot-switch port (the port plan's M6): the
 * language applied while the game runs, through the fork's own
 * firmware mirror and the game's own session text loader. */
#ifndef DQIX_LANGUAGE_H
#define DQIX_LANGUAGE_H

/* The option (Game > Language: switch at once, experimental): 0 = the
 * language applies at the next start (the old behaviour exactly), 1 =
 * choosing a language in the Game menu applies it at once. */
void language_hot_switch_set(int on);
int language_hot_switch_enabled(void);

/* Apply a language change now (code 1-5: English, French, German,
 * Italian, Spanish - the European ROM's five; the USA ROM is in
 * English and its menu rows stay off). Called from the Game menu's
 * language rows, only while the option is on: writes the firmware
 * mirror's language bits - the game's own refresh before every text
 * load carries it - and the swap wrap reloads the session tables at
 * the next pass boundary. */
void language_switch_now(int code);

/* The wrapped entries (wrap.txt): G3_SwapBuffers, where a pending switch
 * reloads the session text tables at the field loop's pass boundary, and
 * the session text loader, which the record notes (declared for the
 * proof harness; wrap.txt names them). */
void wrap_language_swap(struct Cpu* c);
void wrap_language_session(struct Cpu* c);

#endif
