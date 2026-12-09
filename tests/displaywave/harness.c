/* tests/displaywave: the M6 ports (runtime/second_screen.c, text_box.c,
 * language.c) on their own - what each wrap reads and writes and when,
 * off versus on, the gates (the scene, the resolution floor, the
 * choice-list flags, the session-live check), and the cost of one pass.
 * The game is not here: windows of its RAM, ITCM and registers stand in
 * for the context, the overlay loader's slot table, the battle's panel
 * manager and the firmware mirror, and counting stubs for the
 * recompiled functions the wraps chain into (the real proofs on a ROM
 * machine are REVIEW.md's unblock rows). Run by tests/displaywave/run.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "second_screen.h"
#include "text_box.h"
#include "language.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* window 1: main RAM (the context, the battle's panel-manager chain);
 * window 2: ITCM (the overlay loader's slot table); window 3: the
 * registers (engine A, the BG registers, the GX matrix ports); window
 * 4: the session text's arena and slots; window 5: the boot code's
 * firmware mirror. Anything outside fails the harness, not just the
 * test. */
#define W1_BASE 0x020F0000u
#define W1_SIZE 0x20000
#define W2_BASE 0x01FFD000u
#define W2_SIZE 0x1000
#define W3_BASE 0x04000000u
#define W3_SIZE 0x1000
#define W4_BASE 0x02140000u
#define W4_SIZE 0x20000
#define W5_BASE 0x027FF000u
#define W5_SIZE 0x2000
static uint8_t g_w1[W1_SIZE], g_w2[W2_SIZE], g_w3[W3_SIZE], g_w4[W4_SIZE], g_w5[W5_SIZE];
static int g_reads, g_writes;

static uint8_t* cell(uint32_t a, int* ok) {
    if (a - W1_BASE < W1_SIZE) { *ok = 1; return g_w1 + (a - W1_BASE); }
    if (a - W2_BASE < W2_SIZE) { *ok = 1; return g_w2 + (a - W2_BASE); }
    if (a - W3_BASE < W3_SIZE) { *ok = 1; return g_w3 + (a - W3_BASE); }
    if (a - W4_BASE < W4_SIZE) { *ok = 1; return g_w4 + (a - W4_BASE); }
    if (a - W5_BASE < W5_SIZE) { *ok = 1; return g_w5 + (a - W5_BASE); }
    *ok = 0; return NULL;
}
static void put8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); *p = v; }
static void put16(uint32_t a, uint16_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 2); }
static void put32(uint32_t a, uint32_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 4); }
static uint32_t get32(uint32_t a) { uint32_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 4); return v; }
static uint16_t get16(uint32_t a) { uint16_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 2); return v; }

/* the GX matrix writes (text_box) are noted, in order, as (address,
 * value) pairs - the push, the three translates, the three scales and
 * the pop the wrap sends around the window */
static uint32_t g_gx[64];
static int g_gx_n;

uint8_t  mem_read8(uint32_t a)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? *p : 0; }
uint16_t mem_read16(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; if (!p) return 0; { uint16_t v; memcpy(&v, p, 2); return v; } }
uint32_t mem_read32(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get32(a) : 0; }
void mem_write8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) *p = v; }
void mem_write16(uint32_t a, uint16_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) memcpy(p, &v, 2); }
void mem_write32(uint32_t a, uint32_t v){
    int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++;
    if (a >= 0x04000444u && a <= 0x04000470u && g_gx_n + 2 <= (int)(sizeof g_gx / sizeof g_gx[0])) { g_gx[g_gx_n++] = a; g_gx[g_gx_n++] = v; }
    if (p) put32(a, v);
}

/* the cartridge: the game code at +12 makes rom_is_eur() */
static uint8_t g_rom_buf[64];
uint8_t* g_rom = g_rom_buf;
size_t g_rom_size = sizeof g_rom_buf;

/* the recompiled functions the wraps chain into (counting stubs). The
 * message window's own draw calls the choice-list thunk, which calls
 * the choice draw: g_tb_nested makes the stub walk that chain, so the
 * nesting is exercised for real. */
