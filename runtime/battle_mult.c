/* Battle multipliers (the port plan's M3, after DQ9Recompiled's battle
 * multipliers, src/hooks/battle_multipliers.cpp; birabittoh, MIT): scale
 * the damage the party deals and takes, the EXP and gold a battle gives
 * and the chance of item drops, each as a percent (100 = the game's own
 * number, the default).
 *
 * THE ARBITRATION (the M3 bar, docs/PORTS.md): the multipliers get one
 * entry point, shared with the existing cheats mailbox (runtime/
 * mod_cheats.c) - the live cheat lists under Cheats > All cheats and
 * codes (cheats/codes/multiplier-*.txt write the switches below, so the
 * values travel in the session's input stream and every PC applies the
 * same multiplier at the same frame, friends included). The Cheats
 * menu's old "Experience x2..x8" row rode a second mechanism of its own
 * (cheats.c's XP_MULT wrap of the rewards function); it is retired into
 * this one: cheats.ini's experience key still loads (as the local
 * default, single player only, the old row's rule), and the competing
 * wrap is gone. Upstream's own exp-x2/x4/x8 and gold-x2/x4/x8 code mods
 * (cheats/codes, upstream's files, left as they are) patch the multiply
 * in the battle setup itself - with one of those on, a multiplier here
 * multiplies on top of it; the interaction matrix records the pair.
 *
 * The seams, each cross-read against this fork's own map and relocs
 * (the M2 evidence standard; the addresses are USA, region.py moves the
 * main-module ones for the European ROM - and each move lands exactly on
 * DQ9Recompiled's documented EU site, five independent confirmations):
 *
 * - damage: func_ov024_021e6a90 (the damage of one hit; the fork's own
 *   cheats already wrap it - this line is the outermost of the chain).
 *   Their hook scales the hit at the action executor's store; the
 *   executor's call (from 0x021EC7A8, in this fork's relocs) returns to
 *   0x021EC7AC, so the wrap gates on that return address and reads the
 *   attacker and target ids from the executor's frame exactly where
 *   their hook does (sp+0xD2 / sp+0xD0, the same sp - the call and the
 *   store are adjacent instructions). A hit on the same side (a heal, a
 *   confused ally) keeps its value; damage of 0 or less keeps its sign.
 * - EXP: func_ov023_021f5150 (the battle's rewards; r2 = the four
 *   members' experience, this fork's own documented seam) - each amount
 *   is scaled in place before the game hands them out, so the levels
 *   gained and the results message say what was really gained (the
 *   fork's rule from the retired row, kept: cap 9,999,999 each).
 * - gold: func_ov023_021f44d0 (this machine's gold share; its one
 *   caller is the rewards function itself, call at 0x021F51E8 in the
 *   relocs) - the share is scaled on its way back.
 * - drops: the two 1/N rolls of the drop function (func_ov023_021f454c)
 *   call the game's RNG from 0x021F4A04 and 0x021F4ACC (both in this
 *   fork's relocs), and the boss-item percentage roller from
 *   0x021F47E8; the RNG (main 02032370) and the roller (main 020742fc)
 *   are wrapped, gated on those return addresses, so every other caller
 *   of the game's RNG passes through.
 *   A sure drop stays sure: N of 1 is left alone, and a 100% chance is
 *   not touched; the chance form is exact - answering with 0 (a hit)
 *   or the chance itself (a miss) makes the caller's own compare say
 *   what floor(chance * percent / 100) would have said.
 *
 * Off (every row at 100, the default) each wrap reads one word and
 * passes through; the harness (tests/datawave) holds the fallback
 * proof and the measured cost. The values live in mod_cheats.c's frame
 * state (the mailbox), with a local default from cheats.ini's old key -
 * battle_mult_percent() picks the mailbox value when a live cheat set
 * one, else the local one, but never a local one while a session is on
 * (cheats.c's standing rule: only what travels in the input stream may
 * change a battle while playing together). Unverified on a real ROM here
 * (the GPC2 rule): the sites and offsets are DQ9Recompiled's documented
 * reverse engineering, cross-read against this fork's symbol map and
 * relocs; the wraps are fail-closed on any caller they do not know.
 * Experimental while it is. Deterministic: it only scales numbers the
 * game itself computed. */
#include <stdint.h>

#include "nds.h"

#include "battle_mult.h"

/* mod_cheats.c: the mailbox's frame state (percent, 100 = untouched).
 * Cleared every frame before the cheats of the input stream set them,
 * like every g_mod_* switch - so nothing local can linger into a
 * session's battle. */
extern uint32_t g_mod_mult[5];

/* cheats.c: the local defaults (the old Cheats-menu row's values), and
 * whether cheats may run at all right now (the USA version, and not
 * while playing together). */
extern uint32_t g_mult_local[5];
int cheats_available(void);

static int in_range(int row) { return row >= 0 && row < 5; }

void battle_mult_set(int row, int percent) {
    /* the local default: kept for cheats.ini's old experience key and
     * the tests; the live values arrive through the mailbox instead */
    if (!in_range(row)) return;
    if (percent < 25) percent = 25;
    if (percent > 800) percent = 800;
    g_mult_local[row] = (uint32_t)percent;
}

int battle_mult_percent(int row) {
    if (!in_range(row)) return 100;
    if (g_mod_mult[row] >= 25 && g_mod_mult[row] <= 800) return (int)g_mod_mult[row];
    if (g_mult_local[row] >= 25 && g_mult_local[row] <= 800 && cheats_available())
        return (int)g_mult_local[row];
    return 100;
}

