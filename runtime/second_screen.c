/* 2nd-screen overlay (Graphics > Battle HUD: the game's own records,
 * settings.ini's battle_hud_exact, off by default, experimental): in
 * battle the widescreen HUD - the party's panels and the commands drawn
 * over the 3D (frontend_sdl.c hud_update, the layouts' own pieces) - is
 * read from the game's own records instead of found in the picture. The
 * port plan's M6, after DQ9Recompiled's screen layouts
 * (src/hooks/screen_layouts.cpp; birabittoh, MIT).
 *
 * The arbitration this port ships under (the wave's question was "do
 * the display ports add to the Enhanced mode instead of forking it?"):
 * their port draws the second screen over the main one - the map in the
 * field, the commands in battle, see-through, from a corner - and this
 * fork already has that in its own layouts: Basic Widescreen's small
 * screen (K/I/O: the corner, the size, the opacity), the battle HUD
 * pieces, the stacked/beside layouts the scenes keep. Their layout half
 * is not ported; what their port has that this fork lacks is the exact
 * data: their ReadBattleHud reads the battle's own panel manager
 * (ctrl+14176: the panels' order on screen at +108, four 1096-byte
 * records at +2392 - the party member at +76, the pixel x/y at +68/+72,
 * the tall flag bit 2 at +36 - and seven 224-byte windows at +644,
 * their w/h/x/y at +168..+174 in tiles, open bit 0 at +197), where this
 * fork's hud_update finds the panels by their colours in the composed
 * picture (0x515151 lines, 0xFBFBFB frames, the master brightness
 * followed) - heuristics that flicker across a fade and guess at a
 * party of one. The port is that read, published for hud_update to
 * prefer while the option is on; the picture analysis stays the
 * fallback, and everything else about the overlay stays the layouts'
 * own.
 *
 * Where the read runs: their SampleScreenLayout samples at
 * G3_SwapBuffers because the overlay loader's slots are consistent
 * there and must not be read from the frontend thread (their dq9_scene.h
 * warning; this fork learned the same for fast forward's scene, M5). So
 * the wrap sits on the swap itself (main 0x020d86d0, their 0x020D86E0,
 * +0x10 for the European ROM; seven callers in this fork's map, every
 * presented frame of every mode) and reads once per swap on the guest's
 * own thread, in battle only. The state is published through a
 * double-buffered pointer flip (the frontend reads it while the guest
 * runs on): the writer fills the inactive copy and flips, the reader
 * always has a whole snapshot.
 *
 * Off by default: with the option off the wrap reads nothing at all and
 * only passes through - the HUD is the picture analysis exactly as
 * before (the identity). On, it reads (never writes) guest state once
 * per swap: the mode word, POWCNT1, and - in battle - the panel
 * manager's chain; any pointer outside main RAM fails closed to
 * "invalid", the HUD falls back to the picture for that frame.
 *
 * Unverified on a real ROM here (the GPC2 rule): the swap entry and its
 * seven callers are this fork's own map; the chain's offsets and record
 * layout are DQ9Recompiled's documented reverse engineering.
 * Experimental while it is. */
#include "nds.h"

#include "second_screen.h"

#define CTX 0x020F33D8u            /* the main loop's context */
#define BATTLE_OBJECT 0x3718u      /* ctx +: the battle object */
#define PANEL_CTRL 1708u           /* battle +: the panels' controller */
#define PANEL_MANAGER 14176u       /* ctrl +: the panel manager */
#define PANEL_ORDER 108u           /* manager +: s8[4], the order on screen */
#define PANEL_RECORDS 2392u        /* manager +: four 1096-byte records */
#define PANEL_RECORD 1096u
#define PANEL_X 68u                 /* record +: s32, pixels */
#define PANEL_Y 72u
#define PANEL_MEMBER 76u           /* record +: s32, -1: no panel */
#define PANEL_FLAGS 36u            /* record +: bit 2 the tall panel */
#define PANEL_WINDOWS 644u         /* manager +: seven 224-byte windows */
#define WINDOW 224u
#define WINDOW_WH 168u             /* window +: s16 w, h, x, y - tiles */
#define WINDOW_XY 172u
#define WINDOW_OPEN 197u           /* window +: bit 0 open */
#define RESULTS_MAX_X 64u          /* the results windows start left of this */

static int g_ss_exact;

void second_screen_exact_set(int on) { g_ss_exact = on != 0; }
int second_screen_exact_enabled(void) { return g_ss_exact; }

/* the published snapshot, double-buffered: hud_update reads through
 * second_screen_hud() while the guest thread may be filling the other
 * copy, so neither ever touches the other's memory. */
static SecondScreenHud g_ss[2];
static volatile int g_ss_which;

const SecondScreenHud* second_screen_hud(void) {
    return &g_ss[g_ss_which];
}

static int in_main_ram(uint32_t a, uint32_t size) {
    return a >= 0x02000000u && size <= 0x02400000u && a <= 0x02400000u - size;
}

