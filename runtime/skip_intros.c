/* Skip intros: past the boot logos and the opening movie, as the game
 * itself goes after a soft reset. The port plan's first port (docs/
 * PORTS.md, M1): DQ9Recompiled's skip intros (src/hooks/skip_intros.cpp
 * and its two sites, config/hooks/dq9_arm9_ov020.toml and dq9_arm9.toml;
 * birabittoh, MIT), translated into this fork's wrap mechanism.
 *
 * The game's own boot, the same in both regions (tools/region.py: the
 * European ROM inserts its 16 bytes at 0x0200F3B8, above main's movie
 * check below, and the overlays and the data never move):
 *
 *   The main loop (main, 0x02000C9C) calls overlay 20's boot sequence
 *   (func_ov020_0218b710, 0x0218B710). It reads the boot phase (ctx+0x7F6C
 *   through 0x0201202C; ctx = 0x020F33D8, the main loop's context) before
 *   `cmp r0, #0` at 0x0218BF38: 0, a cold boot, shows the logos; anything
 *   else, a soft reset, branches straight to 0x0218C444, which does the
 *   same post-logo bookkeeping the logo path ends with (phase = 5,
 *   mode = 0, ctx+0x7F70 = 1).
 *
 *   After the boot sequence returns, the main loop plays the opening movie
 *   (overlay 16) unless the byte at ctx+0x7F72 is set, before `cmp r1, #0`
 *   at 0x02000FD8. The skip branch only clears that byte; the played
 *   branch sets and clears ctx+0x63D6 around the movie, so leaving it out
 *   is neutral.
 *
 * So one wrap around the boot sequence carries the whole feature: at its
 * entry a phase of 0 becomes 1 - the compare sees a soft reset, and the
 * bookkeeping writes phase = 5 over it right after - and at its exit the
 * movie byte is set for the main loop's compare, which the game itself
 * clears on the skip path. Off by default: with the option off the wrap
 * reads and writes nothing and only passes through, and the boot plays as
 * on the DS.
 *
 * Unverified on a real ROM here (this environment holds none): the sites,
 * the ctx offsets and the semantics above are DQ9Recompiled's documented
 * reverse engineering, cross-read against this fork's own symbol map
 * (config/usa: main at 0x02000C9C, func_ov020_0218b710 at 0x0218B710) and
 * region table - so the option ships experimental, hidden until switched
 * on, its REVIEW.md row carrying the unblock (the GPC2 precedent).
 * Deterministic: it only steers branches the game itself takes on every
 * soft reset. */
#include "nds.h"

#include "skip_intros.h"

/* the main loop's context (the game's own data; the same address in both
 * regions - the European insert moves code only, above these bytes) */
#define CTX_BOOT_PHASE 0x020FB344u /* ctx+0x7F6C: 0 = cold boot, else a soft reset */
#define CTX_SKIP_MOVIE 0x020FB4AAu /* ctx+0x7F72: set = the opening movie is skipped (the game clears it) */

static int g_skip_intros;

void skip_intros_set(int on) { g_skip_intros = on != 0; }
int skip_intros_enabled(void) { return g_skip_intros; }

/* func_ov020_0218b710 (ov020 0x0218B710, wrap.txt): overlay 20's boot
 * sequence. Only the recompiled game calls here through wrap.txt, so the
 * option is live exactly where the boot runs. */
void wrap_skip_intros_orig(Cpu* c);
void wrap_skip_intros(Cpu* c) {
    if (g_skip_intros && mem_read8(CTX_BOOT_PHASE) == 0)
        mem_write8(CTX_BOOT_PHASE, 1);  /* the logos' compare (ov020 0x0218BF38) sees a soft reset's phase */
    wrap_skip_intros_orig(c);
    if (g_skip_intros)
        mem_write8(CTX_SKIP_MOVIE, 1);  /* the movie's compare (main 0x02000FD8) sees it set; the game clears it */
}
