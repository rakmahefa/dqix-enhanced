/* tests/skip_intros: the Skip intros wrap (runtime/skip_intros.c) on its
 * own - what it writes and when, off versus on, and the cost of one pass.
 * The game is not here: a 0x180-byte window of its RAM stands in for the
 * two ctx bytes, and a counting stub for the recompiled boot sequence the
 * wrap chains into (the real proof on a ROM machine is REVIEW.md's
 * unblock row). Run by tests/skip_intros/run.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "skip_intros.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

/* the window the wrap may touch: ctx+0x7F6C (0x020FB344, the boot phase)
 * and ctx+0x7F72 (0x020FB4AA, the movie byte); anything outside fails the
 * harness, not just the test */
#define WIN_BASE 0x020FB340u
#define WIN_SIZE 0x180
static uint8_t g_win[WIN_SIZE];
static int g_reads, g_writes;

uint8_t mem_read8(uint32_t a) {
    CHECK(a - WIN_BASE < WIN_SIZE);
    g_reads++;
    return g_win[a - WIN_BASE];
}
void mem_write8(uint32_t a, uint8_t v) {
    CHECK(a - WIN_BASE < WIN_SIZE);
    g_writes++;
    g_win[a - WIN_BASE] = v;
}

static int g_orig_calls;
static Cpu g_cpu;
void wrap_skip_intros_orig(Cpu* c) { (void)c; g_orig_calls++; }

static void reset(void) {
    memset(g_win, 0, sizeof g_win);
    g_reads = g_writes = g_orig_calls = 0;
}

int main(void) {
    /* off: the fallback proof - nothing read, nothing written, only the
     * pass-through to the game's own boot sequence */
    reset();
    skip_intros_set(0);
    wrap_skip_intros(&g_cpu);
    CHECK(g_reads == 0 && g_writes == 0 && g_orig_calls == 1);
    CHECK(g_win[0x020FB344 - WIN_BASE] == 0 && g_win[0x020FB4AA - WIN_BASE] == 0);

    /* on, cold boot (phase 0): the phase becomes 1 (the soft reset the
     * game then completes itself), the movie byte set for main's compare */
    reset();
    skip_intros_set(1);
    wrap_skip_intros(&g_cpu);
    CHECK(g_orig_calls == 1);
    CHECK(g_win[0x020FB344 - WIN_BASE] == 1);
    CHECK(g_win[0x020FB4AA - WIN_BASE] == 1);
    CHECK(g_reads == 1 && g_writes == 2);

    /* on, soft reset (phase 5): the phase is left alone - the game is
     * already past the logos - and only the movie byte is set */
    reset();
    g_win[0x020FB344 - WIN_BASE] = 5;
    wrap_skip_intros(&g_cpu);
    CHECK(g_orig_calls == 1);
    CHECK(g_win[0x020FB344 - WIN_BASE] == 5);
    CHECK(g_win[0x020FB4AA - WIN_BASE] == 1);
    CHECK(g_writes == 1);

    /* the cost of one pass, on versus off - the number docs/PERF.md
     * carries; a boot runs the wrap once */
    enum { N = 1000000 };
    struct timespec t0, t1;
    double off_ns, on_ns;
    skip_intros_set(0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < N; i++) wrap_skip_intros(&g_cpu);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    off_ns = ((double)(t1.tv_sec - t0.tv_sec) * 1e9 + (double)(t1.tv_nsec - t0.tv_nsec)) / N;
    skip_intros_set(1);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < N; i++) wrap_skip_intros(&g_cpu);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    on_ns = ((double)(t1.tv_sec - t0.tv_sec) * 1e9 + (double)(t1.tv_nsec - t0.tv_nsec)) / N;
    printf("skip intros wrap: on %.2f ns, off %.2f ns per call\n", on_ns, off_ns);

    if (g_fail) { printf("%d FAIL\n", g_fail); return 1; }
    printf("all OK\n");
    return 0;
}
