/* The build's own ROM extractor, in C (runtime/rom_extract.h).
 *
 * The port of tools/extract_rom.py — byte for byte the same output
 * (the equivalence test proves it), so the Android launcher's prepared
 * workspace is the desktop build's own game folder. Also carries the
 * header check of tools/check-rom.py: the launcher names the game it
 * sees before it prepares the folder.
 *
 * Pure stdio and stdlib: no runtime state, no threads, no platform —
 * the host test compiles it alone, the payload carries it for the
 * launcher's JNI prepare, and a malformed ROM fails with a message
 * instead of a crash (a launcher's bad day is never a fatal one).
 */
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
#include <io.h>
__declspec(dllimport) int __stdcall MoveFileExA(const char *from, const char *to, unsigned long flags);
#else
#include <unistd.h>
#endif

#include "rom_extract.h"

/* ---------------------------------------------------------------- helpers */

static uint32_t u32(const uint8_t* b, size_t o) {
    return (uint32_t)b[o] | (uint32_t)b[o + 1] << 8 | (uint32_t)b[o + 2] << 16 | (uint32_t)b[o + 3] << 24;
}

static int fail(char* status, size_t n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status, n, fmt, ap);
    va_end(ap);
    return 1;
}

/* Nintendo's backward LZ ("BLZ"), the decompress half of extract_rom.py:
 * the footer gives the compressed length and how much bigger the result
 * is; decompression runs from the end to the start. Returns a malloc'd
 * buffer (the caller frees) and its length, or NULL when the walk runs
 * off the data. The identity case (extra == 0) returns a copy. */
static uint8_t* blz_decompress(const uint8_t* data, size_t len, size_t* out_len) {
    if (len < 8) return NULL;
    uint32_t top_hdr = u32(data, len - 8), extra = u32(data, len - 4);
    if (extra == 0) {                        /* stored as-is */
        uint8_t* out = malloc(len);
        if (out) memcpy(out, data, len);
        *out_len = len;
        return out;
    }
    uint32_t comp_len = top_hdr & 0xFFFFFFu, hdr_len = top_hdr >> 24;
    if (comp_len > len || hdr_len > len) return NULL;
    if ((size_t)extra > SIZE_MAX - len) return NULL;
    size_t total = len + extra;
    uint8_t* out = calloc(total, 1);         /* (the tail is zero unless the walk writes it) */
    if (!out) return NULL;
    memcpy(out, data, len);                  /* out[:len] == data */
    int64_t src = (int64_t)len - (int64_t)hdr_len;
    int64_t dst = (int64_t)total;
    int64_t stop = (int64_t)len - (int64_t)comp_len;
    while (src > stop) {
        src -= 1;
        uint8_t flags = data[src];
        for (int i = 0; i < 8; i++) {
            if (src <= stop) break;
            if (flags & 0x80) {
                if (src - 2 < stop) { free(out); return NULL; }
                src -= 2;
                unsigned pair = (unsigned)data[src] | (unsigned)data[src + 1] << 8;
                int n = (int)(pair >> 12) + 3;
                uint32_t disp = (pair & 0xFFF) + 3;
                for (int k = 0; k < n; k++) {
                    dst -= 1;
                    if (dst < stop || dst + disp >= (int64_t)total) { free(out); return NULL; }
                    out[dst] = out[dst + disp];
                }
            } else {
                src -= 1; dst -= 1;
                if (dst < stop || src < stop) { free(out); return NULL; }
                out[dst] = data[src];
            }
            flags = (uint8_t)((flags << 1) & 0xFF);
            if (dst <= stop) break;
        }
    }
    *out_len = total;
    return out;
}

static int mkdir_one(const char* path) {
    return (mkdir(path, 0777) == 0 || errno == EEXIST) ? 0 : -1;
}

static int mkdir_p(const char* path) {
    char buf[1024];
    if (snprintf(buf, sizeof buf, "%s", path) >= (int)sizeof buf) return -1;
    size_t n = strlen(buf);
    while (n > 1 && buf[n - 1] == '/') buf[--n] = 0;
    for (char* s = buf + 1; *s; s++)
        if (*s == '/') { *s = 0; if (mkdir_one(buf) != 0) return -1; *s = '/'; }
    return mkdir_one(buf);
}