static Cpu g_cpu;
static int g_ss_calls, g_tbw_calls, g_tbc_calls, g_langswap_calls, g_langsess_calls;
static int g_tb_nested;
void wrap_text_box_choice(Cpu* c);
void wrap_second_screen_orig(Cpu* c)     { g_ss_calls++; }
void wrap_text_box_window_orig(Cpu* c)   { g_tbw_calls++; if (g_tb_nested) wrap_text_box_choice(c); }
void wrap_text_box_choice_orig(Cpu* c)   { g_tbc_calls++; }
void wrap_language_swap_orig(Cpu* c)     { g_langswap_calls++; }
void wrap_language_session_orig(Cpu* c)  { g_langsess_calls++; }

/* dispatch_call: the game's functions called by address. The real one
 * runs the recompiled function at the target - for the session text
 * loader that is wrap_language_session (the wrap chain), so the stub
 * runs it too. */
static int g_dispatches;
static uint32_t g_dispatch_target, g_dispatch_from;
void dispatch_call(Cpu* c, uint32_t target, uint32_t from) {
    g_dispatches++; g_dispatch_target = target; g_dispatch_from = from;
    if (target == 0x020E5114u || target == 0x020E5124u) wrap_language_session(c);
}

/* ---- the guest state the gates read ------------------------------------- */
#define CTX 0x020F33D8u
#define POWCNT1 0x04000304u
#define DISPCNT_A 0x04000000u

static void scene_game(void) {
    put8(CTX + 4, 0);                                   /* the game proper, mode 0 */
    put16(POWCNT1, 0x0000);                             /* engine A on the bottom LCD */
    put32(0x01FFD348u, 0); put8(0x01FFD364u + 0, 11);  /* slot 0: the area's overlay */
    put8(0x01FFD364u + 3, 0);                           /* slot 3: not the title scene */
}
static void scene_title(void) { put8(CTX + 4, 6); }
static void scene_battle(void) { put16(POWCNT1, 0x8000); }

/* the battle's panel-manager chain, DQ9Recompiled's documented layout */
#define GAME_OBJ  0x020F8000u
#define BATTLE_OBJ 0x020FA000u
#define PANEL_CTRL_OBJ 0x020FC000u
#define MGR (PANEL_CTRL_OBJ + 14176u)

static void panels_none(void) {
    put32(CTX, GAME_OBJ);
    put32(GAME_OBJ + 0x3718u, 0);                       /* no battle object */
}
static void panels_two(void) {
    put32(CTX, GAME_OBJ);
    put32(GAME_OBJ + 0x3718u, BATTLE_OBJ);
    put32(BATTLE_OBJ + 1708u, PANEL_CTRL_OBJ);
    /* the order on screen: record 0, record 1 */
    put8(MGR + 108, 0); put8(MGR + 109, 1); put8(MGR + 110, (uint8_t)-1); put8(MGR + 111, (uint8_t)-1);
    /* record 0: member 0, tall (choosing commands): x 0, y 32, h 72 */
    uint32_t rec = MGR + 2392u;
    put32(rec + 76, 0); put32(rec + 68, 0); put32(rec + 72, 32); put8(rec + 36, 4);
    /* record 1: member 1, not tall: x 0, y 112, h 40 */
    put32(rec + 1096 + 76, 1); put32(rec + 1096 + 68, 0); put32(rec + 1096 + 72, 112); put8(rec + 1096 + 36, 0);
    /* a window across the panels: window 0 open, x 24 y 8, 208x176 (tiles x8) */
    uint32_t win = MGR + 644u;
    put8(win + 197, 1);
    put16(win + 168, 26); put16(win + 170, 22); put16(win + 172, 3); put16(win + 174, 1);
}

static void reset(void) {
    memset(g_w1, 0, sizeof g_w1); memset(g_w2, 0, sizeof g_w2); memset(g_w3, 0, sizeof g_w3);
    memset(g_w4, 0, sizeof g_w4); memset(g_w5, 0, sizeof g_w5);
    g_reads = g_writes = g_gx_n = 0;
    g_ss_calls = g_tbw_calls = g_tbc_calls = g_langswap_calls = g_langsess_calls = 0;
    g_dispatches = 0; g_dispatch_target = g_dispatch_from = 0; g_tb_nested = 0;
    memset(&g_cpu, 0, sizeof g_cpu);
    scene_game();
    panels_none();
    /* the firmware mirror: English, the backlight bit as the boot leaves it */
    put16(0x027FFCE4u, 1u | 0x0400u);
    memset(g_rom_buf, 0, sizeof g_rom_buf);
    g_rom_buf[12] = 'Y'; g_rom_buf[13] = 'D'; g_rom_buf[14] = 'Q'; g_rom_buf[15] = 'E';   /* YDQE: the USA ROM */
    second_screen_exact_set(0);
    text_box_size_set(0);
    text_box_set_frame(0, 1);
    language_hot_switch_set(0);
}

