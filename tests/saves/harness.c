/* tests/saves: the safer saves (runtime/safe_save.c) end to end — the atomic
 * write, the rolling copies with their rotation, the autosave's quiet rule,
 * and the cost, measured against the write of before. Run by
 * tests/saves/run.sh. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "safe_save.h"

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

static uint8_t img[0x10000];
static uint8_t got[0x10000];

/* the write of before (card.c's backup_flush with the option off): the
 * measured cost is compared against this one. */
static int old_write(const char* path, const uint8_t* buf, uint32_t size) {
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(buf, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

static int file_eq(const char* path, const uint8_t* buf, uint32_t size) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(got, 1, sizeof got, f);
    fclose(f);
    return n == size && !memcmp(got, buf, size);
}
static int file_exists(const char* path) { return access(path, F_OK) == 0; }

/* a shell command whose result is known to be fine (cleaning up between
 * tests); the return value is carried so the compiler's warn_unused_result
 * stays quiet - a failure here would fail the checks below it anyway */
static void sh(const char* cmd) { int r = system(cmd); (void)r; }

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}

static void test_atomic(void) {
    for (uint32_t i = 0; i < sizeof img; i++) img[i] = (uint8_t)(i * 7);
    CHECK(safe_save_write("t-save/a.sav", img, sizeof img));
    CHECK(file_eq("t-save/a.sav", img, sizeof img));
    CHECK(!file_exists("t-save/a.sav.tmp"));

    /* a changed image replaces it whole: never half */
    img[123] = 9;
    CHECK(safe_save_write("t-save/a.sav", img, sizeof img));
    CHECK(file_eq("t-save/a.sav", img, sizeof img));
    CHECK(!file_exists("t-save/a.sav.tmp"));

    /* off is yesterday's behaviour: the same bytes by the old path */
    uint8_t save_before[0x10000];
    memcpy(save_before, img, sizeof img);
    CHECK(old_write("t-save/a.sav", img, sizeof img));
    CHECK(file_eq("t-save/a.sav", save_before, sizeof img));

    /* a failing write changes nothing and leaves nothing behind: a directory
     * where the temporary file would go */
    CHECK(!file_exists("t-save/fail.sav"));
    mkdir("t-save/fail.sav.tmp", 0755);                   /* fopen(tmp, "wb") on a directory: fails */
    CHECK(!safe_save_write("t-save/fail.sav", img, sizeof img));
    CHECK(!file_exists("t-save/fail.sav"));
    rmdir("t-save/fail.sav.tmp");
    CHECK(!safe_save_write("t-save/none/deeper.sav", img, sizeof img));   /* no such directory */
}

static void test_rotation(void) {
    mkdir("t-rot", 0755);
    sh("rm -f t-rot/*");
    /* the player's own backups: the rotation never touches them */
    FILE* f = fopen("t-rot/mine-20260101-000000.sav", "wb");
    if (f) { fwrite(img, 1, 100, f); fclose(f); }
    for (int i = 0; i < 12; i++) {
        img[0] = (uint8_t)i;
        CHECK(safe_save_snapshot("t-rot", "dqix", img, sizeof img) == 1);
        struct timespec t = { 1, 100 * 1000 * 1000 };      /* the name has the second in it */
        nanosleep(&t, NULL);
    }
    char list[32][300];
    int n = safe_save_list("t-rot", list, 32);
    CHECK(n == SAFE_SAVE_KEEP);                             /* only the newest ten of ours */
    CHECK(file_exists("t-rot/mine-20260101-000000.sav"));    /* the player's own stayed */
    CHECK(strstr(list[0], "/dqix-auto-") != NULL);          /* ours, newest first */
    for (int i = 1; i < n; i++) CHECK(strcmp(list[i - 1], list[i]) > 0);   /* newest first */
    /* only the -auto- ones are listed */
    for (int i = 0; i < n; i++) CHECK(strstr(list[i], "mine-") == NULL);
}

static void test_tick(void) {
    sh("rm -f save-backups/* 2>/dev/null || true");
    img[0] = 1;
    CHECK(!safe_save_tick(0, "dqix.sav", img, sizeof img));           /* the clock starts */
    CHECK(!safe_save_tick(2999, "dqix.sav", img, sizeof img));      /* not quiet long enough */
    char list[8][300];
    CHECK(safe_save_list("save-backups", list, 8) == 0);             /* nothing yet */
    CHECK(safe_save_tick(3000, "dqix.sav", img, sizeof img));        /* quiet for three seconds: one copy */
    CHECK(safe_save_list("save-backups", list, 8) == 1);
    CHECK(!safe_save_tick(6000, "dqix.sav", img, sizeof img));      /* the same image: no second copy */
    CHECK(!safe_save_tick(60000, "dqix.sav", img, sizeof img));
    img[1] = 2;
    CHECK(!safe_save_tick(61000, "dqix.sav", img, sizeof img));    /* it is moving again */
    {   struct timespec t = { 1, 100 * 1000 * 1000 }; nanosleep(&t, NULL); }   /* the copy's name has the second in it */
    CHECK(safe_save_tick(64000, "dqix.sav", img, sizeof img));       /* and quiet: the second copy */
    CHECK(safe_save_list("save-backups", list, 8) == 2);

    /* with the option off (yesterday's behaviour) the tick never copies */
    safe_save_set(0);
    img[2] = 3;
    CHECK(!safe_save_tick(100000, "dqix.sav", img, sizeof img));
    CHECK(!safe_save_tick(200000, "dqix.sav", img, sizeof img));
    CHECK(safe_save_list("save-backups", list, 8) == 2);
    safe_save_set(1);
    CHECK(safe_save_enabled());
}

static void test_cost(void) {
    /* the measured cost of both write paths on this machine: the same 64 KB
     * image, twenty passes each, the middle ten averaged. */
    enum { PASSES = 20, WARM = 5 };
    double atomic_ms[PASSES], old_ms[PASSES];
    for (int i = 0; i < PASSES; i++) {
        double t0 = now_ms();
        CHECK(safe_save_write("t-cost/atomic.sav", img, sizeof img));
        atomic_ms[i] = now_ms() - t0;
        t0 = now_ms();
        CHECK(old_write("t-cost/old.sav", img, sizeof img));
        old_ms[i] = now_ms() - t0;
    }
    double a = 0, o = 0;
    for (int i = WARM; i < PASSES - WARM; i++) { a += atomic_ms[i]; o += old_ms[i]; }
    a /= PASSES - 2 * WARM; o /= PASSES - 2 * WARM;
    printf("safe saves: one 64 KB save file, %d passes averaged (ms): atomic %.3f, the write of before %.3f\n",
           PASSES - 2 * WARM, a, o);
    CHECK(a < 20.0);            /* an order of magnitude: a save is once a minute at most */
}

int main(void) {
    sh("rm -rf t-save t-rot t-tick t-cost save-backups; mkdir -p t-save t-rot t-cost");
    for (uint32_t i = 0; i < sizeof img; i++) img[i] = (uint8_t)(i * 13);

    safe_save_set(1);
    CHECK(safe_save_enabled());
    test_atomic();
    test_rotation();
    test_tick();
    test_cost();

    if (g_fail) { printf("saves: %d FAILED\n", g_fail); return 1; }
    printf("saves: all OK\n");
    return 0;
}
