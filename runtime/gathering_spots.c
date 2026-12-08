/* Keep gathering spots (Game > Keep gathering spots, settings.ini's
 * gathering_spots, off by default): a Continue no longer empties the
 * gathering spots that still hold items - they stay as the save kept
 * them, as after a quick save. The port plan's M2, after
 * DQ9Recompiled's gathering spots (src/hooks/gathering_spots.cpp and
 * its site in config/hooks/dq9_arm9.toml; birabittoh, MIT).
 *
 * When the field starts without a quick save to resume (the field start
 * func_0208ea10), it calls func_0208ec04, which empties every spot that
 * still has items and restarts its countdown at a tenth of the normal
 * wait - so a church save loses the unpicked materials. Their hook
 * jumps past that call; here the callee itself is wrapped, and the
 * proof is on the caller set, not on the address: func_0208ec04 has
 * exactly one caller in the whole map - the field start's call at
 * 0x0208EA5C (USA; 0x0208EA6C in the European ROM, +0x10, exactly where
 * their site sits) - so skipping the callee when the option is on is
 * that same jump.
 *
 * Off by default: with the option off the wrap only passes through, and
 * a Continue empties the spots as on the DS. Unverified on a real ROM
 * here (the GPC2 rule): the call graph is this fork's own map; the
 * behaviour is theirs. Experimental while it is. Deterministic: it
 * skips one call the game itself makes. */
#include "nds.h"

#include "gathering_spots.h"

static int g_gathering_spots;

void gathering_spots_set(int on) { g_gathering_spots = on != 0; }
int gathering_spots_enabled(void) { return g_gathering_spots; }

/* func_0208ec04 (main, wrap.txt): empties every spot that still has
 * items and restarts its countdown. Sole caller: the field start after
 * a Continue (func_0208ea10, call at 0x0208EA5C). */
void wrap_gathering_spots_orig(Cpu* c);
void wrap_gathering_spots(Cpu* c) {
    if (!g_gathering_spots) wrap_gathering_spots_orig(c);
}
