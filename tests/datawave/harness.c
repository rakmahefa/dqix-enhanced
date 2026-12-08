/* tests/datawave: the M3 ports (runtime/battle_mult.c, zoom_indoors.c,
 * billboard_quads.c) on their own - what each wrap writes and when, off
 * versus on, and the cost of one pass. The game is not here: two small
 * windows of its RAM stand in for the battle results, the action
 * executor's frame and the render state's model data, and counting
 * stubs for the recompiled functions the wraps chain into (the real
 * proofs on a ROM machine are REVIEW.md's unblock rows). Run by
 * tests/datawave/run.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "battle_mult.h"
#include "zoom_indoors.h"
#include "billboard_quads.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* window 1: main RAM (the billboard's render state, dictionary, shape and
 * display list); window 2: the battle frames (the executor's sp, the
 * drop roller's sp) and the results' experience array. Anything outside
 * fails the harness, not just the test */
#define W1_BASE 0x02000000u
#define W1_SIZE 0x4000
#define W2_BASE 0x02300000u
#define W2_SIZE 0x4000
static uint8_t g_w1[W1_SIZE], g_w2[W2_SIZE];
static int g_reads, g_writes;

static uint8_t* cell(uint32_t a, int* ok) {
    if (a - W1_BASE < W1_SIZE) { *ok = 1; return g_w1 + (a - W1_BASE); }
    if (a - W2_BASE < W2_SIZE) { *ok = 1; return g_w2 + (a - W2_BASE); }
    *ok = 0; return NULL;
}
static void put8(uint32_t a, uint8_t v)   { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); *p = v; }
static void put16(uint32_t a, uint16_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 2); }
static void put32(uint32_t a, uint32_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 4); }
static uint16_t get16(uint32_t a) { uint16_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 2); return v; }
static uint32_t get32(uint32_t a) { uint32_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 4); return v; }

uint8_t  mem_read8(uint32_t a)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? *p : 0; }
uint16_t mem_read16(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get16(a) : 0; }
uint32_t mem_read32(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get32(a) : 0; }
void mem_write8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) *p = v; }
void mem_write16(uint32_t a, uint16_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) put16(a, v); }
void mem_write32(uint32_t a, uint32_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) put32(a, v); }

/* the battle multipliers' state: the mailbox's frame half and the local
 * default, and whether the Cheats menu's cheats may run (single player) */
uint32_t g_mod_mult[5], g_mult_local[5];
static int g_cheats_on = 1;
int cheats_available(void) { return g_cheats_on; }

/* the recompiled functions the wraps chain into */
static Cpu g_cpu;
static uint32_t g_damage, g_gold, g_roll, g_saw_odds_n;
static int g_damage_calls, g_rewards_calls, g_gold_calls, g_odds_calls, g_chance_calls;
static int g_zoom_calls, g_node_calls, g_shape_calls;
static uint32_t g_zoom_r3;

void wrap_battle_mult_damage_orig(Cpu* c)  { g_damage_calls++;  c->r[0] = g_damage; }
void wrap_battle_mult_rewards_orig(Cpu* c) { g_rewards_calls++; }
void wrap_battle_mult_gold_orig(Cpu* c)   { g_gold_calls++;   c->r[0] = g_gold; }
void wrap_battle_mult_odds_orig(Cpu* c)   { g_odds_calls++;   g_saw_odds_n = c->r[0]; }
void wrap_battle_mult_chance_orig(Cpu* c)  { g_chance_calls++; c->r[0] = g_roll; }
void wrap_zoom_indoors_orig(Cpu* c)        { g_zoom_calls++;  g_zoom_r3 = c->r[3]; }
void wrap_billboard_node_orig(Cpu* c)      { g_node_calls++; }
void wrap_billboard_shape_orig(Cpu* c)     { g_shape_calls++; }

/* the battle frames: the action executor's (sp+0xD0/0xD2 the target and
 * attacker ids), the drop roller's (sp+0x14 the chance) and the rewards'
 * experience array */