/* value * percent / 100, at least 1 when value was, and never below a
 * value already above the cap (their Scale, kept exactly). */
static uint32_t scale(uint32_t value, int percent, uint32_t cap) {
    if (percent == 100 || value == 0) return value;
    uint64_t scaled = (uint64_t)value * (uint64_t)(unsigned)percent / 100u;
    if (scaled == 0) scaled = 1;
    const uint64_t limit = value > cap ? (uint64_t)value : (uint64_t)cap;
    return scaled > limit ? (uint32_t)limit : (uint32_t)scaled;
}

/* ---- the wraps (wrap.txt; the chain's outermost where one exists) ---- */

/* func_ov024_021e6a90: the damage of one hit, after the game (and the
 * cheats' own chain inside it) worked it out. */
void wrap_battle_mult_damage_orig(Cpu* c);
void wrap_battle_mult_damage(Cpu* c) {
    const int percent_dealt = battle_mult_percent(BM_DEALT);
    const int percent_taken = battle_mult_percent(BM_TAKEN);
    if (percent_dealt == 100 && percent_taken == 100) {
        wrap_battle_mult_damage_orig(c);
        return;
    }
    wrap_battle_mult_damage_orig(c);
    if ((int32_t)c->r[0] <= 0) return;                 /* a heal or a miss keeps its value */
    if (c->r[14] != 0x021EC7ACu) return;               /* only the action executor's hit (the call at 0x021EC7A8) */
    const int16_t attacker = (int16_t)mem_read16(c->r[13] + 0xD2u);
    const int16_t target = (int16_t)mem_read16(c->r[13] + 0xD0u);
    const int party_attacker = attacker >= 0 && attacker < 4;
    const int party_target = target >= 0 && target < 4;
    if (party_attacker == party_target) return;        /* same side: no scaling (their rule) */
    c->r[0] = scale(c->r[0], party_target ? percent_taken : percent_dealt, 9999u);
}

/* func_ov023_021f5150: hands out the battle's rewards (r2: the four
 * members' experience). Scaled in place before it runs. */
void wrap_battle_mult_rewards_orig(Cpu* c);
void wrap_battle_mult_rewards(Cpu* c) {
    const int percent = battle_mult_percent(BM_EXP);
    if (percent != 100) {
        uint32_t a = c->r[2];
        for (int i = 0; i < 4; i++, a += 4) {
            uint64_t v = (uint64_t)mem_read32(a) * (uint64_t)(unsigned)percent / 100u;
            if (v == 0 && mem_read32(a) != 0) v = 1;
            mem_write32(a, v > 9999999u ? 9999999u : (uint32_t)v);
        }
    }
    wrap_battle_mult_rewards_orig(c);
}

/* func_ov023_021f44d0: this machine's gold share, on its way back. */
void wrap_battle_mult_gold_orig(Cpu* c);
void wrap_battle_mult_gold(Cpu* c) {
    wrap_battle_mult_gold_orig(c);
    const int percent = battle_mult_percent(BM_GOLD);
    if (percent != 100) c->r[0] = scale(c->r[0], percent, 0x98967Fu);
}

/* func_02032370 (main): the game's 1/N roller. The drop function's two
 * rolls return to 0x021F4A08 and 0x021F4AD0 (this fork's relocs); every
 * other caller passes through. N of 1 stays N of 1 (a sure drop). */
void wrap_battle_mult_odds_orig(Cpu* c);
void wrap_battle_mult_odds(Cpu* c) {
    const int percent = battle_mult_percent(BM_DROPS);
    if (percent != 100 && (c->r[14] == 0x021F4A08u || c->r[14] == 0x021F4AD0u)) {
        const uint32_t n = c->r[0];
        if (n > 1) {                                    /* N of 1 stays sure (their rule) */
            uint64_t scaled = (uint64_t)n * 100u / (uint64_t)(unsigned)percent;
            if (scaled < 1) scaled = 1;
            if (scaled > 0x7FFFFFFFu) scaled = 0x7FFFFFFF;
            c->r[0] = (uint32_t)scaled;
        }
    }
    wrap_battle_mult_odds_orig(c);
}

/* func_020742fc (main, NextRandomMax): the percentage roller. The boss
 * items' roll of the drop function returns to 0x021F47EC (in this
 * fork's relocs); the chance sits at sp+0x14 of that same frame (their
 * documented offset; the call is two instructions past the load). A
 * chance of 0 or 100 is left alone (never, or sure); otherwise the wrap
 * works out their scaled chance - floor(chance * percent / 100), at
 * least 1, capped at sure - and answers with 0 (a hit, below any
 * chance of 1 or more) or the chance itself (a miss), so the caller's
 * own compare says exactly what their hook made it say. */
void wrap_battle_mult_chance_orig(Cpu* c);
void wrap_battle_mult_chance(Cpu* c) {
    wrap_battle_mult_chance_orig(c);
    const int percent = battle_mult_percent(BM_DROPS);
    if (percent == 100 || c->r[14] != 0x021F47ECu) return;
    const uint32_t chance = mem_read16(c->r[13] + 0x14u);
    if (chance == 0 || chance >= 100) return;
    uint64_t scaled = (uint64_t)chance * (uint64_t)(unsigned)percent / 100u;
    if (scaled == 0) scaled = 1;
    if (scaled > 100) scaled = 100;
    c->r[0] = (uint64_t)c->r[0] < scaled ? 0u : chance;
}
