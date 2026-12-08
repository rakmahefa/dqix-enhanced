/* 60 FPS (Game > 60 FPS, settings.ini's fps60, off by default): the game
 * draws on every VBlank instead of every second one, twice as smooth, the
 * game itself running at its own speed. The port plan's M5, after
 * DQ9Recompiled's 60 FPS mode, Accurate (src/hooks/frame_rate.cpp;
 * birabittoh, MIT) - re-implemented against this fork's own frame loop,
 * not ndsrecomp's, which makes it simpler than theirs: their runner is
 * cycle-based, so a pass that fits in one VBlank needs the ARM9
 * overclocked to 2x, the cartridge 16x and longer scheduler event
 * windows to hold 60; this fork's guest time is frame-locked
 * (io.c: time_cycles derives from the frame and the line, not the host),
 * so a pass per VBlank is 16.7 ms of the game's own time by construction
 * - the game times itself from the pass (0x02010160's milliseconds), and
 * its 250 readers see a right-speed game at 60 just as they did at 30
 * and at 20. No clock, no card, no scheduler change; only the guest's
 * own wait is lifted.
 *
 * The game's main loop (ov17 0218B710, the field, towns and battles) ends
 * each pass with
 *
 *     while (r9 < 2 - ctx->vblanks) OS_WaitVBlankIntr();
 *     G3_SwapBuffers(); OS_WaitVBlankIntr();
 *
 * where ctx (0x020F33D8) + 0x3C8 counts the VBlanks since the last pass,
 * each VBlank adding one through the handler at main 0x02012BD8 (their
 * 0x02012BE8, +0x10 for the European ROM). A pass that took less than a
 * VBlank so waits for a second one: 30 images a second. Their hook
 * lowers the bound (the 2 becomes 1) mid-function; a wrap cannot reach
 * it, so this fork counts faster instead: the wrap on the handler adds
 * one more to ctx+0x3C8, and the loop reads 2 after the first VBlank -
 * the extra wait is skipped, the bound arithmetic landing exactly where
 * theirs does (a pass of k VBlanks reads 2k, and 2 - 2k <= 0 never
 * waits, as their 1 - k never does). The final unconditional wait paces
 * the loop to the VBlank as before, and the pass-time manager sees one
 * guest frame per pass: 16.7 ms, the right speed. The count the title
 * and the boot accumulate is never read by their loops, and the first
 * field pass sees a count past any bound either way, exactly as without
 * the option: nothing outside the field, towns and battles changes.
 *
 * The battle's slow motion (a reflected spell, Bounce, Mirror Armour):
 * ov000 0x02160620 works the real time out as
 * (int)((float)ctx[0x3B4] / (scale / 4096.0f)), where ctx+0x3B4 is the
 * pass's milliseconds times the scale, already cut to an integer. At 30
 * images a second that is (int)(33 * 0.05) = 1; at 60 it is (int)(16 *
 * 0.05) = 0, and the slow motion never runs out - the battle stays
 * frozen. Their hook, placed right after the float-to-int call
 * (returning to ov000 0x02160A10, an overlay address, so the same in
 * both regions), gives the pass's real milliseconds (ctx+0x3B8)
 * instead; this fork wraps the float-to-int itself (_ffix, main
 * 0x0200C5FC, below the European insert, so the same in both regions)
 * and, gated on that one return address, with r4 = ctx live at the call,
 * writes the real milliseconds into the result after it.
 *
 * Their remaining half is deliberately not ported, recorded in
 * docs/PORTS.md's M5 strike: the Fast mode (their gpu3d_interp shows the
 * halfway image on each free frame) is their renderer's interpolation, a
 * change to this fork's gpu3d.c/gl_render.c - upstream files - not a
 * port; the Enhanced mode answers smoothness by resolution instead. The
 * 2D message window's half-rate (their Dq9TextWindowHalfRate skips the
 * window's redraw on every other pass) sits on mid-function branches
 * (main 0x020439DC / 0x02043C2C) no wrap can take, the same blocker
 * class as the camera clamps: at 60 the window is redrawn on every pass,
 * about twice the original's work per second while a dialogue prints,
 * carried by the host - their measurement was ~2 ms a frame on an i7.
 *
 * Off by default: with the option off the two wraps read and write
 * nothing and only pass through. Deterministic: one wrap adds one word
 * the game itself consumes; the other replaces a result the game itself
 * computed, only at one call site, only while on.
 *
 * Unverified on a real ROM here (the GPC2 rule): the seams are this
 * fork's own map (the handler, the libgcc float-to-int), the loop shape
 * and the offsets are DQ9Recompiled's documented reverse engineering.
 * Experimental while it is. */
#include "nds.h"

#include "frame_rate.h"

#define CTX 0x020F33D8u          /* the main loop's context */
#define PASS_VBLANKS 0x3C8u      /* +: VBlanks since the last pass */
#define PASS_MS 0x3B8u           /* +: the milliseconds the last pass took */

/* the float-to-int call's return address inside the battle slow-motion
 * step (func_ov000_02160620), their documented site 0x02160A10 - an
 * overlay address, the same in both regions */
#define SLOW_MOTION_FFIX_RET 0x02160A10u

static int g_fps60;

void fps60_set(int on) { g_fps60 = on != 0; }
int fps60_enabled(void) { return g_fps60; }

/* func_02012bd8 (main, wrap.txt): the VBlank IRQ handler. The game's own
 * count is one per VBlank; with the option on the wrap makes it two, so
 * the main loop's "wait for the second one" is satisfied by the first. */
void wrap_fps60_vblank_orig(Cpu* c);
void wrap_fps60_vblank(Cpu* c) {
    wrap_fps60_vblank_orig(c);
    if (g_fps60)
        mem_write32(CTX + PASS_VBLANKS, mem_read32(CTX + PASS_VBLANKS) + 1);
}

/* _ffix (main 0x0200c5fc, wrap.txt): float to int, called from all over
 * the game. At the battle slow-motion step's one call - the return
 * address names it - the scaled milliseconds come to 0 at 60 FPS and the
 * slow motion would never end; the pass's real milliseconds (ctx+0x3B8,
 * r4 = ctx live at the call) are the answer instead. Every other caller
 * passes through, and so does everything while the option is off. */
void wrap_fps60_ffix_orig(Cpu* c);
void wrap_fps60_ffix(Cpu* c) {
    wrap_fps60_ffix_orig(c);
    if (g_fps60 && c->r[14] == SLOW_MOTION_FFIX_RET)
        c->r[0] = mem_read32(c->r[4] + PASS_MS);
}