#define EXEC_SP  0x02300000u
#define DROP_SP  0x02301000u
#define EXPS     0x02302000u

#define EXEC_RET  0x021EC7ACu    /* the executor's call's return address */
#define DROP_RET1 0x021F4A08u    /* the two 1/N drop rolls' */
#define DROP_RET2 0x021F4AD0u
#define BOSS_RET  0x021F47ECu    /* the boss item's percentage roll's */
#define OTHER_RET 0x02185AACu    /* the damage function's other caller */

static void reset(void) {
    memset(g_w1, 0, sizeof g_w1); memset(g_w2, 0, sizeof g_w2);
    memset(g_mod_mult, 0, sizeof g_mod_mult); memset(g_mult_local, 0, sizeof g_mult_local);
    g_cheats_on = 1;
    g_reads = g_writes = 0;
    g_damage_calls = g_rewards_calls = g_gold_calls = g_odds_calls = g_chance_calls = 0;
    g_zoom_calls = g_node_calls = g_shape_calls = 0;
    g_damage = 250; g_gold = 500; g_roll = 99; g_saw_odds_n = 0;
    memset(&g_cpu, 0, sizeof g_cpu);
}

static double now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

/* ---- the billboard's render state, shape dictionary and display list ---- */
#define RS     0x02000100u      /* the render state */
#define CMDPTR 0x02000300u      /* the command word the index is read from */
#define DICT   0x02001000u      /* the shape dictionary */
#define SHAPE  0x02001100u      /* the shape */
#define DL     0x02001200u      /* the display list */

/* a slanted upright quad (about 21.8 degrees, the torches' turn): two
 * vertical edges at (100, 40) and (150, 60). Returns the list's size. */
static uint32_t build_dl(uint32_t at) {
    static const struct { int32_t x, y, z; } v[4] = {
        {100, 0, 40}, {150, 0, 60}, {100, 300, 40}, {150, 300, 60} };
    uint32_t w = 0;
    put32(at + 4 * w++, 0x00000040u); put32(at + 4 * w++, 0x00000001u);   /* BEGIN, quads */
    for (int i = 0; i < 4; i++) {                                        /* four VTX_16 */
        put32(at + 4 * w++, 0x00000023u);
        put32(at + 4 * w++, ((uint32_t)v[i].y << 16) | ((uint32_t)v[i].x & 0xFFFF));
        put32(at + 4 * w++, (uint32_t)v[i].z & 0xFFFF);
    }
    while (w % 4) put32(at + 4 * w++, 0x00000000u);                      /* NOPs fill the word */
    put32(SHAPE + 8, at - SHAPE); put32(SHAPE + 12, w * 4);               /* the list's offset and size */
    /* the dictionary: its data's first u16 is the entry stride, then the
     * entries, u32 offsets from the dict */
    put32(DICT + 6, 8);
    put16(DICT + 8, 8);
    put32(DICT + 8 + 4, SHAPE - DICT);                                   /* entry 0 */
    put8(DICT + 1, 1);                                                   /* one shape */
    /* the render state: drawn, with a material, not skipped; the command
     * word at rs+0 carries the shape index in its second byte */
    put32(RS + 8, 1u);
    put32(RS, CMDPTR); put8(CMDPTR + 1, 0);
    put32(RS + 0xDC, DICT);
    return w * 4;
}

/* where each VTX_16's x and z words sit: op, x|y, z per vertex, after the
 * BEGIN pair, four ops packed per word */
static int16_t dl_x(uint32_t at, int i) { return (int16_t)(get32(at + 8 + 12 * i + 4) & 0xFFFF); }
static int16_t dl_z(uint32_t at, int i) { return (int16_t)(get32(at + 8 + 12 * i + 8) & 0xFFFF); }