static int in_battle(void) {
    return (mem_read16(0x04000304u) & 0x8000u) != 0;   /* POWCNT1: engine A on the top LCD */
}

/* their ReadBattleHud, translated: the panels' records and the open
 * windows, everything bounds-checked (a battle mid-setup, or another
 * game version, fails closed to invalid). */
static void read_hud(SecondScreenHud* hud) {
    const uint32_t game = mem_read32(CTX);
    if (!in_main_ram(game, 0x3720u)) return;
    const uint32_t battle = mem_read32(game + BATTLE_OBJECT);
    if (!in_main_ram(battle, PANEL_CTRL + 4)) return;
    const uint32_t ctrl = mem_read32(battle + PANEL_CTRL);
    if (!in_main_ram(ctrl, PANEL_MANAGER + PANEL_RECORDS + 4 * PANEL_RECORD)) return;
    const uint32_t m = ctrl + PANEL_MANAGER;
    for (uint32_t i = 0; i < 4; i++) {
        const int index = (int8_t)mem_read8(m + PANEL_ORDER + i);
        if (index < 0 || index > 3) continue;
        const uint32_t record = m + PANEL_RECORDS + (uint32_t)index * PANEL_RECORD;
        const int32_t member = (int32_t)mem_read32(record + PANEL_MEMBER);
        if (member < 0 || member > 3) continue;
        const int32_t x = (int32_t)mem_read32(record + PANEL_X);
        const int32_t y = (int32_t)mem_read32(record + PANEL_Y);
        const int tall = (mem_read8(record + PANEL_FLAGS) & 4) != 0;
        const int h = tall ? 72 : 40;
        if (x < -256 || x > 256 || y < 0 || y + h > 192) return;
        hud->panel_x[hud->panels] = (int)x;
        hud->panel_y[hud->panels] = (int)y;
        hud->panel_h[hud->panels] = h;
        hud->panel_tall[hud->panels] = tall;
        hud->panels++;
    }
    for (uint32_t i = 0; i < 7; i++) {
        const uint32_t window = m + PANEL_WINDOWS + WINDOW * i;
        if ((mem_read8(window + WINDOW_OPEN) & 1) == 0) continue;
        const int w = (int16_t)mem_read16(window + WINDOW_WH) * 8;
        const int h = (int16_t)mem_read16(window + WINDOW_WH + 2) * 8;
        const int x = (int16_t)mem_read16(window + WINDOW_XY) * 8;
        const int y = (int16_t)mem_read16(window + WINDOW_XY + 2) * 8;
        if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > 256 || y + h > 192)
            continue;
        int inside = 0;                     /* inside one panel: that panel's */
        for (int p = 0; p < hud->panels && !inside; p++)
            inside = y >= hud->panel_y[p] && y + h <= hud->panel_y[p] + hud->panel_h[p];
        if (!hud->windows) {
            hud->win_x0 = x; hud->win_y0 = y;
            hud->win_x1 = x + w; hud->win_y1 = y + h;
        } else {
            if (x < hud->win_x0) hud->win_x0 = x;
            if (y < hud->win_y0) hud->win_y0 = y;
            if (x + w > hud->win_x1) hud->win_x1 = x + w;
            if (y + h > hud->win_y1) hud->win_y1 = y + h;
        }
        hud->windows = 1;
        hud->across = hud->across || !inside;
        if (x < (int)RESULTS_MAX_X) {
            if (!hud->results) {
                hud->res_x0 = x; hud->res_y0 = y;
                hud->res_x1 = x + w; hud->res_y1 = y + h;
            } else {
                if (x < hud->res_x0) hud->res_x0 = x;
                if (y < hud->res_y0) hud->res_y0 = y;
                if (x + w > hud->res_x1) hud->res_x1 = x + w;
                if (y + h > hud->res_y1) hud->res_y1 = y + h;
            }
            hud->results = 1;
        }
    }
    hud->valid = hud->panels > 0 || hud->windows;
}

/* func_020d86d0 (main, wrap.txt second_screen): G3_SwapBuffers, called
 * once per presented frame in every mode. The sample happens at the
 * wrap's entry - the state that frame was drawn with - and publishes
 * into the inactive buffer, then flips. With the option off nothing is
 * read and the buffers stay as they were. */
void wrap_second_screen(Cpu* c);
void wrap_second_screen_orig(Cpu* c);
void wrap_second_screen(Cpu* c) {
    SecondScreenHud* hud;
    if (g_ss_exact && in_battle()) {
        const int other = g_ss_which ^ 1;
        hud = &g_ss[other];
        hud->valid = hud->panels = hud->windows = 0;
        hud->across = hud->results = 0;
        read_hud(hud);
        g_ss_which = other;              /* published: hud_update may read it */
    } else if (g_ss_exact) {
        const int other = g_ss_which ^ 1;
        g_ss[other].valid = 0;            /* no battle this frame */
        g_ss_which = other;
    }
    wrap_second_screen_orig(c);
}