/* mkdir(out_dir/sub) — the extraction's own three folders */
static int mkdir_concat(const char* dir, const char* sub) {
    char path[1024];
    if (snprintf(path, sizeof path, "%s/%s", dir, sub) >= (int)sizeof path) return -1;
    return mkdir_one(path);
}

/* write(dir/name, n bytes) — name may carry one subfolder (arm9/...).
 * Written to a temporary next to the target, flushed to the disk, then
 * renamed over it: an interrupted write leaves the old file or none, never
 * half a game file. */
static int write_file2(const char* dir, const char* name, const void* data, size_t n) {
    char path[1024], tmp[1100];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return -1;
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return -1;
    FILE* f = fopen(tmp, "wb");
    if (!f) return -1;
    int ok = n == 0 || fwrite(data, 1, n, f) == n;
    if (ok && fflush(f) != 0) ok = 0;
#ifdef _WIN32
    if (ok && _commit(_fileno(f)) != 0) ok = 0;
#else
    if (ok && fsync(fileno(f)) != 0) ok = 0;
#endif
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tmp); return -1; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, 1 | 8)) { remove(tmp); return -1; }
#else
    if (rename(tmp, path) != 0) { remove(tmp); return -1; }
#endif
    return 0;
}

/* A growing string, for the overlays table */
typedef struct { char* buf; size_t len, cap; } Str;
static int str_addf(Str* s, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int need = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (need < 0) return -1;
    if (s->len + (size_t)need + 1 > s->cap) {
        size_t cap = s->cap ? s->cap : 4096;
        while (s->len + (size_t)need + 1 > cap) cap *= 2;
        char* grown = realloc(s->buf, cap);
        if (!grown) return -1;
        s->buf = grown; s->cap = cap;
    }
    va_start(ap, fmt);
    int w = vsnprintf(s->buf + s->len, s->cap - s->len, fmt, ap);
    va_end(ap);
    if (w < 0) return -1;
    s->len += (size_t)w;
    return 0;
}

/* ----------------------------------------------------------------- the API */

/* The game-code check of tools/check-rom.py: the four header bytes, once
 * leading and trailing whitespace is stripped, must all be alphanumerics.
 * Returns the code (always NUL-terminated) or NULL when the field is
 * empty or not a game code. */
static const char* game_code(const uint8_t* rom, size_t len, char out[5]) {
    if (len < 0x160) return NULL;
    const uint8_t* c = rom + 0x0C;
    int first = 0, last = -1;
    for (int i = 0; i < 4; i++)
        if (!(c[i] == ' ' || c[i] == '\t' || c[i] == '\n' || c[i] == '\r')) { first = i; break; }
    if (first >= 4) return NULL;                       /* all whitespace */
    for (int i = 3; i >= 0; i--)
        if (!(c[i] == ' ' || c[i] == '\t' || c[i] == '\n' || c[i] == '\r')) { last = i; break; }
    int seen = 0;
    for (int i = first; i <= last; i++) {
        uint8_t ch = c[i];
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))) return NULL;
        out[seen++] = (char)ch;
    }
    out[seen] = 0;
    return out;
}

/* The nitrocode that ends the ARM9's module parameters (two LE words). */
static const uint8_t NITROCODE[8] = {0x21, 0x06, 0xC0, 0xDE, 0xDE, 0xC0, 0x06, 0x21};

static const uint8_t* find_nitrocode(const uint8_t* hay, size_t n) {
    if (n < 8) return NULL;
    for (size_t i = 0; i + 8 <= n; i++)
        if (memcmp(hay + i, NITROCODE, 8) == 0) return hay + i;
    return NULL;
}

typedef struct { uint32_t dest, size, bss; const uint8_t* data; } Block;

