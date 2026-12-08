/* tests/journal: the Journal (runtime/journal.c) end to end, without the
 * game — a crafted save image (the save editor's layout), a crafted ROM
 * image (the name and recipe files built the way the DQIX wiki documents the
 * real ones), and a scripted window (mod_ui.h). Run by tests/journal/run.sh.
 *
 * What it proves:
 *   the save layer   the adventure is found (first valid half), the party
 *                    in order with names, vocations, levels and revocations,
 *                    the quest states and their counts, the records, the bag
 *                    and the per-item counts;
 *   the cartridge    the name files and the recipe table are read out of the
 *                    NitroFS through the GPC2 archives, in the language the
 *                    game is set to, and the recipes' ingredients match the
 *                    bag ("can make" / "need n of m");
 *   the screens      the pages walk under a scripted ModUi — home, party,
 *                    quests and their states, alchemy and a recipe's
 *                    ingredients, items, records — and nothing waits;
 *   the fallback     with no ROM at all the journal still works, in numbers
 *                    (the names fall back to the item and quest numbers).
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nds.h"
#include "journal.h"
#include "mod_ui.h"

/* ---- what journal.c needs from the emulator (the harness provides) */
uint8_t* g_rom; size_t g_rom_size;
int g_fw_language = 1;
static uint8_t g_save[0x10000];
const uint8_t* backup_image(uint32_t* size) { *size = sizeof g_save; return g_save; }

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)
static int streq(const char* a, const char* b) { return a && b && !strcmp(a, b); }

