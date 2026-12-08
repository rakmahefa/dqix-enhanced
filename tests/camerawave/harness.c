/* tests/camerawave: the M4 port (runtime/camera_zoom.c) on its own - what
 * each of the three wraps writes and when, off versus on and at the
 * untouched distance, the scene gates, the eased distance, the fog
 * resample's invariant, and the cost of one pass. The game is not here:
 * windows of its RAM, ITCM and registers stand in for the scene state,
 * the camera object, the fog block and the applied projection, and
 * counting stubs for the recompiled functions the wraps chain into (the
 * real proofs on a ROM machine are REVIEW.md's unblock rows). As in the
 * game, the near wrap (which runs inside the apply, at its projection
 * call) is always paired with the apply wrap, whose end puts the camera's
 * own state back - and the near plane arrives as the game loads it each
 * apply, so every pass starts from r3 = the game's own. Run by
 * tests/camerawave/run.sh. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "camera_zoom.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* window 1: the context and the applied globals (ctx 0x020F33D8, the
 * projection 0x0210A018); window 2: the camera object and the fog block;
 * window 3: ITCM (the overlay loader's slot table); window 4: the
 * registers (engine A); window 5: the field object and its task queue.
 * Anything outside fails the harness, not just the test */
#define W1_BASE 0x020F0000u
#define W1_SIZE 0x20000
#define W2_BASE 0x02010000u
#define W2_SIZE 0x4000
#define W3_BASE 0x01FFD000u
#define W3_SIZE 0x1000
#define W4_BASE 0x04000000u
#define W4_SIZE 0x1000
#define W5_BASE 0x021D8000u
#define W5_SIZE 0x8000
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
static uint8_t  get8(uint32_t a)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); return p ? *p : 0; }
static uint16_t get16(uint32_t a) { uint16_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 2); return v; }
static uint32_t get32(uint32_t a) { uint32_t v; int ok; uint8_t* p = cell(a, &ok); CHECK(ok); memcpy(&v, p, 4); return v; }

uint8_t  mem_read8(uint32_t a)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? *p : 0; }
uint16_t mem_read16(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get16(a) : 0; }
uint32_t mem_read32(uint32_t a) { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_reads++; return p ? get32(a) : 0; }
void mem_write8(uint32_t a, uint8_t v)  { int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) *p = v; }
void mem_write16(uint32_t a, uint16_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) { memcpy(p, &v, 2); } }
void mem_write32(uint32_t a, uint32_t v){ int ok; uint8_t* p = cell(a, &ok); CHECK(ok); g_writes++; if (p) put32(a, v); }

/* the recompiled functions the wraps chain into */
static Cpu g_cpu;
static int g_apply_calls, g_near_calls, g_fog_calls;
void wrap_camera_zoom_apply_orig(Cpu* c) { g_apply_calls++; }
void wrap_camera_zoom_near_orig(Cpu* c)  { g_near_calls++; }
void wrap_camera_zoom_fog_orig(Cpu* c)   { g_fog_calls++; }

/* ---- the guest state the gates read (their dq9_scene.h) ---------------- */
#define CTX 0x020F33D8u
#define FOG_BLOCK 0x02011000u
#define CAM 0x02010000u
#define PROJECTION 0x0210A018u
#define LIGHTING_RET 0x02052200u     /* a return inside RecomputeAdvancedLighting */
#define ZONE_RET 0x02051B68u          /* a return inside ProcessZoneChange */

/* the scenes: field (mode 0, overlay 17 in slot 2, no event at the queue
 * head), battle (POWCNT1), cutscene (a story event at the head),
 * full-screen page (Attributes), title (mode 6) */
