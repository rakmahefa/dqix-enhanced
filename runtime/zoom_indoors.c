/* Zoom indoors (Game > Zoom indoors, settings.ini's zoom_indoors, off by
 * default): Zoom and the chimaera wing take the party to the chosen
 * place from under a roof too, instead of the party banging its head on
 * the ceiling. Places where the game does not let them work at all
 * stay as they are. The port plan's M3, after DQ9Recompiled's zoom
 * indoors (src/hooks/zoom_indoors.cpp and its site in config/hooks/
 * dq9_arm9_ov002.toml; birabittoh, MIT).
 *
 * Their hook makes the Zoom destination chooser's own compare see 2
 * (outdoors) instead of 1 (under a roof), mid-function at ov002
 * 0x02165CDC. A wrap cannot reach a register mid-function, but the two
 * branches do different things with the very same call: the outdoor
 * path starts the flight at ov017 0x021ACD30 with its fourth argument 0,
 * the under-a-roof path the same call with 1 - the flag that sets the
 * flight's "ceiling" byte, so the party rises, drops back and the
 * message shows. Both call sites are in this fork's own relocs
 * (0x02165F24 and 0x02165FE4, both inside the chooser
 * func_ov002_02165b44; the return address 0x02165FE8 is the under-a-roof
 * one), so the wrap turns the flag off at that call only: the game's
 * own outdoor warp, the game's own code. The chooser's other caller of
 * the flight starter (0x0215853C, a different menu) and the main-module
 * one (0x0209360C) pass through untouched, and so does every call that
 * does not carry the flag.
 *
 * Off by default: with the option off the wrap only passes through, and
 * a roof still blocks Zoom as on the DS. Unverified on a real ROM here
 * (the GPC2 rule): the call sites are proven in this fork's own relocs,
 * the argument's meaning is DQ9Recompiled's documented reverse
 * engineering. Experimental while it is. Deterministic: it clears one
 * argument of one call the game itself makes with 0. */
#include "nds.h"

#include "zoom_indoors.h"

#define UNDER_ROOF_CALL 0x02165FE8u   /* ov002: the chooser's call with the ceiling flag */

static int g_zoom_indoors;

void zoom_indoors_set(int on) { g_zoom_indoors = on != 0; }
int zoom_indoors_enabled(void) { return g_zoom_indoors; }

/* func_ov017_021acd30 (ov017, wrap.txt): starts the Zoom flight. The
 * fourth argument is the ceiling flag of the under-a-roof branch. */
void wrap_zoom_indoors_orig(Cpu* c);
void wrap_zoom_indoors(Cpu* c) {
    if (g_zoom_indoors && c->r[3] == 1 && c->r[14] == UNDER_ROOF_CALL)
        c->r[3] = 0;                  /* the outdoor branch's own call */
    wrap_zoom_indoors_orig(c);
}
