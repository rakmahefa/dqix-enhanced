/* tests/convenience: the M2 ports (runtime/skip_text.c, gathering_spots.c,
 * canvass_exchange.c) on their own - what each wrap writes and when, off
 * versus on, and the cost of one pass. The game is not here: two small
 * windows of its RAM stand in for the key object, the message owner and
 * manager, and counting stubs for the recompiled functions the wraps
 * chain into (the real proofs on a ROM machine are REVIEW.md's unblock
 * rows). Run by tests/convenience/run.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "skip_text.h"
#include "gathering_spots.h"
#include "canvass_exchange.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* window 1: the game's key object (0x02114E30 inside); window 2: the
 * message owner literal (0x020421BC), the owner, and the manager with
 * its length, next-character and accumulator fields. Anything outside
 * fails the harness, not just the test */
#define W1_BASE 0x02114E00u
#define W1_SIZE 0x100
#define W2_BASE 0x02042100u
#define W2_SIZE 0x2000
static uint8_t g_w1[W1_SIZE], g_w2[W2_SIZE];
static int g_reads, g_writes;

/* the cells the skip-text wrap walks: B's key, the owner literal, the
 * owner's manager, and the manager's fields */
#define KEYS       0x02114E30u
#define OWNER_LIT  0x020421BCu
#define OWNER_OBJ  0x02043000u
#define MGR        0x02044000u
#define MGR_LENGTH   (MGR + 0x6C)
#define MGR_NEXT     (MGR + 0x78)
#define MGR_ACC      (MGR + 0x80)
#define KEY_B 0x0002u

static uint8_t* cell(uint32_t a, int* ok) {
    if (a - W1_BASE < W1_SIZE) { *ok = 1; return g_w1 + (a - W1_BASE); }
    if (a - W2_BASE < W2_SIZE) { *ok = 1; return g_w2 + (a - W2_BASE); }
    *ok = 0; return NULL;
}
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

static int g_text_calls, g_gathering_calls, g_canvass_calls;
static uint32_t g_canvass_answer;
static Cpu g_cpu;

void wrap_skip_text_orig(Cpu* c) { (void)c; g_text_calls++; }
void wrap_gathering_spots_orig(Cpu* c) { (void)c; g_gathering_calls++; }
void wrap_canvass_exchange_orig(Cpu* c) { g_canvass_calls++; c->r[0] = g_canvass_answer; }

static void reset(void) {
    memset(g_w1, 0, sizeof g_w1); memset(g_w2, 0, sizeof g_w2);
    g_reads = g_writes = g_text_calls = g_gathering_calls = g_canvass_calls = 0;
    g_canvass_answer = 1;
    memset(&g_cpu, 0, sizeof g_cpu);
}

static void setup_message(uint16_t held, int16_t next, int16_t len) {
    put16(KEYS, held);
    put32(OWNER_LIT, OWNER_OBJ);
    put32(OWNER_OBJ + 28, MGR);
    put16(MGR_LENGTH, (uint16_t)len);
    put16(MGR_NEXT, (uint16_t)next);
    put32(MGR_ACC, 0x12340);
}

static double now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