static void scene_field(void) {
    put8(CTX + 4, 0);                                  /* the game proper, mode 0 */
    put16(0x04000304u, 0x0000);                       /* engine A on the bottom LCD */
    put32(0x01FFD348u, 0); put8(0x01FFD364u + 0, 11); /* slot 0: the area's overlay */
    put8(0x01FFD364u + 2, 17);                        /* slot 2: the field */
    put32(CTX + 0x3B0, 0);                            /* no DTCM camera: the follow test falls through */
    put32(0x021D82E0u + 4, 0x021D8100u);              /* the field object, in window 5 */
    put32(0x021D8100u + 14076, 0x021D9000u);         /* its task queue */
    put32(0x021D9000u, 0x021D9100u);                  /* the head */
    put8(0x021D9100u, 0);                             /* not an event */
    put16(0x0400000Au, 0x0004);                       /* engine A's BG1: the field's */
}
static void scene_battle(void)   { put16(0x04000304u, 0x8000); }  /* engine A to the top LCD */
static void scene_cutscene(void) { put8(0x021D9100u, 4); }        /* a story event at the head */
static void scene_page(void) {
    put8(0x01FFD364u + 0, 4);                          /* overlay 4 in slot 0 */
    put16(0x0400000Au, 0x1D00);                        /* Attributes' BG1 */
}
static void scene_title(void) { put8(CTX + 4, 6); }    /* the boot and title's mode */

/* the camera: 4096 fx (one world unit) above its target, looking at it */
static void camera_home(void) {
    put32(CAM + 0x120, 0); put32(CAM + 0x124, 4096); put32(CAM + 0x128, 0);
    put32(CAM + 0x12C, 0); put32(CAM + 0x130, 0);     put32(CAM + 0x134, 0);
}

/* one camera build: the game's own near plane (r3) and camera (r4) at the
 * apply, the near wrap at its projection call, the apply wrap's end */
static void build_once(void) {
    g_cpu.r[3] = 4096; g_cpu.r[4] = CAM;
    wrap_camera_zoom_near(&g_cpu);
    wrap_camera_zoom_apply(&g_cpu);
}
/* and without the apply: to see the dolly where the game sees it, in
 * flight inside the apply */
static void near_once(void) {
    g_cpu.r[3] = 4096; g_cpu.r[4] = CAM;
    wrap_camera_zoom_near(&g_cpu);
}

/* a clean state: the windows cleared, the scene and camera home, and the
 * eased distance converged back to 1000 (the fast path: at the untouched
 * distance the gates read nothing) */
static void reset(void) {
    memset(g_w1, 0, sizeof g_w1); memset(g_w2, 0, sizeof g_w2); memset(g_w3, 0, sizeof g_w3);
    memset(g_w4, 0, sizeof g_w4); memset(g_w5, 0, sizeof g_w5);
    scene_field();
    camera_home();
    camera_zoom_set(1);
    camera_zoom_set_distance(1000);
    for (int i = 0; i < 300; i++) build_once();
    camera_zoom_set(0);
    memset(&g_cpu, 0, sizeof g_cpu);
    g_reads = g_writes = 0;
    g_apply_calls = g_near_calls = g_fog_calls = 0;
}

static double now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

/* the harness's own copy of the depth math, for the fog invariant */
typedef struct { double a, b; } Map;
static double depth_of(Map m, double dist) {
    if (!(dist > 0) || dist > 1e30) return 0x4000 * m.a + 0x3FFF;
    return 0x4000 * (m.a - m.b / dist) + 0x3FFF;
}
static double dist_of(Map m, double depth) {
    const double d = m.a - (depth - 0x3FFF) / 0x4000;
    return d > 0 ? m.b / d : 1e30;
}
static double fog_at(const uint8_t* table, double offset, int shift, double depth) {
    double t = (depth - offset) * (double)(1 << shift) / 0x400;
    if (t <= 1) return table[0];
    if (t >= 32) return table[31];
    const int k = (int)t; const double f = t - k;
    return table[k - 1] * (1 - f) + table[k] * f;
}

