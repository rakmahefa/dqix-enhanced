/* UI size (Graphics > UI size, settings.ini's ui_size, off by default =
 * scale with window, experimental): the game's 3D message window - the
 * dialogue in the field and in battle, the choice lists - drawn at a
 * fixed size, as big as on a screen this many times the DS's, instead of
 * stretching with the window, so a big window shows more of the scene
 * around it. The port plan's M6, after DQ9Recompiled's text box size
 * (src/hooks/text_box_size.cpp; birabittoh, MIT).
 *
 * Their port scales about the screen centre (DS x 128, y 96) so the
 * layout between the windows stays as on the DS, and their runner
 * halves are two: the 3D message window, wrapped where it is called, and
 * the 2D windows (the message manager's 2D mode, the camp menu), scaled
 * by the presenter itself. This fork ships the 3D half on its own
 * seams - the two wrapped callees are function entries here (their
 * mid-call-site hooks are this fork's wrap entries):
 *
 *   func_02066cf0 (main 0x02066cf0, their 0x02066D00, +0x10 European;
 *   two callers in this fork's map: the message manager's draw
 *   func_020444e0 - called by the field, battles and ov019 - and
 *   func_020439b0): the 3D message window, every piece of it relative
 *   to the position matrix current at the call. The wrap pushes the
 *   matrix, multiplies the centre-anchored scale into it, calls the
 *   window, and pops - the same GX commands (the push, the translate,
 *   the scale, the pop) the game itself sends around each piece, at
 *   most eight commands a window.
 *
 *   func_0205c96c (main 0x0205c96c, their 0x0205C97C; four callers in
 *   the map: the message window's own choice-list thunk func_02044530,
 *   and the standalone lists ov013/ov017/ov020 - their documented call
 *   sites, all four in this fork's map): the choice windows. Nested
 *   inside the message window (the thunk, called from within
 *   func_02066cf0) the depth counter lets only the outermost scale -
 *   their nested-pair rule - and a nested wrap that scales nothing and
 *   sends nothing is exactly their inner push/pop pair with the scale
 *   left out, one transform fewer on the same geometry.
 *
 * The scale never goes below 1 / the 3D resolution (their sharpness
 * rule): the window's glyphs are the game's own textures, and below that
 * a glyph's texels would cover less than a raster pixel each and the
 * text would fall apart - the arbitration against this fork's Enhanced
 * resolution and its HD text. Classic (the resolution 1) keeps the DS's
 * own size exactly, and so does anything outside the game proper: the
 * title (its prompts use the 3D window too) and the boot, the full-
 * screen pages (their own wallpaper would shrink alone, and Stella's 3D
 * speech box would leave her behind - their reasons, carried).
 *
 * Their 2D half is deliberately not ported - the M6 arbitration (docs/
 * PORTS.md): this fork's HD text redraws the 2D windows' letters at the
 * composed size (runtime/text_hd.c draws each glyph again in the GL
 * letter pass), so scaling those BG layers about the centre would leave
 * the HD letters misplaced, and this fork's widescreen layouts already
 * answer "more of the scene around the windows" their own way (the
 * game's windows move right, clear of the map) - the window question is
 * the layouts' own, as the camera wave already recorded. Their Auto
 * (follow the window) is struck for the same reason; their stylus-arrow
 * and dead-zone satellites sit on mid-function sites this fork's wraps
 * cannot reach, and the arrow is this fork's own g_gx_hide tag's.
 *
 * The touch follows the drawn window: a 3D choice list (Yes/No in the
 * field's message window) is hit-tested by the game at its unscaled
 * pixel positions, so a tap where the shrunk list is drawn must be
 * mapped back, p -> a + (p - a) / k, before it reaches the game - their
 * Dq9InteractPromptTouch rule, applied here at the fork's own touch
 * feed (frontend_sdl.c publishes the mouse press, runtime/input.c
 * converts; the wrap publishes the state, the feed maps through it).
 * Only while a 3D choice window is shown and no 2D window is up (the
 * 2D windows are not scaled, so their touches read 1:1); the D-pad and
 * A choose the entries too, unmapped, as on the DS.
 *
 * Off by default (and at "scale with window", and in Classic, and
 * outside the game proper): the wraps send nothing at all to the GX
 * FIFO and only pass through - the picture is the DS's own, and the
 * corpus case asserts it (ui_size_closed). Deterministic: one wrap
 * multiplies a matrix the game itself consumes, in one pass, only while
 * on.
 *
 * Unverified on a real ROM here (the GPC2 rule): the two entries and
 * their callers are this fork's own map; the pixel-space pass, the
 * centre anchoring and the choice-list flags (list+0x233, +0x232) are
 * DQ9Recompiled's documented reverse engineering. Experimental while it
 * is. */
