/* tests/speedwave: the M5 ports (runtime/fast_forward.c, frame_rate.c) on
 * their own - what each wrap reads and writes and when, off versus on, the
 * scene the fast-forward cap holds in, the speed settings, the slow-motion
 * gate, and the cost of one pass. The game is not here: windows of its RAM,
 * ITCM and registers stand in for the context and the overlay loader's
 * slot table, and counting stubs for the recompiled functions the wraps
 * chain into (the real proofs on a ROM machine are REVIEW.md's unblock
 * rows). Run by tests/speedwave/run.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "fast_forward.h"
#include "frame_rate.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* window 1: the context (ctx 0x020F33D8 and its fields); window 2: ITCM
 * (the overlay loader's slot table); window 3: the registers (engine A).
 * Anything outside fails the harness, not just the test */
#define W1_BASE 0x020F0000u
#define W1_SIZE 0x20000
#define W2_BASE 0x01FFD000u
#define W2_SIZE 0x1000
#define W3_BASE 0x04000000u
#define W3_SIZE 0x1000
static uint8_t g_w1[W1_SIZE], g_w2[W2_SIZE], g_w3[W3_SIZE];
static int g_reads, g_writes;

static uint8_t* cell(uint32_t a, int* ok) {
    if (a - W1_BASE < W1_SIZE) { *ok = 1; return g_w1 + (a - W1_BASE); }
    if (a - W2_BASE < W2_SIZE) { *ok = 1; return g_w2 + (a - W2_BASE); }
    if (a - W3_BASE < W3_SIZE) { *ok = 1; return g_w3 + (a - W3_BASE); }
    *ok = 0; return NULL;
}
static void put8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); *p = v; }
static void put16(uint32_t a, uint16_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 2); }
static void put32(uint32_t a, uint32_t v) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(p, &v, 4); }
static uint32_t get32(uint32_t a) { uint32_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 4); return v; }

uint8_t  mem_read8(uint32_t a)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? *p : 0; }
uint16_t mem_read16(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; if (!p) return 0; { uint16_t v; memcpy(&v, p, 2); return v; } }
uint32_t mem_read32(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get32(a) : 0; }
void mem_write8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) *p = v; }
void mem_write16(uint32_t a, uint16_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) memcpy(p, &v, 2); }
void mem_write32(uint32_t a, uint32_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) put32(a, v); }

/* the recompiled functions the wraps chain into */
static Cpu g_cpu;
static int g_pace_calls, g_vblank_calls, g_ffix_calls;
void wrap_ff_pace_orig(Cpu* c)      { g_pace_calls++; }
void wrap_fps60_vblank_orig(Cpu* c) { g_vblank_calls++; }
void wrap_fps60_ffix_orig(Cpu* c)   { g_ffix_calls++; c->r[0] = 0; }   /* the float-to-int's answer (0: the frozen slow motion) */

/* ---- the guest state the gates read ------------------------------------- */
#define CTX 0x020F33D8u
#define PASS_VBLANKS (CTX + 0x3C8u)
#define PASS_MS (CTX + 0x3B8u)
#define SLOW_MOTION_FFIX_RET 0x02160A10u

static void scene_field(void) {
    put8(CTX + 4, 0);                                  /* the game proper, mode 0 */
    put16(0x04000304u, 0x0000);                       /* engine A on the bottom LCD */
    put32(0x01FFD348u, 0); put8(0x01FFD364u + 0, 11); /* slot 0: the area's overlay */
    put8(0x01FFD364u + 2, 17);                        /* slot 2: the field */
}
static void scene_battle(void) { put16(0x04000304u, 0x8000); }
static void scene_title(void) {
    put8(CTX + 4, 6);                                   /* the boot and title's mode */
    put16(0x04000304u, 0x0000);                        /* engine A back on the bottom LCD */
    put8(0x01FFD364u + 2, -1);                          /* no field loaded */
}

static void reset(void) {
    memset(g_w1, 0, sizeof g_w1); memset(g_w2, 0, sizeof g_w2); memset(g_w3, 0, sizeof g_w3);
    g_reads = g_writes = 0;
    g_pace_calls = g_vblank_calls = g_ffix_calls = 0;
    memset(&g_cpu, 0, sizeof g_cpu);
    scene_field();
    fast_forward_speed_set(0);
    fps60_set(0);
}

static double now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