int main(void) {
    enum { N = 1000000 };

    /* --- off: the three wraps read and write nothing, and pass through */
    reset();
    wrap_camera_zoom_near(&g_cpu);
    wrap_camera_zoom_apply(&g_cpu);
    wrap_camera_zoom_fog(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0);
    CHECK(g_near_calls == 1 && g_apply_calls == 1 && g_fog_calls == 1);

    /* --- on at the untouched distance 1000: the same nothing (the
     * fallback proof: 1000 = the game's own camera, byte for byte) */
    reset(); camera_zoom_set(1);
    wrap_camera_zoom_near(&g_cpu);
    wrap_camera_zoom_apply(&g_cpu);
    wrap_camera_zoom_fog(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0);

    /* --- the distance clamp and the input: 1000..4000, the wheel and the
     * stick inside it, up clamped at the game's own */
    reset(); camera_zoom_set(1);
    camera_zoom_set_distance(200);  CHECK(camera_zoom_target() == 1000);
    camera_zoom_set_distance(9000); CHECK(camera_zoom_target() == 4000);
    camera_zoom_set_distance(1000);
    camera_zoom_wheel(1);           CHECK(camera_zoom_target() == 1000);   /* up: no closer than the game's own */
    camera_zoom_wheel(0);           CHECK(camera_zoom_target() == 1100);
    camera_zoom_set_distance(3900);
    camera_zoom_wheel(0);           CHECK(camera_zoom_target() == 4000);
    camera_zoom_set_distance(1000);
    camera_zoom_stick(-32767);      CHECK(camera_zoom_target() == 1000);    /* up: clamped again */
    camera_zoom_stick(32767);       CHECK(camera_zoom_target() > 1000 && camera_zoom_target() <= 1120);
    camera_zoom_set(0);
    camera_zoom_stick(32767);       CHECK(camera_zoom_target() <= 1120);    /* off: the stick does nothing */

    /* --- the dolly, eased: the first frame of a 2x ask moves a step, and
     * the ask settles at exactly 2x (their 0.2 s constant, a fixed factor
     * per frame here) */
    reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
    near_once();                                       /* the first frame of the ask */
    {
        const int32_t y = (int32_t)get32(CAM + 0x124);    /* moved a little out */
        CHECK(y > 4096 && y < 8192);
        CHECK(g_cpu.r[3] > 4096 && g_cpu.r[3] < 6144);    /* the near plane eased out too */
        wrap_camera_zoom_apply(&g_cpu);                  /* the apply's end: restored */
        CHECK(get32(CAM + 0x124) == 4096);
    }
    for (int i = 0; i < 400; i++) build_once();       /* the ask settles */
    near_once();                                       /* one build at the settled ask */
    CHECK(g_cpu.r[3] == 6144);                        /* near 1.5: min(1*4, 1 + 0.5*1) at 2x */
    CHECK(get32(CAM + 0x124) == 8192);                /* exactly twice as far */
    CHECK(get32(CAM + 0x120) == 0 && get32(CAM + 0x128) == 0);   /* on its own line */
    wrap_camera_zoom_apply(&g_cpu);
    CHECK(get32(CAM + 0x124) == 4096 && get32(CAM + 0x120) == 0);  /* the game's own back */
    CHECK(g_writes > 0);                              /* ...and the dolly did happen */

    /* --- the gates: a battle and a full-screen page switch at once, a
     * cutscene glides, the title keeps its own. The struct is home between
     * builds (each apply restored it); a build that dollies shows it,
     * one that does not leaves the struct the game's own */
    reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
    for (int i = 0; i < 400; i++) build_once();
    near_once();
    CHECK(get32(CAM + 0x124) == 8192);                /* settled, zoomed out */
    wrap_camera_zoom_apply(&g_cpu);
    scene_battle();
    near_once();                                      /* one frame: at once */
    CHECK(get32(CAM + 0x124) == 4096);                /* the game's own distance, no dolly made */
    scene_field();
    near_once();                                      /* the glide starts */
    CHECK(get32(CAM + 0x124) > 4096 && get32(CAM + 0x124) < 8192);
    wrap_camera_zoom_apply(&g_cpu);
    for (int i = 0; i < 400; i++) build_once();       /* eases back out */
    near_once();
    CHECK(get32(CAM + 0x124) == 8192);
    wrap_camera_zoom_apply(&g_cpu);
    scene_cutscene();
    near_once();                                      /* gliding in, not at once */
    CHECK(get32(CAM + 0x124) > 4096 && get32(CAM + 0x124) < 8192);
    wrap_camera_zoom_apply(&g_cpu);
    scene_page();
    near_once();
    CHECK(get32(CAM + 0x124) == 4096);                /* the page: at once, its model framed as on the DS */
    scene_title();
    near_once();
    CHECK(get32(CAM + 0x124) == 4096);                /* the title keeps its own camera */
    wrap_camera_zoom_apply(&g_cpu);                   /* nothing to restore: the struct is the game's */
    CHECK(get32(CAM + 0x124) == 4096);

    /* --- the fog resample: each pixel keeps the fog it had at 100% ---
     * a rising curve over [offset, offset+32*step], the applied
     * projection (near moved out, the game's far), and the invariant
     * checked straight against the harness's own copy of the depth math */
    reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
    for (int i = 0; i < 400; i++) build_once();       /* k = 2, dolly 1.0, the near was 1.0 */
    {
        const double near = 1.0, far = 100.0, moved_near = 1.5;   /* the wrap's own numbers */
        const Map map = { (far + moved_near) / (far - moved_near), 2 * far * moved_near / (far - moved_near) };
        const Map old = { (far + near) / (far - near), 2 * far * near / (far - near) };
        const double dolly = 1.0;                     /* d_orig * (k - 1) */
        uint8_t table[32];
        for (int k = 0; k < 32; k++) { table[k] = (uint8_t)(4 * k); put8(FOG_BLOCK + 0x64u + (uint32_t)k, table[k]); }
        put32(FOG_BLOCK + 0x54, 0);                   /* shift 0 */
        put32(FOG_BLOCK + 0x58, 1000);                /* offset: the curve's start in depth */
        /* the applied projection, fx32, row-major: m[2][2], m[2][3],
         * m[3][2], m[3][3] = 0 (perspective) */
        put32(PROJECTION + 10 * 4, (uint32_t)(int32_t)lround(-map.a * 4096.0));   /* m[2][2] / m[2][3] = a */
        put32(PROJECTION + 11 * 4, (uint32_t)(int32_t)lround(-4096.0));              /* m[2][3] = -scaleW */
        put32(PROJECTION + 14 * 4, (uint32_t)(int32_t)lround(-map.b * 4096.0));   /* m[3][2] / m[2][3] = b */
        put32(PROJECTION + 15 * 4, 0);

        g_reads = g_writes = g_fog_calls = 0;           /* the builds above wrote their own */
        g_cpu.r[14] = ZONE_RET;                       /* the zone-change call: passes through */
        g_cpu.r[7] = FOG_BLOCK; g_cpu.r[2] = 0; g_cpu.r[3] = 1000;
        wrap_camera_zoom_fog(&g_cpu);
        CHECK(g_fog_calls == 1 && g_writes == 0);

        g_cpu.r[14] = LIGHTING_RET;                   /* the per-frame call: reshaped */
        wrap_camera_zoom_fog(&g_cpu);
        CHECK(g_writes > 32);
        const int new_shift = (int32_t)get32(FOG_BLOCK + 0x54);
        const int new_offset = (int32_t)get32(FOG_BLOCK + 0x58);
        CHECK(new_shift >= 0 && new_shift <= 10);
        CHECK(new_offset >= 0 && new_offset <= 0x7FFF);
        CHECK((int32_t)g_cpu.r[2] == new_shift && (int32_t)g_cpu.r[3] == new_offset);   /* the call's own args */
        uint8_t new_table[32];
        for (int k = 0; k < 32; k++) new_table[k] = get8(FOG_BLOCK + 0x64u + (uint32_t)k);
        CHECK(memcmp(new_table, table, 32) != 0);    /* it really resampled */
        /* the invariant: the fog a pixel at world distance d got at 100%
         * is the fog the pixel at d + dolly gets now. At the old curve's
         * very end the new table's clamp smoothing loses at most one
         * entry-step of density (the entries past hi sample the curve's
         * end), so the last sample carries the curve's own slope */
        const double step = 0x400;                     /* the old curve's step (shift was 0) */
        const double end_tol = 1.0 + fabs((double)table[31] - (double)table[0]) / 31.0;
        for (int s = 0; s <= 31; s++) {
            const double old_depth = 1000 + (s + 1) * step;
            const double old_density = fog_at(table, 1000, 0, old_depth);
            const double new_depth = depth_of(map, dist_of(old, old_depth) + dolly);
            const double new_density = fog_at(new_table, (double)new_offset, new_shift, new_depth);
            CHECK(fabs(new_density - old_density) <= (s == 31 ? end_tol : 1.0) + 1e-9);
        }
    }

    /* --- the fog at the untouched distance: nothing written (100% sends
     * the map's own fog, which also restores after a change back) */
    reset(); camera_zoom_set(1); camera_zoom_set_distance(1000);
    g_cpu.r[14] = LIGHTING_RET; g_cpu.r[7] = FOG_BLOCK;
    near_once();
    wrap_camera_zoom_fog(&g_cpu);
    CHECK(g_writes == 0 && g_fog_calls == 1);

    /* --- the measured cost of one pass (ns per call, the wave's form) */
    {
        double t0, t1; int i;
        reset(); camera_zoom_set(0); near_once();
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_camera_zoom_near(&g_cpu); t1 = now_ns();
        printf("camera zoom near wrap: off %.1f ns", (t1 - t0) / N);
        reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
        for (i = 0; i < 400; i++) build_once();
        g_reads = g_writes = 0;
        t0 = now_ns(); for (i = 0; i < N; i++) build_once(); t1 = now_ns();
        printf(", on %.1f ns per camera build (the dolly made and restored, one pass)\n", (t1 - t0) / N);
        reset(); camera_zoom_set(0);
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_camera_zoom_apply(&g_cpu); t1 = now_ns();
        printf("camera zoom apply wrap: off %.1f ns", (t1 - t0) / N);
        reset(); camera_zoom_set(1); camera_zoom_set_distance(1000);
        near_once();                                   /* a pass at 1000: nothing pending */
        build_once();                                  /* ...so make one dolly to restore */
        reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
        for (i = 0; i < 400; i++) build_once();
        near_once();                                   /* the dolly is in flight: the restore path */
        g_reads = g_writes = 0;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_camera_zoom_apply(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per apply (three words back)\n", (t1 - t0) / N);
        reset(); camera_zoom_set(0); g_cpu.r[14] = LIGHTING_RET; g_cpu.r[7] = FOG_BLOCK;
        t0 = now_ns(); for (i = 0; i < N; i++) wrap_camera_zoom_fog(&g_cpu); t1 = now_ns();
        printf("camera zoom fog wrap: off %.1f ns", (t1 - t0) / N);
        reset(); camera_zoom_set(1); camera_zoom_set_distance(2000);
        for (i = 0; i < 400; i++) build_once();       /* the fog state of a zoomed frame */
        for (i = 0; i < 32; i++) put8(FOG_BLOCK + 0x64u + (uint32_t)i, (uint8_t)(4 * i));
        put32(FOG_BLOCK + 0x54, 0); put32(FOG_BLOCK + 0x58, 1000);
        put32(PROJECTION + 10 * 4, (uint32_t)(int32_t)lround(-1.03045685 * 4096.0));
        put32(PROJECTION + 11 * 4, (uint32_t)(int32_t)-4096);
        put32(PROJECTION + 14 * 4, (uint32_t)(int32_t)lround(-3.045685 * 4096.0));
        put32(PROJECTION + 15 * 4, 0);
        g_cpu.r[14] = LIGHTING_RET; g_cpu.r[7] = FOG_BLOCK; g_cpu.r[2] = 0; g_cpu.r[3] = 1000;
        g_reads = g_writes = 0;
        t0 = now_ns(); for (i = 0; i < N / 10; i++) wrap_camera_zoom_fog(&g_cpu); t1 = now_ns();
        printf(", on %.1f ns per fog call (once per frame)\n", (t1 - t0) / (N / 10));
    }

    if (g_fail) { printf("%d check(s) failed\n", g_fail); return 1; }
    printf("camerawave harness: all checks passed\n");
    return 0;
}