#include "nds.h"

#include "text_box.h"

#define K_ONE 0x1000              /* fx32 1.0 */
#define K_ANCHOR_X 128            /* the screen centre, DS pixels */
#define K_ANCHOR_Y 96

/* GX matrix ports (the game's own writes go through the same FIFO) */
#define GX_MTX_PUSH 0x04000444u
#define GX_MTX_POP 0x04000448u
#define GX_MTX_SCALE 0x0400046Cu
#define GX_MTX_TRANS 0x04000470u

/* the scene, from the guest's own state (their dq9_scene.h, translated;
 * the same tests runtime/camera_zoom.c and fast_forward.c carry - each
 * file its own copy, one port each, no shared surface) */
#define CTX 0x020F33D8u
#define OVERLAY_BANK 0x01FFD348u  /* the overlay loader's slot table (ITCM) */
#define OVERLAY_SLOTS 0x01FFD364u
#define DISPCNT_A 0x04000000u
#define BG0CNT_A 0x04000008u
#define BG1CNT_A 0x0400000Au
#define BG2CNT_A 0x0400000Cu
#define BG3CNT_A 0x0400000Eu
#define BLDCNT_A 0x04000050u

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

/* the boot and title screens (mode 6), and the title's fade-out that
 * keeps running after Continue: overlay 4 still in its slot while the
 * scene overlay 23 holds slot 3. Remembered between calls, as theirs. */
static int title_screen(void) {
    static int title_overlay;
    const int overlay = loaded_overlay(0) == 4;
    if (mem_read8(CTX + 4) == 6) { title_overlay = overlay; return 1; }
    if (!overlay || loaded_overlay(3) != 23) { title_overlay = 0; return 0; }
    return title_overlay;
}

/* the full-screen pages, left as on the DS (their dq9_scene.h tests:
 * the pages keep their overlays loaded after they close, so the BG
 * registers tell them apart) */
static int records_page(void) {
    if (loaded_overlay(0) == 4) {
        const uint16_t bg1 = mem_read16(BG1CNT_A), bg2 = mem_read16(BG2CNT_A);
        if ((bg1 == 0x1C08 && bg2 == 0x1D09) || (bg1 == 0x0E00 && bg2 == 0x0F01))
            return 1;                                /* the Item List, the Accolades */
    }
    const int menu = loaded_overlay(1);
    if (menu != 8 && menu != 14) return 0;
    const uint16_t bg1 = mem_read16(BG1CNT_A);
    if (menu == 8 && bg1 == 0x1D00 && loaded_overlay(0) == 6) return 1;   /* the Alchenomicon */
    {
        const int base = (bg1 >> 8) & 0x1F;
        if (base != 30 && base != 31) return 0;
        const uint16_t blend = mem_read16(BLDCNT_A);
        return blend == 0x0241 || blend == 0x00D7;   /* the records, the accolade popup */
    }
}

static int character_page(void) {
    const uint16_t bg1 = mem_read16(BG1CNT_A);
    if (bg1 == 0x1D00) return loaded_overlay(0) == 4;          /* the Attributes page */
    if (bg1 != 0x1D03) return 0;
    return loaded_overlay(0) == 5 || loaded_overlay(1) == 9;  /* equipment, character creation */
}

static int inn_page(void) {
    const uint16_t bg1 = mem_read16(BG1CNT_A);
    if (bg1 == 0x1D00) return loaded_overlay(0) == 6;          /* the Krak Pot */
    if (bg1 == 0x1D01 && mem_read16(BG0CNT_A) == 0 && mem_read16(BG2CNT_A) == 0x1E02)
        return loaded_overlay(0) == 6;                        /* its try-your-luck screen */
    if (bg1 == 0x0F01) return mem_read16(BG0CNT_A) == 0;      /* canvass for guests */
    {
        const uint16_t bg3 = mem_read16(BG3CNT_A);
        return (bg1 == 0x0D09 && bg3 == 0x0F03) || (bg1 == 0x0D08 && bg3 == 0x0F02);  /* the guestbook */
    }
}

static int treasure_map_page(void) {
    return mem_read16(BG1CNT_A) == 0x1D01 &&
           mem_read16(BG2CNT_A) == 0x1E02 &&
           mem_read16(BG0CNT_A) == 0 &&
           loaded_overlay(0) == 4;
}

static int full_screen_page(void) {
    return records_page() || character_page() || inn_page() || treasure_map_page();
}

/* ---- the option's state ---------------------------------------------------- */

static int g_tb_multiple;        /* 0 = scale with window, 2, 3 or 4 */
static int g_tb_points;          /* the main screen's height in window points */
static int g_tb_render;          /* the Enhanced 3D resolution (Classic: 1) */