int main(void) {
    enum { N = 1000000 };

    /* --- battle multipliers, the fallback: every row at 100 (the
     * default) - the damage wrap reads nothing at all, and answers with
     * the game's own number */
    reset();
    g_cpu.r[14] = EXEC_RET; g_cpu.r[13] = EXEC_SP;
    put16(EXEC_SP + 0xD2, 0); put16(EXEC_SP + 0xD0, 192);
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_reads == 0 && g_damage_calls == 1 && g_cpu.r[0] == 250);

    /* --- damage, dealt x2: the party (0..3) hits a monster (192+) */
    reset(); g_mod_mult[BM_DEALT] = 200;
    g_cpu.r[14] = EXEC_RET; g_cpu.r[13] = EXEC_SP;
    put16(EXEC_SP + 0xD2, 0); put16(EXEC_SP + 0xD0, 192);
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 500);

    /* --- damage, taken x2: a monster hits the party */
    reset(); g_mod_mult[BM_TAKEN] = 200;
    g_cpu.r[14] = EXEC_RET; g_cpu.r[13] = EXEC_SP;
    put16(EXEC_SP + 0xD2, 192); put16(EXEC_SP + 0xD0, 1);
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 500);

    /* --- the same side (a confused ally's hit), the other caller and a
     * heal keep the game's number; the cap holds at 9999 */
    reset(); g_mod_mult[BM_DEALT] = 800;
    g_cpu.r[14] = EXEC_RET; g_cpu.r[13] = EXEC_SP;
    put16(EXEC_SP + 0xD2, 0); put16(EXEC_SP + 0xD0, 3);
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 250);
    g_cpu.r[14] = OTHER_RET;
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 250);
    g_cpu.r[14] = EXEC_RET; g_damage = 0;
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 0);
    g_damage = 9999;
    wrap_battle_mult_damage(&g_cpu);
    CHECK(g_cpu.r[0] == 9999);

    /* --- EXP x2 in place, capped at 9,999,999, at least 1 when it was */
    reset(); g_mod_mult[BM_EXP] = 200;
    put32(EXPS, 100); put32(EXPS + 4, 0); put32(EXPS + 8, 7); put32(EXPS + 12, 6000000);
    g_cpu.r[2] = EXPS;
    wrap_battle_mult_rewards(&g_cpu);
    CHECK(g_rewards_calls == 1);
    CHECK(get32(EXPS) == 200 && get32(EXPS + 4) == 0 && get32(EXPS + 8) == 14 && get32(EXPS + 12) == 9999999);
    reset(); g_mod_mult[BM_EXP] = 25;
    put32(EXPS, 1); g_cpu.r[2] = EXPS;
    wrap_battle_mult_rewards(&g_cpu);
    CHECK(get32(EXPS) == 1);

    /* --- gold x2 on the way back, capped at the game's own gold cap */
    reset(); g_mod_mult[BM_GOLD] = 200;
    g_cpu.r[0] = 500;
    wrap_battle_mult_gold(&g_cpu);
    CHECK(g_cpu.r[0] == 1000);
    g_gold = 6000000; g_cpu.r[0] = 0;
    wrap_battle_mult_gold(&g_cpu);
    CHECK(g_cpu.r[0] == 9999999);

    /* --- the 1/N drop rolls: N halved at x2, a sure 1/1 left alone, the
     * other callers of the RNG untouched */
    reset(); g_mod_mult[BM_DROPS] = 200;
    g_cpu.r[0] = 64; g_cpu.r[14] = DROP_RET1;
    wrap_battle_mult_odds(&g_cpu);
    CHECK(g_saw_odds_n == 32);
    g_cpu.r[0] = 1; g_cpu.r[14] = DROP_RET2;
    wrap_battle_mult_odds(&g_cpu);
    CHECK(g_saw_odds_n == 1);
    g_cpu.r[0] = 64; g_cpu.r[14] = OTHER_RET;
    wrap_battle_mult_odds(&g_cpu);
    CHECK(g_saw_odds_n == 64);

    /* --- the boss item's percentage roll: their scaled chance exactly -
     * floor(chance * percent / 100), at least 1, capped at sure - and
     * the never / sure chances untouched */
    reset(); g_mod_mult[BM_DROPS] = 200;
    g_cpu.r[14] = BOSS_RET; g_cpu.r[13] = DROP_SP;
    put16(DROP_SP + 0x14, 50);
    g_roll = 99;
    wrap_battle_mult_chance(&g_cpu);                    /* their floor(50 * 200 / 100) = 100: sure, so 99 hits */
    CHECK(g_cpu.r[0] == 0);
    reset(); g_mod_mult[BM_DROPS] = 50;
    g_cpu.r[14] = BOSS_RET; g_cpu.r[13] = DROP_SP;
    put16(DROP_SP + 0x14, 33);
    g_roll = 16;                                        /* floor(33 * 50 / 100) = 16: 16 < 16 is false, a miss */
    wrap_battle_mult_chance(&g_cpu);
    CHECK(g_cpu.r[0] == 33);
    g_roll = 15;                                        /* 15 < 16: a hit, said as 0 */
    wrap_battle_mult_chance(&g_cpu);
    CHECK(g_cpu.r[0] == 0);
    put16(DROP_SP + 0x14, 1); g_roll = 0;               /* at least 1: a 1% chance at half rate still can hit */
    wrap_battle_mult_chance(&g_cpu);
    CHECK(g_cpu.r[0] == 0);
    g_roll = 99;
    put16(DROP_SP + 0x14, 100);                         /* sure stays sure */
    wrap_battle_mult_chance(&g_cpu);
    CHECK(g_cpu.r[0] == 99);
    put16(DROP_SP + 0x14, 0);                           /* never stays never */
    wrap_battle_mult_chance(&g_cpu);
    CHECK(g_cpu.r[0] == 99);

    /* --- the local default (the old Cheats-menu row's cheats.ini key):
     * applies single player, never while cheats are blocked (a session) */
    reset(); g_mult_local[BM_EXP] = 300;
    CHECK(battle_mult_percent(BM_EXP) == 300);
    g_cheats_on = 0;
    CHECK(battle_mult_percent(BM_EXP) == 100);
    g_cheats_on = 1;
    g_mod_mult[BM_EXP] = 150;                           /* the mailbox wins over the local default */
    CHECK(battle_mult_percent(BM_EXP) == 150);
    battle_mult_set(BM_EXP, 400);
    CHECK(battle_mult_percent(BM_EXP) == 150 && g_mult_local[BM_EXP] == 400);

    /* --- zoom indoors: off passes the flag through; on clears it at the
     * under-a-roof call only (the outdoor call's own value), and leaves
     * every other caller alone */
    reset();
    g_cpu.r[3] = 1; g_cpu.r[14] = 0x02165FE8u;
    wrap_zoom_indoors(&g_cpu);
    CHECK(g_zoom_calls == 1 && g_zoom_r3 == 1);
    zoom_indoors_set(1);
    wrap_zoom_indoors(&g_cpu);
    CHECK(g_zoom_calls == 2 && g_zoom_r3 == 0);
    g_cpu.r[14] = 0x02158540u;                          /* the chooser's other caller of the flight starter */
    g_cpu.r[3] = 1;
    wrap_zoom_indoors(&g_cpu);
    CHECK(g_zoom_calls == 3 && g_zoom_r3 == 1);
    g_cpu.r[14] = 0x02165FE8u; g_cpu.r[3] = 0;          /* already the outdoor call: unchanged */
    wrap_zoom_indoors(&g_cpu);
    CHECK(g_zoom_calls == 4 && g_zoom_r3 == 0);

    /* --- billboard quads: off, the display list is not even read */
    reset(); build_dl(DL);
    g_cpu.r[0] = RS;
    wrap_billboard_node(&g_cpu);
    CHECK(g_node_calls == 1 && g_reads == 0);            /* the option gate short-circuits the mark */
    wrap_billboard_shape(&g_cpu);
    CHECK(g_shape_calls == 1 && g_reads == 0 && g_writes == 0);

    /* --- on: the node marks, the shape straightens the quad into the
     * plane z = the middle, both edges' length and the centre kept */
    reset(); billboard_quads_set(1); build_dl(DL);
    g_cpu.r[0] = RS;
    wrap_billboard_node(&g_cpu);
    CHECK(g_node_calls == 1 && g_reads == 0);
    g_cpu.r[0] = RS;
    wrap_billboard_shape(&g_cpu);
    CHECK(g_shape_calls == 1 && g_writes == 8);          /* four vertices, two words each */
    CHECK(dl_z(DL, 0) == 50 && dl_z(DL, 1) == 50 &&
          dl_z(DL, 2) == 50 && dl_z(DL, 3) == 50);
    {
        const int32_t x0 = dl_x(DL, 0), x1 = dl_x(DL, 1);
        CHECK(x0 != x1);
        CHECK((x0 + x1) / 2 == 125);                    /* the centre kept */
        CHECK(x1 - x0 <= 54 && x1 - x0 >= 53);          /* the edge's length kept (sqrt(50*50+20*20) = 53.9) */
    }

    /* --- a shape with a matrix in its list, or no node first, is left alone */
    reset(); billboard_quads_set(1); build_dl(DL);
    put32(DL + 4 * 14, 0x00100000u);                    /* a matrix op in the list's last word */
    g_cpu.r[0] = RS;
    wrap_billboard_node(&g_cpu);
    g_cpu.r[0] = RS;
    wrap_billboard_shape(&g_cpu);
    CHECK(g_writes == 0);
    reset(); billboard_quads_set(1); build_dl(DL);      /* no node: pending is clear */
    g_cpu.r[0] = RS;
    wrap_billboard_shape(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0);

    /* --- the measured cost of one pass (ns per call, the M2 form) */
    {
        double t0, t1; int i;
        reset(); g_mod_mult[BM_DEALT] = g_mod_mult[BM_TAKEN] = 100;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_damage(&g_cpu); t1 = now_ns();
        printf("battle multipliers damage wrap: off %.1f ns", (t1 - t0) / N);
        reset(); g_mod_mult[BM_DEALT] = 200; g_cpu.r[14] = EXEC_RET; g_cpu.r[13] = EXEC_SP;
        put16(EXEC_SP + 0xD2, 0); put16(EXEC_SP + 0xD0, 192);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_damage(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per call\n", (t1 - t0) / N);
        reset(); g_mod_mult[BM_EXP] = 100; g_cpu.r[2] = EXPS;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_rewards(&g_cpu); t1 = now_ns();
        printf("battle multipliers rewards wrap: off %.1f ns", (t1 - t0) / N);
        reset(); g_mod_mult[BM_EXP] = 200; put32(EXPS, 100); g_cpu.r[2] = EXPS;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_rewards(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per call\n", (t1 - t0) / N);
        reset(); g_mod_mult[BM_DROPS] = 100; g_cpu.r[14] = OTHER_RET;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_odds(&g_cpu); t1 = now_ns();
        printf("battle multipliers odds wrap: off %.1f ns", (t1 - t0) / N);
        reset(); g_mod_mult[BM_DROPS] = 200; g_cpu.r[14] = DROP_RET1;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_battle_mult_odds(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per call\n", (t1 - t0) / N);
        reset(); zoom_indoors_set(0); g_cpu.r[14] = 0x02165FE8u;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_zoom_indoors(&g_cpu); t1 = now_ns();
        printf("zoom indoors wrap: off %.1f ns", (t1 - t0) / N);
        zoom_indoors_set(1);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_zoom_indoors(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per call\n", (t1 - t0) / N);
        reset(); billboard_quads_set(0); g_cpu.r[0] = RS;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_billboard_node(&g_cpu); t1 = now_ns();
        printf("billboard node wrap: off %.1f ns", (t1 - t0) / N);
        billboard_quads_set(1); build_dl(DL);
        t0 = now_ns(); for (i = 0; i < N / 10; i++) wrap_billboard_shape(&g_cpu); t1 = now_ns();
        printf("; shape wrap: on %.1f ns per call (once per shape sent)\n", (t1 - t0) / (N / 10));
    }

    if (g_fail) { printf("%d check(s) failed\n", g_fail); return 1; }
    printf("datawave harness: all checks passed\n");
    return 0;
}