/* ---------------------------------------------------------------- helpers */
static uint32_t crc32_buf(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static uint32_t crc32_str(const char* s) { return crc32_buf((const uint8_t*)s, strlen(s)); }
static void w32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
static void w16(uint8_t* p, uint16_t v) { memcpy(p, &v, 2); }

/* ---------------------------------------------------------------- the crafted save
 * One 64 KB image; the caller fills the first half as an adventure and then
 * calls save_fix (the magic and the three CRC-32s). */
static void save_fix(uint8_t* img) {
    memcpy(img, "DRAGON QUEST IX", 15);
    w32(img + 16, crc32_buf(img + 20, 16));
    w32(img + 36, crc32_buf(img + 40, 92));
    w32(img + 132, crc32_buf(img + 136, 28644 - 136));
}
static void set_member(uint8_t* slot, int n, const char* name, int vocation, int level, int revoc) {
    uint8_t* rec = slot + 136 + 572 * (size_t)n;
    memset(rec, 0, 572);
    memcpy(rec + 320, name, strlen(name));
    rec[80] = (uint8_t)vocation;
    rec[2 + vocation] = (uint8_t)level;
    rec[15 + vocation] = (uint8_t)revoc;
}
static void set_quest(uint8_t* slot, int id, int state) {
    uint8_t* b = slot + 12300 + id / 2;
    int shift = (id & 1) * 4;
    *b = (uint8_t)((*b & (0xF0 >> shift)) | (state << shift));
}
static void set_bag(uint8_t* slot, int kind, int idx, int id, int count) {
    static const uint32_t IDS[10] = { 7664, 8120, 8664, 8760, 9144, 9336, 9624, 9784, 10008, 11164 };
    static const uint32_t CNT[10] = { 7968, 10136, 10408, 10456, 10648, 10744, 10888, 10968, 11080, 11352 };
    w16(slot + IDS[kind] + 2u * (uint32_t)idx, (uint16_t)id);
    slot[CNT[kind] + (uint32_t)idx] = (uint8_t)count;
}
static void bag_clear(uint8_t* slot) {                       /* every kind's array: 0xFFFF = empty */
    static const uint32_t IDS[10] = { 7664, 8120, 8664, 8760, 9144, 9336, 9624, 9784, 10008, 11164 };
    static const int NUM[10] = { 146, 268, 45, 183, 85, 132, 78, 101, 52, 88 };
    for (int k = 0; k < 10; k++) for (int i = 0; i < NUM[k]; i++) w16(slot + IDS[k] + 2u * (uint32_t)i, 0xFFFF);
}

/* ---------------------------------------------------------------- the crafted ROM
 * A NitroFS with the four files the journal reads, each a GPC2 archive or a
 * tagged table exactly as the DQIX wiki documents them. */
static uint8_t rom[512 * 1024];
static uint32_t fat_start[8], fat_end[8], g_nfile;

/* a builder for one tagged data table (the wiki's Tagged-Data-Table page) */
typedef struct { uint8_t* b; uint32_t p; } Tbl;
static void tbl_begin(Tbl* t) {
    t->b = calloc(1, 64 * 1024);
    t->p = 16;                                   /* header: 4 words, then the records */
}
static void tbl_rec(Tbl* t, uint16_t tag, const int32_t* values, int n) {
    uint32_t tb = ((uint32_t)n * 2 + 7) / 8, hdr = ((3 + tb + 3) / 4) * 4;
    memset(t->b + t->p, 0xFF, hdr);               /* (the type-bits area, never read) */
    t->b[t->p] = (uint8_t)(tag & 0xFF); t->b[t->p + 1] = (uint8_t)(tag >> 8);
    t->b[t->p + 2] = (uint8_t)n;
    for (int i = 0; i < n; i++) w32(t->b + t->p + hdr + 4u * (uint32_t)i, (uint32_t)values[i]);
    t->p += hdr + 4u * (uint32_t)n;
}
static void tbl_end(Tbl* t) {
    w32(t->b, t->p / 4);                          /* instruction count (the header's first word) */
    w32(t->b + 4, t->p);                          /* the string table starts after the records */
    w32(t->b + 8, 0);
    w32(t->b + 12, 0);
}

/* a GPC2 archive of n members, built the way the DQIX wiki documents them
 * (the shape tools/cheats/rom_text.py reads): the header (count, version 5,
 * the name table's offset in words at +8, the data region's at +0xA, the
 * entry table's size at +0xC), the entry table plainly at +0x18 sorted by
 * the members' CRC-32s, the name table as a region, and each member a
 * region of the data region (uncompressed: codec 0). */
static uint8_t* gpc2_build(const char* const names[], const uint8_t* const data[], const uint32_t len[], int n, uint32_t* out_len) {
    uint32_t etab_off = 0x18, etab_bytes = 12u * (uint32_t)n;
    uint32_t name_off = etab_off + etab_bytes;      /* the plain entry table fills the space up to the name table */
    uint32_t names_bytes = 0;
    for (int i = 0; i < n; i++) names_bytes += (uint32_t)strlen(names[i]) + 1;
    uint32_t name_region = 4 + (names_bytes + 3) / 4 * 4;   /* a region's prefix, then word aligned */
    uint32_t data_off = name_off + name_region;
    uint32_t total = data_off;
    for (int i = 0; i < n; i++) total += 4 + (len[i] + 3) / 4 * 4;
    uint8_t* g = calloc(1, total);
    memcpy(g, "GPC2", 4);
    w16(g + 4, (uint16_t)n);                        /* the 12-bit count (the high nibble of byte 5: zero) */
    w16(g + 6, 5);                                   /* version */
    w16(g + 8, (uint16_t)(name_off / 4));            /* the name table, in words */
    w16(g + 0xA, (uint16_t)(data_off / 4));         /* the data region, in words */
    w16(g + 0xC, (uint16_t)(etab_bytes / 4));       /* the entry table's size, in words */
    /* the entry table: sorted by the CRC-32s, with the members' offsets in
     * words (from the data region) and their whole stored lengths */
    {
        uint32_t crc[8], at = data_off, noff[8];
        uint32_t sofar = 0;
        for (int i = 0; i < n; i++) { crc[i] = crc32_str(names[i]); noff[i] = sofar; sofar += (uint32_t)strlen(names[i]) + 1; }
        int order[8]; for (int i = 0; i < n; i++) order[i] = i;
        for (int i = 1; i < n; i++)                  /* insertion sort by CRC */
            for (int j = i; j > 0 && crc[order[j - 1]] > crc[order[j]]; j--) { int t = order[j - 1]; order[j - 1] = order[j]; order[j] = t; }
        uint32_t mem_at[8];
        for (int k = 0; k < n; k++) { int i = order[k]; mem_at[i] = at; at += 4 + (len[i] + 3) / 4 * 4; }
        for (int k = 0; k < n; k++) {
            int i = order[k];
            uint32_t stored = 4 + (len[i] + 3) / 4 * 4;
            w32(g + etab_off + 12u * (uint32_t)k, crc[i]);
            w32(g + etab_off + 12u * (uint32_t)k + 4, ((mem_at[i] - data_off) / 4) | ((noff[i] & 0xFF) << 24));
            w32(g + etab_off + 12u * (uint32_t)k + 8, stored | ((noff[i] >> 8) << 24));
        }
        /* the name table: a region of the names, NUL separated */
        w32(g + name_off, names_bytes << 3);
        for (int i = 0; i < n; i++) memcpy(g + name_off + 4 + noff[i], names[i], strlen(names[i]) + 1);
        /* the members, each a region */
        for (int i = 0; i < n; i++) {
            w32(g + mem_at[i], len[i] << 3);         /* codec 0: stored, the size in the prefix */
            memcpy(g + mem_at[i] + 4, data[i], len[i]);
        }
    }
    *out_len = total;
    return g;
}

/* a name table (itemname_XX.nat): count, then 16 bytes an item (name offset,
 * plural offset, grammar, the item number), then the texts */
static uint8_t* nat_build(const char* const names[], const int ids[], int n, uint32_t* out) {
    uint32_t pool = 4 + 16u * (uint32_t)n, at = 0;
    uint32_t offs[16];
    for (int i = 0; i < n; i++) { offs[i] = at; at += (uint32_t)strlen(names[i]) + 1; }
    uint8_t* b = calloc(1, pool + at + 4);
    w32(b, (uint32_t)n);
    for (int i = 0; i < n; i++) {
        w32(b + 4 + 16u * (uint32_t)i, offs[i]);
        w32(b + 4 + 16u * (uint32_t)i + 4, offs[i]);
        w32(b + 4 + 16u * (uint32_t)i + 8, 0);
        w32(b + 4 + 16u * (uint32_t)i + 12, (uint32_t)ids[i]);
        memcpy(b + pool + offs[i], names[i], strlen(names[i]) + 1);
    }
    *out = pool + at;
    return b;
}

/* the NitroFS: four files under data/prm and data/bin */
static void rom_file_add(const uint8_t* data, uint32_t len) {
    static uint32_t at = 0x400;
    fat_start[g_nfile] = at;
    memcpy(rom + at, data, len);
    at += (len + 3) / 4 * 4;
    fat_end[g_nfile] = at;
    g_nfile++;
}
static void rom_build(void) {
    /* data/prm/itemname.gp2: the item names, in English */
    {
        static const char* const NAMES[] = { "warrior<1>s sword", "soldier<1>s sword", "iron ore", "lava lump" };
        static const int IDS[] = { 20000, 20010, 20003, 20004 };
        uint32_t n; uint8_t* nat = nat_build(NAMES, IDS, 4, &n);
        static const char* const M[] = { "itemname_en.nat" };
        const uint8_t* const D[] = { nat };
        const uint32_t L[] = { n };
        uint32_t g; uint8_t* arc = gpc2_build(M, D, L, 1, &g);
        rom_file_add(arc, g);
        free(nat); free(arc);
    }
    /* data/prm/questmsg.gp2: the quest names (string 0 of each record) */
    {
        Tbl t; tbl_begin(&t);
        static const int32_t MSG[] = { 11, 15, 20, 25, 26 };
        static const char* const NAMES[] = { "one good turn", "wings of love", "battering betterflies", "eggstreme sports", "the real thing" };
        uint32_t at = 0, offs[5];
        for (int i = 0; i < 5; i++) {
            int32_t v[13]; memset(v, 0, sizeof v);
            v[0] = MSG[i];
            offs[i] = at;
            v[1] = (int32_t)at;                  /* the name's offset in the string table */
            at += (uint32_t)strlen(NAMES[i]) + 1;
            tbl_rec(&t, 0x67, v, 13);
        }
        tbl_end(&t);
        w32(t.b + 8, at);                         /* the string table's size */
        w32(t.b + 12, 5);                        /* and its count */
        t.b = realloc(t.b, t.p + at + 4);
        for (int i = 0; i < 5; i++) memcpy(t.b + t.p + offs[i], NAMES[i], strlen(NAMES[i]) + 1);
        uint32_t total = t.p + at;
        static const char* const M[] = { "questmsg_en.bin" };
        const uint8_t* const D[] = { t.b };
        const uint32_t L[] = { total };
        uint32_t g; uint8_t* arc = gpc2_build(M, D, L, 1, &g);
        rom_file_add(arc, g);
        free(t.b); free(arc);
    }
    /* data/bin/questidtbl.bin: internal quest number -> questmsg number */
    {
        Tbl t; tbl_begin(&t);
        static const int32_t MAP[][2] = { { 1, 11 }, { 5, 15 }, { 10, 20 }, { 15, 25 }, { 16, 26 } };
        for (int i = 0; i < 5; i++) tbl_rec(&t, 0x68, MAP[i], 2);
        tbl_end(&t);
        rom_file_add(t.b, t.p);
        free(t.b);
    }
    /* data/bin/recipe.gp2: three recipes */
    {
        Tbl t; tbl_begin(&t);
        static const int32_t R[][8] = {
            { 1, 20000, 20003, 1, 20004, 1, 0, 0 },          /* 1x iron ore + 1x lava lump => warrior's sword */
            { 2, 20010, 20003, 3, 0, 0, 0, 0 },               /* 3x iron ore => soldier's sword */
            { 3, 20010, 20003, 9, 20004, 1, 0, 0 },           /* 9x iron ore + 1x lava lump => soldier's sword */
        };
        for (int i = 0; i < 3; i++) {
            int32_t v[20]; memset(v, 0, sizeof v);
            memcpy(v, R[i], sizeof R[i]);
            tbl_rec(&t, 0x67, v, 20);
        }
        tbl_end(&t);
        static const char* const M[] = { "recipe_en.bin" };
        const uint8_t* const D[] = { t.b };
        const uint32_t L[] = { t.p };
        uint32_t g; uint8_t* arc = gpc2_build(M, D, L, 1, &g);
        rom_file_add(arc, g);
        free(t.b); free(arc);
    }

    /* the NitroFS tables: four directories (root, data, prm, bin) and their
     * name lists; the FAT. Files 0,1 in prm, 2,3 in bin. */
    uint32_t fnt = 0x100, fat = 0x200;
    uint8_t dirs[32]; memset(dirs, 0, sizeof dirs);
    uint8_t lists[256]; uint32_t lp = 0;
    uint32_t list_root, list_data, list_prm, list_bin;
    list_root = lp; lp += 1 + 4 + 2 + 1;          /* [0x84]"data" 0xF001, 0x00 */
    list_data = lp; lp += (1 + 3 + 2) + (1 + 3 + 2) + 1;
    list_prm = lp; lp += (1 + 12) + (1 + 12) + 1;
    list_bin = lp; lp += (1 + 14) + (1 + 10) + 1;
    lp = 0;
    lists[lp++] = (uint8_t)(0x80 | 4); memcpy(lists + lp, "data", 4); lp += 4; w16(lists + lp, 0xF001); lp += 2; lists[lp++] = 0;
    lists[lp++] = (uint8_t)(0x80 | 3); memcpy(lists + lp, "prm", 3); lp += 3; w16(lists + lp, 0xF002); lp += 2;
    lists[lp++] = (uint8_t)(0x80 | 3); memcpy(lists + lp, "bin", 3); lp += 3; w16(lists + lp, 0xF003); lp += 2; lists[lp++] = 0;
    lists[lp++] = 12; memcpy(lists + lp, "itemname.gp2", 12); lp += 12;
    lists[lp++] = 12; memcpy(lists + lp, "questmsg.gp2", 12); lp += 12; lists[lp++] = 0;
    lists[lp++] = 14; memcpy(lists + lp, "questidtbl.bin", 14); lp += 14;
    lists[lp++] = 10; memcpy(lists + lp, "recipe.gp2", 10); lp += 10; lists[lp++] = 0;
    w32(dirs + 0, 32 + list_root); w16(dirs + 4, 0);       /* the root: first file id 0 */
    w32(dirs + 8, 32 + list_data); w16(dirs + 12, 0);
    w32(dirs + 16, 32 + list_prm); w16(dirs + 20, 0);    /* prm: files 0, 1 */
    w32(dirs + 24, 32 + list_bin); w16(dirs + 28, 2);    /* bin: files 2, 3 */
    memcpy(rom + fnt, dirs, 32);
    memcpy(rom + fnt + 32, lists, lp);
    for (uint32_t i = 0; i < g_nfile; i++) { w32(rom + fat + 8 * i, fat_start[i]); w32(rom + fat + 8 * i + 4, fat_end[i]); }
    w32(rom + 0x40, fnt); w32(rom + 0x44, 32 + lp);
    w32(rom + 0x48, fat); w32(rom + 0x4c, 8u * g_nfile);
    g_rom = rom;
    g_rom_size = sizeof rom;
}

/* ---------------------------------------------------------------- a scripted window (mod_ui.h) */
static char cap_title[160], cap_items[40][160], cap_rights[40][80], cap_text[800];
static int cap_n, cap_list_shown, cap_dialog_shown;
static int choice = INT_MIN;                      /* what the next list_result says */
static int dialog_answer = -1;                   /* what dialog_result says, once */
static void s_menu_open(void) {}
static void s_list(const char* title, const char* const* items, const char* const* rights, int n, int sel, const char* foot) {
    (void)sel; (void)foot;
    snprintf(cap_title, sizeof cap_title, "%s", title);
    cap_n = n > 40 ? 40 : n;
    for (int i = 0; i < cap_n; i++) {
        snprintf(cap_items[i], sizeof cap_items[i], "%s", items[i] ? items[i] : "");
        snprintf(cap_rights[i], sizeof cap_rights[i], "%s", rights && rights[i] ? rights[i] : "");
    }
    cap_list_shown = 1;
    cap_dialog_shown = 0;
}
static int s_list_result(void) { int r = choice; choice = INT_MIN; return r; }
static void s_text(const char* t, const char* p, const char* i, int m) { (void)t; (void)p; (void)i; (void)m; }
static int s_text_result(char* out, size_t n) { (void)out; (void)n; return 0; }
static void s_dialog(const char* title, const char* text, const char* const* buttons, int n, int def, int cancel) {
    (void)buttons; (void)n; (void)def; (void)cancel;
    snprintf(cap_title, sizeof cap_title, "%s", title);
    snprintf(cap_text, sizeof cap_text, "%s", text);
    cap_dialog_shown = 1;
}
static int s_dialog_result(void) { if (dialog_answer >= 0) { int r = dialog_answer; dialog_answer = -1; return r; } return -1; }
static int s_busy(void) { return 0; }
static void s_clip_set(const char* t) { (void)t; }
static char* s_clip_get(void) { return NULL; }
static void s_restart(void) {}
static void s_quit(void) {}
static ModUi make_ui(void) {
    ModUi ui = { s_menu_open, s_list, s_list_result, s_text, s_text_result, s_dialog, s_dialog_result, s_busy, s_clip_set, s_clip_get, s_restart, s_quit };
    return ui;
}
static int row(const char* text) {                              /* the row's number, or -1 */
    for (int i = 0; i < cap_n; i++) if (streq(cap_items[i], text)) return i;
    return -1;
}

/* ---------------------------------------------------------------- the data layer */
static void test_data(void) {
    CHECK(journal_slot(g_save, sizeof g_save) == 0);
    {   /* a save with only the second half real */
        uint8_t img[0x10000]; memset(img, 0, sizeof img);
        memcpy(img + 0x8000, g_save, 0x8000);
        CHECK(journal_slot(img, sizeof img) == 0x8000);
        CHECK(journal_slot(img, 0x7FFF) == -1);   /* too short: no valid half */
        CHECK(journal_slot(NULL, 0) == -1);
    }
    const uint8_t* slot = g_save;

    JournalMember m[4];
    int n = journal_party(slot, m, 4);
    CHECK(n == 4);
    CHECK(streq(m[0].name, "Hero") && m[0].vocation == 1 && m[0].level == 42);
    CHECK(streq(m[3].name, "We-wind") && m[3].vocation == 5 && m[3].level == 31 && m[3].revocations == 2);
    CHECK(streq(journal_vocation_name(8), "Armamentalist"));
    CHECK(streq(journal_vocation_name(12), "Ranger"));
    CHECK(!journal_vocation_name(13)[0]);
    {   /* the party follows the standby characters (the save editor's own rule) */
        uint8_t img[0x10000]; memcpy(img, g_save, sizeof img);
        img[7572] = 2;                                        /* two characters waiting in the inn */
        save_fix(img);
        int k = journal_party(img, m, 4);
        CHECK(k == 4);
        CHECK(streq(m[0].name, "Mage") && streq(m[3].name, "Sixth"));
    }

    CHECK(journal_quest_state(slot, 1) == JQ_TAKEN);
    CHECK(journal_quest_state(slot, 5) == JQ_TAKEN);
    CHECK(journal_quest_state(slot, 10) == JQ_OFFERED);
    CHECK(journal_quest_state(slot, 15) == JQ_CLEARED);
    CHECK(journal_quest_state(slot, 16) == JQ_CLEARED);
    CHECK(journal_quest_state(slot, 17) == JQ_NONE);
    int qc[4]; journal_quest_counts(slot, qc);
    CHECK(qc[1] == 1 && qc[2] == 2 && qc[3] == 2);

    JournalRecords r;
    journal_records(slot, &r);
    CHECK(r.playtime_h == 27 && r.playtime_m == 5 && r.playtime_s == 30);
    CHECK(r.battles_won == 111 && r.quests_cleared == 2);
    CHECK(r.recipes_known == 120 && r.recipes_known_of == 471);
    CHECK(r.alchemy_performed == 77);
    CHECK(r.gold == 12345 && r.gold_bank == 678 && r.mini_medals == 42);

    CHECK(journal_have(slot, 20003) == 5);
    CHECK(journal_have(slot, 20004) == 2);
    CHECK(journal_have(slot, 20000) == 1);
    CHECK(journal_have(slot, 20010) == 0);
    CHECK(journal_bag_count(slot) == 3);                      /* iron ore, lava lump, warrior's sword */
    JournalItem it;
    CHECK(journal_bag(slot, 0, &it) && it.id == 20003 && it.count == 5);
    CHECK(journal_bag(slot, 1, &it) && it.id == 20004 && it.count == 2);
    CHECK(journal_bag(slot, 2, &it) && it.id == 20000 && it.count == 1);
    CHECK(!journal_bag(slot, 3, &it));
}

static void test_fallback(void) {
    CHECK(!g_rom);                                            /* no ROM: the cartridge layer must not crash */
    char name[96];
    journal_item_name(20000, name, sizeof name);
    CHECK(!name[0]);
    journal_quest_name(1, name, sizeof name);
    CHECK(!name[0]);
    CHECK(journal_recipes() == 0);

    ModUi ui = make_ui();
    journal_tick(&ui);
    CHECK(!cap_list_shown && !cap_dialog_shown);
    journal_show();
    journal_tick(&ui);
    CHECK(streq(cap_title, "Journal") && cap_n == 5);
    choice = 2; journal_tick(&ui);                            /* Alchemy without a ROM */
    CHECK(row("Recipes known") == 0 && streq(cap_rights[0], "120 of 471"));
    CHECK(row("Alchemy performed") == 1 && streq(cap_rights[1], "77"));
    CHECK(cap_n == 3 && strstr(cap_items[2], "ROM"));
    choice = -1; journal_tick(&ui); choice = 3; journal_tick(&ui);   /* Items: numbers instead of names */
    CHECK(row("Item 20003") == 0 && streq(cap_rights[0], "x5"));
    CHECK(row("Item 20004") == 1 && row("Item 20000") == 2);
    choice = -1; journal_tick(&ui); choice = 1; journal_tick(&ui); choice = 1; journal_tick(&ui);
    CHECK(row("Quest 1") == 0 && row("Quest 5") == 1);         /* quests without names */
    CHECK(journal_open());
    choice = -1; journal_tick(&ui); choice = -1; journal_tick(&ui); choice = -1; journal_tick(&ui);
    CHECK(!journal_open());                                    /* back out of the journal */
}

static void test_rom(void) {
    char name[96];
    journal_item_name(20000, name, sizeof name);
    CHECK(streq(name, "Warrior's sword"));
    journal_item_name(20003, name, sizeof name);
    CHECK(streq(name, "Iron ore"));
    journal_item_name(20004, name, sizeof name);
    CHECK(streq(name, "Lava lump"));
    journal_item_name(20010, name, sizeof name);
    CHECK(streq(name, "Soldier's sword"));
    journal_item_name(20099, name, sizeof name);
    CHECK(!name[0]);                                          /* not in the crafted table */

    journal_quest_name(1, name, sizeof name);
    CHECK(streq(name, "One good turn"));
    journal_quest_name(15, name, sizeof name);
    CHECK(streq(name, "Eggstreme sports"));
    journal_quest_name(17, name, sizeof name);
    CHECK(!name[0]);                                          /* no entry for this one */

    CHECK(journal_recipes() == 3);
    JournalRecipe r;
    CHECK(journal_recipe(0, &r) && r.number == 1 && r.result == 20000 && r.ing[0] == 20003 && r.cnt[0] == 1 && r.ing[1] == 20004 && r.cnt[1] == 1);
    CHECK(journal_recipe(2, &r) && r.ing[0] == 20003 && r.cnt[0] == 9 && r.cnt[1] == 1);
    CHECK(!journal_recipe(3, &r));

    g_fw_language = 2;                                        /* French: the crafted ROM has none -> English is the fallback */
    journal_item_name(20000, name, sizeof name);
    CHECK(streq(name, "Warrior's sword"));
    g_fw_language = 1;
}

static void test_screens(void) {
    ModUi ui = make_ui();
    journal_show();
    journal_tick(&ui);
    CHECK(streq(cap_title, "Journal") && cap_n == 5);
    CHECK(row("Party") == 0 && row("Quests") == 1 && row("Alchemy") == 2 && row("Items") == 3 && row("Records") == 4);

    /* Party */
    choice = 0; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: the party"));
    CHECK(row("Hero") == 0 && row("Priest") == 1 && row("Mage") == 2 && row("We-wind") == 3);
    CHECK(streq(cap_rights[0], "Warrior Lv 42"));
    CHECK(streq(cap_rights[3], "Thief Lv 31, revoc. 2"));

    /* Quests: the states, then the in-progress ones with their names */
    choice = -1; journal_tick(&ui);
    choice = 1; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: quests"));
    CHECK(row("on offer") == 0 && row("in progress") == 1 && row("cleared") == 2);
    CHECK(streq(cap_rights[1], "2") && streq(cap_rights[2], "2"));
    choice = 1; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: quests"));
    CHECK(row("One good turn") == 0 && row("Wings of love") == 1 && cap_n == 2);

    /* Alchemy: the counters, then the recipes with what the bag says */
    choice = -1; journal_tick(&ui); choice = -1; journal_tick(&ui);
    choice = 2; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: the recipe book"));
    CHECK(row("Recipes known") == 0 && streq(cap_rights[0], "120 of 471"));
    CHECK(row("Alchemy performed") == 1 && streq(cap_rights[1], "77"));
    CHECK(row("Warrior's sword") == 2 && streq(cap_rights[2], "can make"));
    CHECK(cap_n == 5);                                        /* two counters, three recipes */
    CHECK(streq(cap_rights[3], "can make"));                  /* 3x iron ore, 5 held */
    CHECK(streq(cap_rights[4], "need 1 of 2"));               /* 9x iron ore (5 held) + 1x lava lump (2 held) */
    choice = 2; journal_tick(&ui);                             /* a recipe's ingredients */
    CHECK(cap_dialog_shown && streq(cap_title, "Journal: a recipe"));
    CHECK(strstr(cap_text, "Makes: Warrior's sword (item 20000)"));
    CHECK(strstr(cap_text, "1x Iron ore (you hold 5)"));
    CHECK(strstr(cap_text, "1x Lava lump (you hold 2)"));
    CHECK(!strstr(cap_text, "MISSING"));
    journal_tick(&ui);                                        /* the dialog is still open: nothing else happens */
    CHECK(cap_dialog_shown);
    dialog_answer = 0; journal_tick(&ui);                     /* answered: back to the recipes */
    CHECK(!cap_dialog_shown && streq(cap_title, "Journal: the recipe book"));

    /* Items */
    choice = -1; journal_tick(&ui); choice = 3; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: the bag"));
    CHECK(row("Iron ore") == 0 && streq(cap_rights[0], "x5"));
    CHECK(row("Lava lump") == 1 && streq(cap_rights[1], "x2"));
    CHECK(row("Warrior's sword") == 2 && streq(cap_rights[2], "x1"));

    /* Records */
    choice = -1; journal_tick(&ui); choice = 4; journal_tick(&ui);
    CHECK(streq(cap_title, "Journal: records"));
    CHECK(row("Playtime") == 0 && streq(cap_rights[0], "27h 05m"));
    CHECK(streq(cap_rights[row("Gold")], "12345"));
    CHECK(streq(cap_rights[row("Mini medals")], "42"));
    CHECK(streq(cap_rights[row("Battles won")], "111"));

    /* back out to the game */
    choice = -1; journal_tick(&ui); choice = -1; journal_tick(&ui);
    CHECK(!journal_open());
}

int main(void) {
    /* the save: four party members, quests, records, a bag */
    set_member(g_save, 0, "Hero", 1, 42, 0);
    set_member(g_save, 1, "Priest", 2, 38, 0);
    set_member(g_save, 2, "Mage", 3, 35, 0);
    set_member(g_save, 3, "We<->wind", 5, 31, 2);
    set_member(g_save, 4, "Fifth", 6, 20, 0);
    set_member(g_save, 5, "Sixth", 7, 21, 0);
    set_quest(g_save, 1, 2); set_quest(g_save, 5, 2);
    set_quest(g_save, 10, 1);
    set_quest(g_save, 15, 3); set_quest(g_save, 16, 3);
    w32(g_save + 11448, 12345); w32(g_save + 11452, 678); w16(g_save + 11460, 42);
    w16(g_save + 16024, 27); g_save[16026] = 5; g_save[16027] = 30;
    w16(g_save + 16032, 111); g_save[16035] = 2;
    w16(g_save + 16042, (uint16_t)(120 << 7));
    w32(g_save + 15016, 77);
    bag_clear(g_save);                        /* every kind's unused entries: 0xFFFF = empty */
    set_bag(g_save, 0, 0, 20003, 5); set_bag(g_save, 0, 1, 20004, 2);   /* everyday */
    set_bag(g_save, 1, 0, 20000, 1);                                    /* a weapon */
    for (uint32_t k = 0; k < 65536; k += 0x8000) save_fix(g_save + k);

    test_data();
    test_fallback();                       /* first: everything without a ROM */
    rom_build();
    test_rom();
    test_screens();

    if (g_fail) { printf("journal: %d FAILED\n", g_fail); return 1; }
    printf("journal: all OK\n");
    return 0;
}