/* the choice touch state, published for the frontend's touch feed:
 * mapped back only while a 3D choice window is shown and no 2D window
 * is up (the 2D windows are not scaled, their touches read 1:1). */
static volatile int g_tb_touch_on;
static volatile int g_tb_touch_k = K_ONE;

void text_box_size_set(int multiple) {
    g_tb_multiple = (multiple == 2 || multiple == 3 || multiple == 4) ? multiple : 0;
    g_tb_touch_on = 0;
}
int text_box_size(void) { return g_tb_multiple; }

void text_box_set_frame(int display_points, int render_scale) {
    g_tb_points = display_points > 0 ? display_points : 0;
    g_tb_render = render_scale > 0 ? render_scale : 1;
}

/* what the frontend's touch feed maps through (text_box.h) */
void text_box_choice_touch(int* on, int* k) {
    *on = g_tb_touch_on;
    *k = g_tb_touch_k;
}

/* the scale this frame: fx32, K_ONE = unchanged */
static int32_t text_box_scale(void) {
    if (g_tb_multiple <= 0 || g_tb_render <= 1) return K_ONE;   /* Classic: the DS's own */
    if (!game_mode_running() || title_screen() || full_screen_page()) return K_ONE;
    if (g_tb_points <= 192 * g_tb_multiple) return K_ONE;      /* small window: as on the DS */
    /* k = 192 * n / points, rounded, never above 1 */
    const int64_t num = (int64_t)192 * g_tb_multiple * K_ONE;
    int32_t k = (int32_t)((num + g_tb_points / 2) / g_tb_points);
    /* their sharpness rule: never below 1 / the 3D resolution, so a
     * glyph's texels still cover at least a raster pixel each */
    const int32_t sharp = (K_ONE + g_tb_render - 1) / g_tb_render;
    if (k < sharp) k = sharp;
    return k < K_ONE ? k : K_ONE;
}

/* p' = a + k (p - a): translate by a (1 - k), then scale by k - the
 * game's own GX commands, through the same FIFO the game uses. */
static void scale_about_centre(int32_t k) {
    mem_write32(GX_MTX_PUSH, 0);
    mem_write32(GX_MTX_TRANS, (uint32_t)(K_ANCHOR_X * (K_ONE - k)));
    mem_write32(GX_MTX_TRANS, (uint32_t)(K_ANCHOR_Y * (K_ONE - k)));
    mem_write32(GX_MTX_TRANS, 0);
    mem_write32(GX_MTX_SCALE, (uint32_t)k);
    mem_write32(GX_MTX_SCALE, (uint32_t)k);
    mem_write32(GX_MTX_SCALE, K_ONE);
}

static void scale_pop(void) { mem_write32(GX_MTX_POP, 1); }

/* how many window draws are open (the nesting: the message window's own
 * choice list, through the thunk, is inside the message window's draw) */
static int g_tb_depth;

/* func_02066cf0 (main, wrap.txt): the 3D message window's draw. */
void wrap_text_box_window(Cpu* c);
void wrap_text_box_window_orig(Cpu* c);
void wrap_text_box_window(Cpu* c) {
    const int nested = g_tb_depth++ > 0;
    const int32_t k = nested ? K_ONE : text_box_scale();
    if (!nested && k < K_ONE) scale_about_centre(k);
    wrap_text_box_window_orig(c);
    if (!nested && k < K_ONE) scale_pop();
    g_tb_depth--;
}

/* func_0205c96c (main, wrap.txt): a choice window's draw (r0 = the
 * list). Also publishes the touch mapping state: while a list is shown
 * (list+0x233 and +0x232, the draw's own test) and no 2D window is up
 * (engine A's DISPCNT, BG2 or BG3 on), a tap must land where it is
 * drawn, through the window's own scale. */
void wrap_text_box_choice(Cpu* c);
void wrap_text_box_choice_orig(Cpu* c);
void wrap_text_box_choice(Cpu* c) {
    const int nested = g_tb_depth++ > 0;
    const int32_t k = nested ? K_ONE : text_box_scale();
    if (!nested) {
        const uint32_t list = c->r[0];
        int shown = 0;
        if (list >= 0x02000000u && list + 0x234u <= 0x02400000u)
            shown = mem_read8(list + 0x233u) != 0 && mem_read8(list + 0x232u) != 0;
        const int window2d = (mem_read32(DISPCNT_A) & 0x0C00u) != 0;
        g_tb_touch_k = k;
        g_tb_touch_on = k < K_ONE && shown && !window2d;
    }
    if (!nested && k < K_ONE) scale_about_centre(k);
    wrap_text_box_choice_orig(c);
    if (!nested && k < K_ONE) scale_pop();
    g_tb_depth--;
}
