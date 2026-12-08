/* Safer saves: M4.4 of the milestone plan, recreated here (DQIX-Modern ships
 * autosave with backups). What it changes, measured small, and provable:
 *
 *   the write   card.c's backup_flush wrote the save with fopen("wb") — a
 *               truncate and a write, so a crash or a power cut in the
 *               middle destroyed the only copy. Now (with the option on) the
 *               image goes to a temporary file that is flushed to the disk
 *               and then renamed over the save in one step: the file on the
 *               disk is always a complete save, the old one or the new one.
 *   the copies  the game keeps its own 64 KB redundancy, but both halves
 *               live in the same file. With the option on, every save the
 *               game writes is also copied to save-backups/ (the newest ten
 *               of these automatic copies kept), and Game > Save file >
 *               Roll back restores any of them (checked as a Dragon Quest IX
 *               save first, the same test the Import uses).
 *   the timing  no snapshot while the image is still moving: the autosave
 *               waits for three quiet seconds after the game finished
 *               writing, so no half-written state is ever copied.
 *
 * Off (the default while the feature is experimental): every byte of
 * behaviour is the option's own — card.c and the frontend take yesterday's
 * write path untouched. tests/saves drives all of it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "safe_save.h"

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <io.h>
#define SSAFE_MKDIR(p) _mkdir(p)
#ifdef _MSC_VER
#define fileno _fileno
#endif
#else
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#define SSAFE_MKDIR(p) mkdir(p, 0755)
#endif

static int g_on;

void safe_save_set(int on) { g_on = on != 0; }
int safe_save_enabled(void) { return g_on; }

/* ---------------------------------------------------------------- the atomic write */
int safe_save_write(const char* path, const uint8_t* buf, uint32_t size) {
    if (!path || !path[0]) return 0;
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE* f = fopen(tmp, "wb");
    if (!f) return 0;
    size_t wrote = fwrite(buf, 1, size, f);
    if (wrote != size || fflush(f) != 0) { fclose(f); remove(tmp); return 0; }
#ifdef _WIN32
    if (_commit(_fileno(f)) != 0) { fclose(f); remove(tmp); return 0; }
#else
    if (fsync(fileno(f)) != 0) { fclose(f); remove(tmp); return 0; }
#endif
    if (fclose(f) != 0) { remove(tmp); return 0; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) { remove(tmp); return 0; }
#else
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
#endif
    return 1;
}

/* ---------------------------------------------------------------- the rolling copies */
/* The automatic copies: "<stem>-auto-YYYYMMDD-HHMMSS.sav" — the "-auto-"
 * marks them as ours to rotate away; everything else in save-backups (the
 * player's exports, emptied slots, the copies Roll back itself makes) is the
 * player's and is never touched. */
static int is_auto_name(const char* name) { return strstr(name, "-auto-") != NULL; }

static void snapshot_name(const char* stem, char* out, size_t n) {
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    if (!t) { snprintf(out, n, "%s-auto.sav", stem); return; }
    snprintf(out, n, "%s-auto-%04d%02d%02d-%02d%02d%02d.sav", stem,
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
}

/* The names in dir (a flat folder), sorted: the newest name sorts last with
 * the fixed timestamp format. Returns how many. */
static int list_dir(const char* dir, char out[][300], int max) {
    int n = 0;
#ifdef _WIN32
    char pat[1100]; snprintf(pat, sizeof pat, "%s\\*", dir);
    struct _finddata_t fd; intptr_t h = _findfirst(pat, &fd);
    if (h == -1) return 0;
    do {
        if (fd.name[0] != '.' && n < max) snprintf(out[n++], 300, "%s", fd.name);
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
#else
#include <dirent.h>
    DIR* d = opendir(dir);
    if (!d) return 0;
    struct dirent* e;
    while ((e = readdir(d)) && n < max) {
        if (e->d_name[0] == '.') continue;
        snprintf(out[n++], 300, "%s", e->d_name);
    }
    closedir(d);
#endif
    for (int i = 1; i < n; i++)                     /* insertion sort: names are few */
        for (int j = i; j > 0 && strcmp(out[j - 1], out[j]) > 0; j--) {
            char t[300]; memcpy(t, out[j - 1], 300);
            memcpy(out[j - 1], out[j], 300); memcpy(out[j], t, 300);
        }
    return n;
}

static int is_save_len(const char* name) {
    size_t l = strlen(name);
    return l > 4 && !strcmp(name + l - 4, ".sav");
}

int safe_save_list(const char* dir, char out[][300], int max) {
    char names[128][300];
    int n = list_dir(dir, names, 128), found = 0;
    for (int i = n - 1; i >= 0 && found < max; i--)          /* newest first */
        if (is_auto_name(names[i]) && is_save_len(names[i])) {
            snprintf(out[found++], 300, "%s/%s", dir, names[i]);
        }
    return found;
}

/* Keep the newest KEEP automatic copies, delete the older ones. Returns how
 * many were deleted. */
static int rotate(const char* dir) {
    char names[128][300];
    int n = list_dir(dir, names, 128), auto_n = 0, deleted = 0;
    for (int i = n - 1; i >= 0; i--) {                       /* newest first */
        if (!is_auto_name(names[i]) || !is_save_len(names[i])) continue;
        auto_n++;
        if (auto_n > SAFE_SAVE_KEEP) {
            char path[700]; snprintf(path, sizeof path, "%s/%s", dir, names[i]);
            if (remove(path) == 0) deleted++;
        }
    }
    return deleted;
}

int safe_save_snapshot(const char* dir, const char* stem, const uint8_t* img, uint32_t size) {
    SSAFE_MKDIR(dir);
    char name[300]; snapshot_name(stem, name, sizeof name);
    char path[700]; snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!safe_save_write(path, img, size)) return -1;
    rotate(dir);
    return 1;
}

/* ---------------------------------------------------------------- the autosave */
/* The image the game holds stops moving for three seconds, and differs from
 * the last copy made: one snapshot. (Only called with the option on, so the
 * memcmp costs nothing to anyone else.) */
static uint8_t g_last[1 << 20];                              /* the image as it last settled */
static uint32_t g_last_size;
static int g_have_last;
static uint64_t g_stable_ms;                                 /* when the image last changed */
static uint8_t g_saved[1 << 20];                             /* the image as last copied */
static uint32_t g_saved_size;
static int g_have_saved;

int safe_save_tick(uint64_t now_ms, const char* path, const uint8_t* img, uint32_t size) {
    if (!g_on || !img || !path || !path[0] || !size || size > sizeof g_last) return 0;
    if (!g_have_last || g_last_size != size || memcmp(img, g_last, size) != 0) {
        memcpy(g_last, img, size); g_last_size = size; g_have_last = 1;
        g_stable_ms = now_ms;
        return 0;                                            /* it is moving: wait */
    }
    if (now_ms - g_stable_ms < 3000) return 0;               /* not quiet for three seconds yet */
    if (g_have_saved && g_saved_size == size && memcmp(img, g_saved, size) == 0) return 0;
    /* the file name it goes under: the save's own stem (dqix, dqix-slot2, ...) */
    const char* slash1 = strrchr(path, '/'), *slash2 = strrchr(path, '\\');
    const char* slash = slash1 > slash2 ? slash1 : slash2;
    char stem[300]; snprintf(stem, sizeof stem, "%s", slash ? slash + 1 : path);
    char* dot = strrchr(stem, '.');
    if (dot && dot != stem) *dot = 0;
    if (safe_save_snapshot("save-backups", stem, img, size) < 0) return 0;
    memcpy(g_saved, img, size); g_saved_size = size; g_have_saved = 1;
    return 1;
}