static double now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

int main(void) {
    enum { N = 1000000 };

    /* ================= second_screen: the exact battle HUD read */
    /* --- off: the swap wrap reads nothing and only passes through */
    reset();
    wrap_second_screen(&g_cpu);
    CHECK(g_reads == 0 && g_ss_calls == 1);

    /* --- on, no battle: only POWCNT1 read, and the read published
     * invalid (the HUD falls back to the picture) */
    reset(); second_screen_exact_set(1);
    wrap_second_screen(&g_cpu);
    CHECK(g_reads == 1);
    CHECK(second_screen_hud()->valid == 0);

    /* --- on, in battle: the panels and the windows read exactly */
    reset(); second_screen_exact_set(1); scene_battle(); panels_two();
    wrap_second_screen(&g_cpu);
    {
        const SecondScreenHud* ss = second_screen_hud();
        CHECK(ss->valid == 1);
        CHECK(ss->panels == 2);
        CHECK(ss->panel_x[0] == 0 && ss->panel_y[0] == 32 && ss->panel_h[0] == 72 && ss->panel_tall[0] == 1);
        CHECK(ss->panel_x[1] == 0 && ss->panel_y[1] == 112 && ss->panel_h[1] == 40 && ss->panel_tall[1] == 0);
        CHECK(ss->windows == 1);
        CHECK(ss->win_x0 == 24 && ss->win_y0 == 8 && ss->win_x1 == 232 && ss->win_y1 == 184);
        CHECK(ss->across == 1);                                /* the window covers both panels */
        CHECK(ss->results == 1);                                 /* it starts left of 64 */
        CHECK(ss->res_x0 == 24 && ss->res_x1 == 232);
    }

    /* --- a bad pointer in the chain fails closed to invalid */
    reset(); second_screen_exact_set(1); scene_battle();
    put32(CTX, GAME_OBJ); put32(GAME_OBJ + 0x3718u, 0x03000000u);   /* outside main RAM */
    wrap_second_screen(&g_cpu);
    CHECK(second_screen_hud()->valid == 0);

    /* --- the publish is double-buffered: the reader's snapshot stays
     * whole while the next frame's read runs */
    reset(); second_screen_exact_set(1); scene_battle(); panels_two();
    wrap_second_screen(&g_cpu);
    {
        const SecondScreenHud* first = second_screen_hud();
        CHECK(first->valid == 1 && first->panels == 2);
        put8(MGR + 108, (uint8_t)-1); put8(MGR + 109, (uint8_t)-1);  /* no panels now */
        put8(MGR + 644 + 197, 0);                                   /* and the window closed */
        wrap_second_screen(&g_cpu);
        CHECK(first->panels == 2);                                /* the old snapshot, untouched */
        CHECK(second_screen_hud()->valid == 0);                 /* the new one: nothing there */
    }

    /* ================= text_box: the 3D windows at a fixed size */
    /* --- off: nothing sent to the GX FIFO at all */
    reset();
    wrap_text_box_window(&g_cpu);
    wrap_text_box_choice(&g_cpu);
    CHECK(g_writes == 0 && g_tbw_calls == 1 && g_tbc_calls == 1);

    /* --- Classic (the resolution gate): the DS's own, nothing sent */
    reset(); text_box_size_set(3); text_box_set_frame(1536, 1);   /* 3x, but the render is 1 */
    wrap_text_box_window(&g_cpu);
    CHECK(g_writes == 0);

    /* --- the title keeps the DS's own (the InGame gate) */
    reset(); text_box_size_set(3); text_box_set_frame(1536, 4); scene_title();
    wrap_text_box_window(&g_cpu);
    CHECK(g_writes == 0);

    /* --- the game proper, Enhanced 2x, a window 6x the DS tall: k =
     * 192*2/1152 = 1/3 of the DS, held up at the floor 1/2 (the
     * letters stay sharp) - eight GX writes: push, 3 trans, 3 scale,
     * pop, the values exact */
    reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
    wrap_text_box_window(&g_cpu);
    CHECK(g_writes == 8);
    {
        const uint32_t want[16] = { 0x04000444u, 0u,                       /* push */
                                   0x04000470u, 128 * (0x1000 - 2048),   /* trans x: 128 (1-k) */
                                   0x04000470u, 96 * (0x1000 - 2048),    /* trans y */
                                   0x04000470u, 0u,
                                   0x0400046Cu, 2048u, 0x0400046Cu, 2048u, 0x0400046Cu, 0x1000u,   /* scale k,k,1 */
                                   0x04000448u, 1u };                      /* pop */
        CHECK(g_gx_n == 16);
        for (int i = 0; i < g_gx_n; i++) CHECK(g_gx[i] == want[i]);
    }

    /* --- a window already the fixed size (or smaller): nothing sent */
    reset(); text_box_size_set(2); text_box_set_frame(384, 4); scene_game();
    wrap_text_box_window(&g_cpu);
    CHECK(g_writes == 0);

    /* --- the nested choice list (the message window's own, through
     * the thunk): only the outermost scales, the inner sends nothing */
    reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
    g_tb_nested = 1;
    wrap_text_box_window(&g_cpu);
    CHECK(g_writes == 8);                                        /* the outer window's push/scale/pop only */
    CHECK(g_tbw_calls == 1 && g_tbc_calls == 1);                 /* the inner ran, nested */

    /* --- a choice window on its own (the ov013/ov017/ov020 callers):
     * it scales itself */
    reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
    g_tb_nested = 0;
    wrap_text_box_choice(&g_cpu);
    CHECK(g_writes == 8);

    /* --- the choice's touch mapping state: published while a list is
     * shown (list+0x233, +0x232) and no 2D window is up (engine A's
     * DISPCNT, BG2 or BG3) - the scale the touch maps back through */
    reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
    {
        const uint32_t list = 0x020F4000u;
        put8(list + 0x233, 1); put8(list + 0x232, 1);
        g_cpu.r[0] = list;
        put16(DISPCNT_A, 0x0000);                                /* no 2D window up */
        wrap_text_box_choice(&g_cpu);
        int on, k; text_box_choice_touch(&on, &k);
        CHECK(on == 1 && k == 2048);
        put16(DISPCNT_A, 0x0C00);                                /* a 2D window up: no mapping */
        wrap_text_box_choice(&g_cpu);
        text_box_choice_touch(&on, &k);
        CHECK(on == 0);
        put16(DISPCNT_A, 0x0000);
        put8(list + 0x233, 0);                                   /* the list not shown */
        wrap_text_box_choice(&g_cpu);
        text_box_choice_touch(&on, &k);
        CHECK(on == 0);
    }

    /* ================= language: the hot-switch */
    /* --- off: the swap wrap reads nothing (the frontend does not even
     * call the switch), and only passes through */
    reset();
    wrap_language_swap(&g_cpu);
    CHECK(g_reads == 0 && g_langswap_calls == 1 && g_dispatches == 0);

    /* --- the switch writes the firmware mirror's language bits, the
     * rest of the flags untouched */
    reset();
    language_switch_now(3);                                      /* German */
    CHECK(get16(0x027FFCE4u) == (0x0400u | 3u));

    /* --- the reload: the field loop's swap, the tables live, the
     * wanted language differing - the loader called by address (USA
     * numbers), the caller-saved registers put back, and once only */
    reset(); language_hot_switch_set(1);
    put32(0x02153680u, 0x02150000u); put32(0x02153694u, 0x80000000u);
    put16(0x027FFCE4u, 0x0400u | 1u);                            /* the session loaded English */
    language_switch_now(3);
    g_cpu.r[14] = 0x0218C7ACu;                                   /* the field loop's swap call */
    g_cpu.r[0] = 0x11111111u; g_cpu.r[1] = 0x22222222u; g_cpu.r[2] = 0x33333333u; g_cpu.r[3] = 0x44444444u; g_cpu.r[12] = 0x55555555u;
    wrap_language_swap(&g_cpu);
    CHECK(g_dispatches == 1);
    CHECK(g_dispatch_target == 0x020E5114u && g_dispatch_from == 0x020D86D0u);
    CHECK(g_cpu.r[0] == 0x11111111u && g_cpu.r[1] == 0x22222222u && g_cpu.r[2] == 0x33333333u && g_cpu.r[3] == 0x44444444u && g_cpu.r[12] == 0x55555555u);
    CHECK(get16(0x027FFCE4u) == (0x0400u | 3u));                 /* the mirror holds the new language */
    CHECK(g_langsess_calls == 1);                                /* the loader ran (through the dispatch) */
    wrap_language_swap(&g_cpu);                                  /* its wrap recorded the new language */
    CHECK(g_dispatches == 1);                                    /* nothing more to do */

    /* --- not the field loop's swap (the boot's, the movie's): no reload */
    reset(); language_hot_switch_set(1);
    put32(0x02153680u, 0x02150000u); put32(0x02153694u, 0x80000000u);
    language_switch_now(3);
    g_cpu.r[14] = 0x0203E8FCu;                                   /* some other caller's return */
    wrap_language_swap(&g_cpu);
    CHECK(g_dispatches == 0);

    /* --- the tables not live (the title, before the field): the
     * switch waits, nothing is called */
    reset(); language_hot_switch_set(1);
    language_switch_now(3);
    g_cpu.r[14] = 0x0218C7ACu;
    wrap_language_swap(&g_cpu);
    CHECK(g_dispatches == 0);

    /* --- the European ROM: the loader is called at its EU address */
    reset(); language_hot_switch_set(1);
    g_rom_buf[15] = 'P';                                         /* YDQP */
    put16(0x027FFCE4u, 0x0400u | 1u);                            /* the session loaded English */
    wrap_language_session(&g_cpu);                               /* the boot's own load, recorded */
    put32(0x02153680u, 0x02150000u); put32(0x02153694u, 0x80000000u);
    language_switch_now(3);
    g_cpu.r[14] = 0x0218C7ACu;
    wrap_language_swap(&g_cpu);
    CHECK(g_dispatches == 1 && g_dispatch_target == 0x020E5124u);

    /* --- the option off again: a switch asked (the frontend would not
     * ask, but the state must fail safe) reloads nothing */
    reset(); language_hot_switch_set(0);
    put32(0x02153680u, 0x02150000u); put32(0x02153694u, 0x80000000u);
    put16(0x027FFCE4u, 0x0400u | 1u);
    language_switch_now(3);
    g_cpu.r[14] = 0x0218C7ACu;
    wrap_language_swap(&g_cpu);
    CHECK(g_dispatches == 0);
    CHECK(get16(0x027FFCE4u) == (0x0400u | 3u));                 /* the mirror write stands (the boot follows it) */

    /* ================= the measured cost of one pass (the wave's form) */
    {
        double t0, t1; int i;
        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_second_screen(&g_cpu); t1 = now_ns();
        printf("second screen swap wrap: off %.1f ns", (t1 - t0) / N);
        reset(); second_screen_exact_set(1); scene_battle(); panels_two();
        wrap_second_screen(&g_cpu);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_second_screen(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per swap (the panels and windows read)\n", (t1 - t0) / N);

        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_text_box_window(&g_cpu); t1 = now_ns();
        printf("text box window wrap: off %.1f ns", (t1 - t0) / N);
        reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
        g_writes = 0; g_gx_n = 0;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_text_box_window(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per window (the scene gated, eight GX writes)\n", (t1 - t0) / N);

        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_text_box_choice(&g_cpu); t1 = now_ns();
        printf("text box choice wrap: off %.1f ns", (t1 - t0) / N);
        reset(); text_box_size_set(2); text_box_set_frame(1152, 2); scene_game();
        g_cpu.r[0] = 0x020F4000u; put8(0x020F4000u + 0x233, 1); put8(0x020F4000u + 0x232, 1);
        g_writes = 0; g_gx_n = 0;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_text_box_choice(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per window (the flags read, the state published)\n", (t1 - t0) / N);

        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_language_swap(&g_cpu); t1 = now_ns();
        printf("language swap wrap: off %.1f ns", (t1 - t0) / N);
        reset(); language_hot_switch_set(1);
        put16(0x027FFCE4u, 0x0400u | 3u);
        wrap_language_session(&g_cpu);                           /* the session recorded in German */
        put32(0x02153680u, 0x02150000u); put32(0x02153694u, 0x80000000u);
        language_switch_now(3);                                   /* wanted == loaded: nothing to do but the checks */
        g_cpu.r[14] = 0x0218C7ACu;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_language_swap(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per swap (the gates: nothing pending - a switch reloads once, at a pass boundary)\n", (t1 - t0) / N);
    }

    if (g_fail) { printf("%d check(s) failed\n", g_fail); return 1; }
    printf("displaywave harness: all checks passed\n");
    return 0;
}
