/* tests/coro: the game's thread switch (runtime/coro.h, runtime/threads.c)
 * on its own. The game's whole scheduling rides on one switch: every
 * OS_SaveContext/OS_LoadContext the recompiled SDK makes is a coro_switch,
 * and the ARM7 CPU itself is one more coroutine the ARM9 hops through
 * (threads.c: arm7_run/arm7_yield). The test drives the same shapes the
 * game does, and the checks catch the two classic switch bugs:
 *
 *   - callee-saved state lost across a switch: the coroutine keeps loop
 *     variables and doubles in the callee-saved registers (the
 *     compiler's choice, exactly what the switch must preserve) and
 *     re-reads them after a thousand switches;
 *   - stack drift: switching inside nested calls must return with the
 *     stack exactly where it was, or a long session walks off it - the
 *     test switches a hundred times inside recursion five deep.
 *
 * Builds and runs on the host (the ucontext path here) and for aarch64
 * (the arm switch: Android's bionic has no makecontext, so aarch64
 * carries its own - CI builds this test with the NDK and runs it under
 * qemu-aarch64, so the arm switch's first proof needs no device).
 * Run by tests/coro/run.sh; driven for aarch64 by the Android CI job.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "coro.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

static Coro g_main, g_worker, g_nested;

/* what the worker published, for the main to check */
static double g_expect[8];
static int g_phase;

static void worker(void) {
    /* eight doubles and eight integers held across the switches: the
     * compiler keeps these in d8-d15 and x19-x26, the exact set the
     * switch must save and restore */
    double d[8] = { 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5 };
    long a = 100, b = 200, c = 300, e = 400, f = 500, g = 600, h = 700, i = 800;
    unsigned n = 0;
    for (;;) {
        g_phase = 1;
        for (int k = 0; k < 8; k++) g_expect[k] = d[k] + n;
        g_expect[0] += (double)(a + b + c + e + f + g + h + i);
        coro_switch(&g_worker, &g_main);
        /* resumed: the state must be exactly what it was */
        CHECK(d[0] == 1.5 && d[1] == 2.5 && d[7] == 8.5);
        CHECK(a == 100 && b == 200 && c == 300 && e == 400 && f == 500 && g == 600 && h == 700 && i == 800);
        n++;
        if (n > 1000) { g_phase = 2; coro_switch(&g_worker, &g_main); }
    }
}

/* switch from inside recursion: the stack must come back exactly */
static int g_depth_sum;
static void nested(int depth) {
    int local = depth * 8;
    volatile char pad[64];
    pad[0] = (char)depth;
    if (depth > 0) nested(depth - 1);
    else coro_switch(&g_nested, &g_main);          /* from five calls deep */
    if (g_phase == 3) g_depth_sum += local + pad[0];
}
static void nested_driver(void) {
    g_phase = 3;
    for (int k = 0; k < 100; k++) nested(5);
    g_phase = 4;
    coro_switch(&g_nested, &g_main);
}

int main(void) {
    coro_init_main(&g_main);

    /* --- a new coroutine runs once, and its published state is right */
    memset(&g_worker, 0, sizeof g_worker);
    coro_create(&g_worker, worker, 64 * 1024);
    coro_switch(&g_main, &g_worker);
    CHECK(g_phase == 1);
    CHECK(g_expect[0] == 1.5 + 0 + 3600.0);
    CHECK(g_expect[1] == 2.5 && g_expect[7] == 8.5);

    /* --- the ping-pong: a thousand switches, the state held every time
     * (the checks run on the worker's side at every resume) */
    for (int i = 0; i < 1000; i++) coro_switch(&g_main, &g_worker);
    if (g_phase == 1) coro_switch(&g_main, &g_worker);   /* let it finish */
    CHECK(g_phase == 2);

    /* --- switching from nested calls: no stack drift, the locals whole */
    memset(&g_nested, 0, sizeof g_nested);
    coro_create(&g_nested, nested_driver, 64 * 1024);
    g_depth_sum = 0;
    for (int i = 0; i < 101; i++) coro_switch(&g_main, &g_nested);
    CHECK(g_phase == 4);
    
    CHECK(g_depth_sum == 13500);   /* 100 unwinds, each 9*(0+1+2+3+4+5) */

    /* --- the measured cost of one switch (the game's own scheduling
     * runs through this: every OS_SaveContext/OS_LoadContext pair, and
     * the ARM7 CPU hops through one more) */
    {
        enum { M = 1000000 };
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        double t0 = (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
        for (int i = 0; i < M; i++) coro_switch(&g_main, &g_worker);
        clock_gettime(CLOCK_MONOTONIC, &t);
        double per = ((double)t.tv_sec * 1e9 + (double)t.tv_nsec - t0) / M;   /* half of it back; the shape is what matters */
        printf("coro switch: %.1f ns per switch pair - the worker's own body between, as the game's threads have theirs\n", per * 2);
    }

    if (g_fail) { printf("%d check(s) failed\n", g_fail); return 1; }
    printf("coro harness: all checks passed (%s path)\n",
#if defined(_WIN32)
           "fiber"
#elif defined(__aarch64__)
           "aarch64"
#else
           "ucontext"
#endif
           );
    return 0;
}
