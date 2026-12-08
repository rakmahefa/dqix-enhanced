/* Fast forward speed (Game > Fast forward speed, settings.ini's
 * fast_forward_speed, default 0 = no limit): the most the fast forward
 * (Tab, Game > Fast forward) speeds the game up in 3D scenes - the field,
 * towns, dungeons and battles - in times real time. Menus, 2D screens and
 * movies stay uncapped. The port plan's M5, after DQ9Recompiled's fast
 * forward settings (src/hooks/fast_forward.cpp; birabittoh, MIT).
 *
 * Their runner caps by shaping the queries the frontend makes; this fork
 * owns the frame loop, so the cap is the pacing itself: frontend_sdl.c
 * waits out one frame period over the cap instead of not waiting at all
 * (the uncapped Max, the default, is byte for byte the old pacing). The
 * scene the cap applies in is theirs (battle, or the game proper with the
 * field loaded), sampled once per VBlank on the guest's own thread - the
 * frontend thread must not read the overlay loader's slot table, which
 * turns to 0 there on some frames (their dq9_scene.h, the same warning)
 * - by a wrap on the game's own VBlank handler (func_02012bd8, main,
 * wrap.txt ff_pace), the same handler their 60 FPS comment names. The
 * sampled flag is one frame ahead of the pacing decision, which is a
 * frame the cap does not care about.
 *
 * With no cap set (the default) the wrap reads nothing at all, and the
 * pacing takes its old branch exactly. The carried backlog row "faster
 * battles" (M4.3) closes here: a cap of x2/x3/x4 holds through a battle's
 * turns, the slow enemy turn animations run at the cap, the menus around
 * them uncapped. */
#include "nds.h"

#include "fast_forward.h"

/* the scene, from the guest's own state (their dq9_scene.h, translated;
 * the same tests runtime/camera_zoom.c carries - both files keep their
 * own copy, one port each, no shared surface) */
#define CTX          0x020F33D8u /* the main loop's context */
#define OVERLAY_BANK 0x01FFD348u /* the overlay loader's slot table (ITCM) */
#define OVERLAY_SLOTS 0x01FFD364u

static int loaded_overlay(int slot) {
    const uint32_t bank = mem_read32(OVERLAY_BANK);
    return (int8_t)mem_read8(OVERLAY_SLOTS + 6 * bank + slot);
}

static int game_mode_running(void) {
    switch (mem_read8(CTX + 4)) {
    case 0: case 4: case 5: case 9: return 1;
    case 2: return mem_read8(CTX + 25556) != 0;
    default: return 0;
    }
}

static int in_battle(void) {
    return (mem_read16(0x04000304u) & 0x8000u) != 0;   /* POWCNT1: engine A on the top LCD */
}

static int field_loaded(void) { return loaded_overlay(2) == 17; }

/* ---- the cap's state ------------------------------------------------------ */

static int g_ff_speed;   /* 0 = no limit, 2, 3 or 4 */
static int g_ff_3d;      /* the sampled scene: a 3D scene this frame */

void fast_forward_speed_set(int speed) {
    g_ff_speed = (speed == 2 || speed == 3 || speed == 4) ? speed : 0;
}
int fast_forward_speed(void) { return g_ff_speed; }

/* what the pacing holds to this frame: 0 = uncapped, else the speed */
int fast_forward_cap(void) {
    return (g_ff_speed > 1 && g_ff_3d) ? g_ff_speed : 0;
}

/* func_02012bd8 (main, wrap.txt): the game's VBlank IRQ handler, which
 * runs once per VBlank on the guest's own thread - the safe place to
 * sample the scene. Nothing is read unless a cap is set: the default
 * costs nothing. */
void wrap_ff_pace_orig(Cpu* c);
void wrap_ff_pace(Cpu* c) {
    wrap_ff_pace_orig(c);
    if (g_ff_speed > 1)
        g_ff_3d = in_battle() || (game_mode_running() && field_loaded());
}