int rom_extract(const char* rom_path, const char* out_dir,
                char* status, size_t status_size) {
    /* ---- the ROM in, checked the way the build checks it ---- */
    FILE* f = fopen(rom_path, "rb");
    if (!f) return fail(status, status_size, "cannot read the ROM: %s", rom_path);
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return fail(status, status_size, "cannot read the ROM: %s", rom_path); }
    long fsz = ftell(f);
    if (fsz < 0 || (unsigned long)fsz > 0x40000000ul || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return fail(status, status_size, "cannot read the ROM: %s", rom_path);
    }
    size_t rom_len = (size_t)fsz;
    uint8_t* rom = malloc(rom_len ? rom_len : 1);
    if (!rom || (rom_len && fread(rom, 1, rom_len, f) != rom_len)) {
        free(rom); fclose(f);
        return fail(status, status_size, "cannot read the ROM: %s", rom_path);
    }
    fclose(f);

    char code[5];
    if (rom_len < 0x160) {                   /* the complete header check */
        free(rom);
        return fail(status, status_size,
                    "file is too small to contain a complete Nintendo DS header (%u of 352 bytes)",
                    (unsigned)rom_len);
    }
    if (!game_code(rom, rom_len, code)) {
        free(rom);
        return fail(status, status_size,
                    "the Nintendo DS game-code field is empty or invalid");
    }

    /* ---- the header ---- */
    uint32_t a9_off = u32(rom, 0x20), a9_entry = u32(rom, 0x24), a9_load = u32(rom, 0x28), a9_size = u32(rom, 0x2C);
    uint32_t a7_off = u32(rom, 0x30), a7_entry = u32(rom, 0x34), a7_load = u32(rom, 0x38), a7_size = u32(rom, 0x3C);
    uint32_t fat_off = u32(rom, 0x48), ovt_off = u32(rom, 0x50), ovt_size = u32(rom, 0x54);
    if (a9_size == 0 || a7_size == 0 || (uint64_t)a9_off + a9_size > rom_len || (uint64_t)a7_off + a7_size > rom_len) {
        free(rom);
        return fail(status, status_size, "the ROM's programs run past its end: not a DS ROM?");
    }

    /* ---- the ARM9: module parameters, then (maybe) BLZ, then autoload ---- */
    uint8_t* arm9 = malloc(a9_size);
    if (!arm9) { free(rom); return fail(status, status_size, "out of memory"); }
    memcpy(arm9, rom + a9_off, a9_size);
    const uint8_t* nitro = find_nitrocode(arm9, a9_size);
    if (!nitro || (size_t)(nitro - arm9) < 0x1C) {
        free(arm9); free(rom);
        return fail(status, status_size, "no ARM9 module parameters: not a DS ROM?");
    }
    size_t m = (size_t)(nitro - arm9);
    size_t p = m - 0x1C;
    uint32_t al_start = u32(arm9, p), al_end = u32(arm9, p + 4), al_data = u32(arm9, p + 8);
    uint32_t bss_start = u32(arm9, p + 12), bss_end = u32(arm9, p + 16), comp_end = u32(arm9, p + 20);
    uint32_t sdk = u32(arm9, p + 24);
    int compressed = comp_end != 0;
    if (compressed) {
        if (comp_end < a9_load || (uint64_t)comp_end - a9_load > a9_size) {
            free(arm9); free(rom);
            return fail(status, status_size, "the ARM9's compressed part is larger than the ARM9: not a DQIX ROM?");
        }
        size_t n = (size_t)(comp_end - a9_load), out_len = 0;
        uint8_t* dec = blz_decompress(arm9, n, &out_len);
        if (!dec) {
            free(arm9); free(rom);
            return fail(status, status_size, "the ARM9's compressed part did not decompress");
        }
        uint8_t* joined = malloc(out_len + (a9_size - n));
        if (!joined) { free(dec); free(arm9); free(rom); return fail(status, status_size, "out of memory"); }
        memcpy(joined, dec, out_len);
        memcpy(joined + out_len, arm9 + n, a9_size - n);
        free(dec);
        free(arm9);
        arm9 = joined;
        a9_size = (uint32_t)(out_len + (a9_size - n));
        arm9[p + 0x14] = arm9[p + 0x15] = arm9[p + 0x16] = arm9[p + 0x17] = 0;   /* as decompressed by the game */
    }
    if (al_start < a9_load || al_end < al_start || (uint64_t)al_end - a9_load > a9_size ||
        (uint64_t)al_data < a9_load || (uint64_t)al_data - a9_load > a9_size) {
        free(arm9); free(rom);
        return fail(status, status_size, "the ARM9's autoload table is malformed: not a DQIX ROM?");
    }

    /* the autoload blocks (ITCM, DTCM): one entry per 12 bytes, the data
     * packed after the entries (the Python's range stops at the last
     * whole entry; so does this loop) */
    size_t blocks_cap = 8, blocks_n = 0;
    Block* blocks = malloc(blocks_cap * sizeof *blocks);
    if (!blocks) { free(arm9); free(rom); return fail(status, status_size, "out of memory"); }
    size_t pos = (size_t)(al_data - a9_load);
    for (size_t e = (size_t)(al_start - a9_load); e + 12 <= (size_t)(al_end - a9_load); e += 12) {
        uint32_t dest = u32(arm9, e), size = u32(arm9, e + 4), bss = u32(arm9, e + 8);
        if ((uint64_t)pos + size > a9_size) {
            free(blocks); free(arm9); free(rom);
            return fail(status, status_size, "the ARM9's autoload blocks run past its data: not a DQIX ROM?");
        }
        if (blocks_n == blocks_cap) {
            blocks_cap *= 2;
            Block* grown = realloc(blocks, blocks_cap * sizeof *grown);
            if (!grown) { free(blocks); free(arm9); free(rom); return fail(status, status_size, "out of memory"); }
            blocks = grown;
        }
        blocks[blocks_n].dest = dest; blocks[blocks_n].size = size; blocks[blocks_n].bss = bss;
        blocks[blocks_n].data = arm9 + pos;
        blocks_n++;
        pos += size;
    }

    /* ---- name the game, the way the build's own check does ---- */
    Str note = {0};
    if (!strcmp(code, "YDQE")) {
        if (str_addf(&note, "Dragon Quest IX (USA)") != 0) goto oom;
    } else if (!strcmp(code, "YDQP")) {
        if (str_addf(&note, "Dragon Quest IX (Europe)") != 0) goto oom;
    } else if (!strcmp(code, "YDQJ")) {
        if (str_addf(&note, "Dragon Quest IX (Japan): unsupported region; attempting the build may fail") != 0) goto oom;
    } else {
        if (str_addf(&note, "Unknown game code '%s'; attempting the build as the legacy script did", code) != 0) goto oom;
    }

    /* ---- the folders ---- */
    if (mkdir_p(out_dir) != 0) {
        free(note.buf); free(blocks); free(arm9); free(rom);
        return fail(status, status_size, "cannot create the extraction folders in: %s", out_dir);
    }
    {
        const char* subs[] = {"arm9", "arm7", "arm9_overlays"};
        for (size_t i = 0; i < 3; i++)
            if (mkdir_concat(out_dir, subs[i]) != 0) {
                free(note.buf); free(blocks); free(arm9); free(rom);
                return fail(status, status_size, "cannot create the extraction folders in: %s", out_dir);
            }
    }

    /* ---- arm9/arm9.bin + arm9.yaml ---- */
    size_t static_len = (size_t)(al_data - a9_load);
    if (write_file2(out_dir, "arm9/arm9.bin", arm9, static_len) != 0) goto write_fail;
    {
        char yaml[1024];
        int w = snprintf(yaml, sizeof yaml,
            "base_address: %u\nentry_function: %u\nbuild_info: %zu\nautoload_callback: %u\n"
            "overlay_signatures: 0\nencrypted: false\ncompressed: %s\nbss_start: %u\nbss_end: %u\nsdk_version: %u\n",
            a9_load, a9_entry, p, u32(rom, 0x70), compressed ? "true" : "false", bss_start, bss_end, sdk);
        if (w < 0 || write_file2(out_dir, "arm9/arm9.yaml", yaml, (size_t)w) != 0) goto write_fail;
    }

    /* ---- the TCMs: the blocks of one TCM merged, in address order,
     *      the space between them zero (the game's own autoload leaves
     *      it: the earlier block's bss, then untouched memory) ---- */
    size_t* order = malloc((blocks_n ? blocks_n : 1) * sizeof *order);
    if (!order) goto oom;
    for (int tcm_i = 0; tcm_i < 2; tcm_i++) {
        const char* name = tcm_i == 0 ? "itcm" : "dtcm";
        /* blocks elsewhere in main RAM (a ROM hack's resident code) are not recompiled */
        uint32_t lo = tcm_i == 0 ? 0 : 0x027E0000, hi = tcm_i == 0 ? 0x02000000 : 0xFFFFFFFFu;
        size_t order_n = 0;
        for (size_t i = 0; i < blocks_n; i++)
            if (blocks[i].dest >= lo && blocks[i].dest < hi) order[order_n++] = i;
        for (size_t i = 1; i < order_n; i++) {          /* by address (stable) */
            size_t v = order[i], j = i;
            while (j > 0 && blocks[order[j - 1]].dest > blocks[v].dest) { order[j] = order[j - 1]; j--; }
            order[j] = v;
        }
        if (order_n == 0) continue;
        uint32_t base = blocks[order[0]].dest;
        /* the merged TCM spans to the highest block's end — gaps included */
        size_t merged_len = 0;
        for (size_t i = 0; i < order_n; i++) {
            size_t end = (size_t)(blocks[order[i]].dest - base) + blocks[order[i]].size;
            if (end > merged_len) merged_len = end;
        }
        uint8_t* merged = calloc(merged_len + 1, 1);
        if (!merged) { free(order); goto oom; }
        size_t fill = 0;
        for (size_t i = 0; i < order_n; i++) {
            const Block* blk = &blocks[order[i]];
            if ((size_t)(blk->dest - base) < fill) {    /* overlap */
                uint32_t at = blk->dest;
                free(merged); free(order);
                free(note.buf); free(blocks); free(arm9); free(rom);
                return fail(status, status_size, "%s: autoload blocks overlap at %08x", name, at);
            }
            memset(merged + fill, 0, (size_t)(blk->dest - base) - fill);
            fill = (size_t)(blk->dest - base);
            memcpy(merged + fill, blk->data, blk->size);
            fill += blk->size;
        }
        uint32_t bss = blocks[order[order_n - 1]].bss;
        if (order_n > 1 && str_addf(&note, "\n%s: %zu autoload blocks merged (%08x-%08x)",
                                    name, order_n, base, base + (uint32_t)fill + bss) != 0) {
            free(merged); free(order); goto oom;
        }
        char nm[32];
        snprintf(nm, sizeof nm, "arm9/%s.bin", name);
        int bad = write_file2(out_dir, nm, merged, fill);
        free(merged);
        if (bad) { free(order); goto write_fail; }
        {
            char yaml[512];
            int w = snprintf(yaml, sizeof yaml,
                "base_address: %u\ncode_size: %zu\nbss_size: %u\nkind: %s\n",
                base, fill, bss, tcm_i == 0 ? "Itcm" : "Dtcm");
            snprintf(nm, sizeof nm, "arm9/%s.yaml", name);
            if (w < 0 || write_file2(out_dir, nm, yaml, (size_t)w) != 0) { free(order); goto write_fail; }
        }
    }
    free(order);

    /* ---- arm7 ---- */
    if (write_file2(out_dir, "arm7/arm7.bin", rom + a7_off, a7_size) != 0) goto write_fail;
    {
        char yaml[512];
        int w = snprintf(yaml, sizeof yaml,
            "base_address: %u\nentry_function: %u\nbuild_info: 0\nautoload_callback: %u\n",
            a7_load, a7_entry, u32(rom, 0x74));
        if (w < 0 || write_file2(out_dir, "arm7/arm7.yaml", yaml, (size_t)w) != 0) goto write_fail;
    }

    /* ---- the ARM9 overlays, the table the runtime reads at boot ---- */
    if (ovt_size % 32 != 0 || (uint64_t)ovt_off + ovt_size > rom_len) {
        free(note.buf); free(blocks); free(arm9); free(rom);
        return fail(status, status_size, "the overlay table is malformed: not a DQIX ROM?");
    }
    {
        Str yaml = {0};
        if (str_addf(&yaml, "table_signed: false\noverlays:\n") != 0) { free(yaml.buf); goto oom; }
        for (size_t i = 0; i < ovt_size / 32; i++) {
            const uint8_t* t = rom + ovt_off + 32 * i;
            uint32_t oid = u32(t, 0), ram = u32(t, 4), size = u32(t, 8), bss = u32(t, 12);
            uint32_t ctor_s = u32(t, 16), ctor_e = u32(t, 20), fid = u32(t, 24), flags = u32(t, 28);
            int comp = (int)(flags >> 24 & 1);
            const uint8_t* data = NULL;
            size_t data_len = 0;
            uint8_t* dec = NULL;
            if ((uint64_t)fat_off + 8ull * fid + 8 > rom_len) {
                free(yaml.buf); free(note.buf); free(blocks); free(arm9); free(rom);
                return fail(status, status_size, "overlay %u's file entry runs past the ROM's end", oid);
            }
            uint32_t fstart = u32(rom, fat_off + 8 * fid), fend = u32(rom, fat_off + 8 * fid + 4);
            if (fend < fstart || (uint64_t)fend > rom_len) {
                free(yaml.buf); free(note.buf); free(blocks); free(arm9); free(rom);
                return fail(status, status_size, "overlay %u's file runs past the ROM's end", oid);
            }
            if (comp) {
                size_t out_len = 0;
                uint32_t flen = flags & 0xFFFFFF;
                if (flen > fend - fstart) {
                    free(yaml.buf); free(note.buf); free(blocks); free(arm9); free(rom);
                    return fail(status, status_size, "overlay %u's compressed part runs past its file", oid);
                }
                dec = blz_decompress(rom + fstart, flen, &out_len);
                if (!dec) {
                    free(yaml.buf); free(note.buf); free(blocks); free(arm9); free(rom);
                    return fail(status, status_size, "overlay %u did not decompress", oid);
                }
                data = dec;
                data_len = out_len;
            } else {
                data = rom + fstart;
                data_len = (size_t)(fend - fstart);
            }
            if (data_len < size) {
                free(dec); free(yaml.buf); free(note.buf); free(blocks); free(arm9); free(rom);
                return fail(status, status_size, "overlay %u is shorter than its header says", oid);
            }
            char nm[16];
            snprintf(nm, sizeof nm, "ov%03u.bin", oid);
            char sub[64];
            snprintf(sub, sizeof sub, "arm9_overlays/%s", nm);
            int bad = write_file2(out_dir, sub, data, size);
            free(dec);
            if (bad) { free(yaml.buf); goto write_fail; }
            if (str_addf(&yaml,
                    "- id: %u\n  base_address: %u\n  code_size: %u\n  bss_size: %u\n"
                    "  ctor_start: %u\n  ctor_end: %u\n  file_id: %u\n  compressed: %s\n"
                    "  signed: %s\n  file_name: %s\n",
                    oid, ram, size, bss, ctor_s, ctor_e, fid,
                    comp ? "true" : "false", (flags >> 25 & 1) ? "true" : "false", nm) != 0) {
                free(yaml.buf); goto oom;
            }
        }
        int bad = write_file2(out_dir, "arm9_overlays/overlays.yaml", yaml.buf ? yaml.buf : "", yaml.len);
        free(yaml.buf);
        if (bad) goto write_fail;
    }

    if (str_addf(&note,
                 "\nextracted ARM9 (%zu bytes, %zu autoload blocks), ARM7 (%u bytes), %u overlays",
                 static_len, blocks_n, a7_size, ovt_size / 32) != 0)
        goto oom;

    /* ---- the status: the same lines the build prints ---- */
    snprintf(status, status_size, "%.*s", (int)(note.len < status_size - 1 ? note.len : status_size - 1),
             note.buf ? note.buf : "");
    free(note.buf);
    free(blocks);
    free(arm9);
    free(rom);
    return 0;

write_fail:
    free(note.buf);
    free(blocks);
    free(arm9);
    free(rom);
    return fail(status, status_size, "cannot write the extraction into: %s", out_dir);
oom:
    free(note.buf);
    free(blocks);
    free(arm9);
    free(rom);
    return fail(status, status_size, "out of memory");
}
