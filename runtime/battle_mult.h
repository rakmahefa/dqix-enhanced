/* Battle multipliers (the port plan's M3): the five rows and their
 * percent values. The live values arrive through the cheats mailbox
 * (runtime/mod_cheats.c, g_mod_mult); this is the local-default side
 * (cheats.ini's old experience key, single player only). */
#ifndef DQIX_BATTLE_MULT_H
#define DQIX_BATTLE_MULT_H

/* the five rows */
enum { BM_DEALT, BM_TAKEN, BM_EXP, BM_GOLD, BM_DROPS, BM_ROWS };

/* the local default of one row (percent, 100 = the game's own number);
 * kept for cheats.ini's old experience key and the tests - the values
 * players switch while playing travel through the mailbox instead. */
void battle_mult_set(int row, int percent);

/* the percent that applies now: the mailbox's value when a live cheat
 * set one, else the local default (never while a session is on), else
 * 100. */
int battle_mult_percent(int row);

/* the wraps (named in wrap.txt; the tests drive them too) */
struct Cpu;
void wrap_battle_mult_damage(struct Cpu* c);
void wrap_battle_mult_rewards(struct Cpu* c);
void wrap_battle_mult_gold(struct Cpu* c);
void wrap_battle_mult_odds(struct Cpu* c);
void wrap_battle_mult_chance(struct Cpu* c);

#endif