int main(void) {
    enum { N = 1000000 };

    /* --- off, and at the defaults: the three wraps read and write
     * nothing, and only pass through (the fallback proof: 1x is the old
     * game byte for byte - the replay fingerprint) */
    reset();
    wrap_ff_pace(&g_cpu);
    wrap_fps60_vblank(&g_cpu);
    wrap_fps60_ffix(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0);
    CHECK(g_pace_calls == 1 && g_vblank_calls == 1 && g_ffix_calls == 1);

    /* --- the speed settings: no limit, 2, 3, 4 - and anything else
     * falls back to no limit (the settings file cannot set a broken one) */
    reset();
    fast_forward_speed_set(0);  CHECK(fast_forward_speed() == 0);
    fast_forward_speed_set(2);  CHECK(fast_forward_speed() == 2);
    fast_forward_speed_set(3);  CHECK(fast_forward_speed() == 3);
    fast_forward_speed_set(4);  CHECK(fast_forward_speed() == 4);
    fast_forward_speed_set(1);  CHECK(fast_forward_speed() == 0);   /* not a cap */
    fast_forward_speed_set(9);  CHECK(fast_forward_speed() == 0);
    fast_forward_speed_set(-1); CHECK(fast_forward_speed() == 0);

    /* --- the cap holds in 3D scenes only: the field and battles, not the
     * title; and with no cap set the sampling wrap reads nothing at all */
    reset(); fast_forward_speed_set(4);
    CHECK(fast_forward_cap() == 0);                       /* not sampled yet */
    wrap_ff_pace(&g_cpu);
    CHECK(g_reads > 0 && fast_forward_cap() == 4);        /* the field: capped */
    scene_battle();
    wrap_ff_pace(&g_cpu);
    CHECK(fast_forward_cap() == 4);                       /* a battle: capped */
    scene_title();
    wrap_ff_pace(&g_cpu);
    CHECK(fast_forward_cap() == 0);                       /* the title: uncapped */
    reset(); fast_forward_speed_set(0);                   /* no limit (the default) */
    wrap_ff_pace(&g_cpu);
    CHECK(g_reads == 0 && fast_forward_cap() == 0);       /* nothing sampled, nothing read */

    /* --- 60 FPS: the game's own VBlank count plus one, so the main loop's
     * wait for the second one is gone; off writes nothing */
    reset();
    put32(PASS_VBLANKS, 1);
    wrap_fps60_vblank(&g_cpu);
    CHECK(g_writes == 0 && get32(PASS_VBLANKS) == 1);     /* off: the game's own count */
    fps60_set(1);
    wrap_fps60_vblank(&g_cpu);
    CHECK(g_writes == 1 && get32(PASS_VBLANKS) == 2);     /* one VBlank counts two */
    wrap_fps60_vblank(&g_cpu);
    CHECK(get32(PASS_VBLANKS) == 3);                      /* and the next one too */

    /* --- the battle's slow motion: the float-to-int's answer replaced
     * with the pass's real milliseconds, at that one call only */
    reset(); fps60_set(1);
    put32(PASS_MS, 16);
    g_cpu.r[14] = SLOW_MOTION_FFIX_RET; g_cpu.r[4] = CTX;
    wrap_fps60_ffix(&g_cpu);
    CHECK(g_cpu.r[0] == 16);                              /* the real pass, not the scaled 0 */
    g_cpu.r[0] = 7; g_cpu.r[14] = 0x0200CA44u;            /* some other caller of float-to-int */
    wrap_fps60_ffix(&g_cpu);
    CHECK(g_cpu.r[0] == 0);                               /* the guest's own answer, untouched */
    fps60_set(0);
    g_cpu.r[14] = SLOW_MOTION_FFIX_RET;
    wrap_fps60_ffix(&g_cpu);
    CHECK(g_cpu.r[0] == 0);                               /* off: untouched too */

    /* --- the measured cost of one pass (ns per call, the wave's form) */
    {
        double t0, t1; int i;
        reset(); fast_forward_speed_set(0);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_ff_pace(&g_cpu); t1 = now_ns();
        printf("fast forward pace wrap: off %.1f ns", (t1 - t0) / N);
        reset(); fast_forward_speed_set(4); wrap_ff_pace(&g_cpu);
        g_reads = g_writes = 0;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_ff_pace(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per VBlank (the scene sampled)\n", (t1 - t0) / N);
        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_fps60_vblank(&g_cpu); t1 = now_ns();
        printf("60 fps vblank wrap: off %.1f ns", (t1 - t0) / N);
        reset(); fps60_set(1); put32(PASS_VBLANKS, 1);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_fps60_vblank(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per VBlank (one word read and written)\n", (t1 - t0) / N);
        reset();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_fps60_ffix(&g_cpu); t1 = now_ns();
        printf("60 fps float-to-int wrap: off %.1f ns", (t1 - t0) / N);
        reset(); fps60_set(1); g_cpu.r[14] = 0x0200CA44u; g_cpu.r[4] = CTX;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_fps60_ffix(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per call (one compare past the gate)\n", (t1 - t0) / N);
    }

    if (g_fail) { printf("%d check(s) failed\n", g_fail); return 1; }
    printf("speedwave harness: all checks passed\n");
    return 0;
}