int main(void) {
    enum { N = 1000000 };

    /* --- skip text, the fallback: off = nothing read at all (the option
     * gate short-circuits before the key object is even looked at) */
    reset(); setup_message(KEY_B, 3, 30);
    skip_text_set(0);
    wrap_skip_text(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0 && g_text_calls == 1);
    CHECK(get32(MGR_ACC) == 0x12340u);

    /* --- skip text, on + B held + text remains: the accumulator gains
     * 4096 characters (their per-frame value), the manager found through
     * the owner literal */
    reset(); setup_message(KEY_B, 3, 30);
    skip_text_set(1);
    wrap_skip_text(&g_cpu);
    CHECK(g_text_calls == 1);
    CHECK(get32(MGR_ACC) == 0x12340u + (0x1000u << 4));
    CHECK(g_writes == 1);

    /* --- skip text, on + B held + the box at a stop (the next character
     * at the end): no poke banked for later */
    reset(); setup_message(KEY_B, 30, 30);
    skip_text_set(1);
    wrap_skip_text(&g_cpu);
    CHECK(g_writes == 0 && get32(MGR_ACC) == 0x12340u);

    /* --- skip text, on + B released: the key read, nothing else */
    reset(); setup_message(0, 3, 30);
    skip_text_set(1);
    wrap_skip_text(&g_cpu);
    CHECK(g_reads == 1 && g_writes == 0);

    /* --- keep gathering spots: off = the emptying call runs, on = it is
     * skipped (their jump past the call; the callee's single caller is
     * the proof, tests/packaging/test_ports.py) */
    reset();
    gathering_spots_set(0);
    wrap_gathering_spots(&g_cpu);
    CHECK(g_gathering_calls == 1);
    gathering_spots_set(1);
    wrap_gathering_spots(&g_cpu);
    CHECK(g_gathering_calls == 1);            /* not called again: skipped */

    /* --- canvass exchange: the grace holds all-sent for the first five
     * calls at the two canvass sites, passing on the sixth; not-sent
     * resets it; the checker's other callers pass through untouched */
    reset();
    canvass_grace_set(1);
    g_cpu.r[14] = 0x02171840u;                /* the host canvass site */
    for (int i = 1; i <= 5; i++) { wrap_canvass_exchange(&g_cpu); CHECK(g_cpu.r[0] == 0); }
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 1);                   /* the sixth call passes */
    canvass_grace_set(1);                    /* a different console: the child side runs on the
                                                guest's own machine, so the wrap's state starts fresh */
    g_cpu.r[14] = 0x02171C98u;                /* the child canvass site: the same grace */
    for (int i = 1; i <= 5; i++) { wrap_canvass_exchange(&g_cpu); CHECK(g_cpu.r[0] == 0); }
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 1);
    g_canvass_answer = 0;                     /* not all sent: the grace resets */
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 0);
    g_canvass_answer = 1;
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 0);                   /* held again: counting from one */
    g_cpu.r[14] = 0x021B05A8u;                /* the field link code's call site: untouched */
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 1);
    canvass_grace_set(0);
    g_cpu.r[14] = 0x02171840u;                 /* off: pass-through even at a canvass site */
    wrap_canvass_exchange(&g_cpu);
    CHECK(g_cpu.r[0] == 1);

    /* --- the cost of one pass, on versus off (docs/PERF.md carries the
     * numbers; the text step runs per frame, the others once per boot or
     * exchange) */
    double t0, on_text, off_text, on_gather, off_gather, on_canvass, off_canvass;
    skip_text_set(0); setup_message(KEY_B, 3, 30); t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_skip_text(&g_cpu);
    off_text = (now_ns() - t0) / N;
    skip_text_set(1); t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_skip_text(&g_cpu);
    on_text = (now_ns() - t0) / N;
    gathering_spots_set(0); t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_gathering_spots(&g_cpu);
    off_gather = (now_ns() - t0) / N;
    gathering_spots_set(1); t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_gathering_spots(&g_cpu);
    on_gather = (now_ns() - t0) / N;
    canvass_grace_set(0); g_cpu.r[14] = 0x02171840u; t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_canvass_exchange(&g_cpu);
    off_canvass = (now_ns() - t0) / N;
    canvass_grace_set(1); t0 = now_ns();
    for (int i = 0; i < N; i++) wrap_canvass_exchange(&g_cpu);
    on_canvass = (now_ns() - t0) / N;
    printf("skip text wrap: on %.2f ns, off %.2f ns per call\n", on_text, off_text);
    printf("gathering spots wrap: on %.2f ns, off %.2f ns per call\n", on_gather, off_gather);
    printf("canvass grace wrap: on %.2f ns, off %.2f ns per call\n", on_canvass, off_canvass);

    if (g_fail) { printf("%d FAIL\n", g_fail); return 1; }
    printf("all OK\n");
    return 0;
}
