/* The Journal (Game > Journal): quests, party progress, alchemy and items —
 * DQIX-Modern's headline feature, recreated here as pure UI over game state.
 *
 * Where every number comes from (nothing here was guessed):
 *   The save: the runtime already owns the save chip's whole image
 *   (runtime/card.c, `backup_image`), updated whenever the game saves. The
 *   layout is the DQIX save editor's (github.com/dqix/editor,
 *   src/game/layout.js — the same source card.c cites for its own quest and
 *   special-guest offsets): two 32 KB adventure halves, each guarded by the
 *   magic "DRAGON QUEST IX" and three CRC-32s; the first valid half is the
 *   adventure. Character records at 136 + 572*n (name +320, current vocation
 *   +80, the thirteen vocations' levels +2 and revocations +15, experience
 *   +28), the party after the standby characters (standby count at 7572),
 *   gold 11448 / bank 11452 / mini medals 11460, quest states one nibble a
 *   quest at 12300 (0 not on offer, 1 on offer, 2 taken, 3 cleared), the
 *   alchemy counters at 15016/16042, the records at 16024-16088, and the bag
 *   as ten arrays of u16 ids with u8 counts (everyday 7664/7968, weapons
 *   8120/10136, shields 8664/10408, torso 8760/10456, legs 9144/10648, arms
 *   9624/10888, feet 9784/10968, head 9336/10744, accessories 10008/11080,
 *   important 11164/11352; 0xFFFF = empty). Quests, alchemy recipes, item
 *   and quest names: the player's own cartridge, through the NitroFS reader
 *   and the GPC2 unpacker this fork already has (runtime/transmog_items.c,
 *   runtime/mod_data.c) — the formats are the DQIX project wiki's
 *   (github.com/DQIX/wiki): data/prm/itemname.gp2 (16 bytes an item: name
 *   offset, plural offset, grammar, the item number), data/prm/questmsg.gp2
 *   (one tag-0x67 record a quest: its questmsg number and twelve string
 *   offsets, the first the name) with data/bin/questidtbl.bin (tag-0x68:
 *   the internal quest number and its questmsg number), and
 *   data/bin/recipe.gp2 (tag-0x67 records of twenty values: the recipe's
 *   number, the item it makes, three ingredient numbers and their counts).
 *
 * The tests (tests/journal) drive the data layer on a crafted save image and
 * a crafted ROM image, and the screens through a scripted ModUi. Nothing
 * here writes to the game, so playing together is untouched. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nds.h"
#include "journal.h"
#include "mod_ui.h"

/* ---------------------------------------------------------------- the save's layout
 * (offsets within one 32 KB adventure half; the save editor's layout.js) */
#define SLOT_MAGIC   "DRAGON QUEST IX"
#define SLOT_SIZE    0x8000u
#define CH_ARRAY     136u                       /* 13 character records */
#define CH_SIZE      572u
#define CH_LEVELS    2                          /* 13 vocations' levels, 0..12 */
#define CH_REVOC     15                         /* 13 vocations' revocations */
#define CH_VOCATION  80                          /* the current one */
#define CH_NAME      320                         /* 10 bytes, the game's own text */
#define STANDBY      7572u                       /* the party follows the standby characters */
#define GOLD         11448u
#define GOLD_BANK    11452u
#define MEDALS       11460u
#define QUEST_STATUS 12300u                      /* one nibble a quest, 204 quests */
#define ALCHEMY_DONE 15016u
#define PLAYTIME_H   16024u
#define MULTI_H      16028u
#define BATTLES_WON  16032u
#define QUESTS_CLR   16035u
#define GROTTOS_CLR  16037u
#define ACCOLADES    16040u
#define GUESTS_CANV  16041u
#define RECIPES_KN   16042u                      /* u16: known recipes in bits 7..15 of the 471 */
#define MONSTERS     16044u
#define ITEMS_COLL   16045u
#define WARDROBE_CL  16046u
#define BATTLES      16084u
#define BATTLES_LOST 16088u

/* The bag's ten arrays (id offset, count offset, entries): the ids are u16
 * with 0xFFFF for empty, the counts u8. The number of entries a kind has is
 * the save editor's own table length for it (src/game/data.js's item lists:
 * everyday 146, weapons 268, shields 45, torso 183, legs 85, head 132, arms
 * 78, feet 101, accessories 52, important 88). */
static const struct { uint32_t ids, counts; int n; const char* kind; } BAG[] = {
    { 7664u,  7968u,  146, "everyday" },   /* item type 11 (common) */
    { 8120u,  10136u, 268, "weapons" },    /* item type 8 */
    { 8664u,  10408u,  45, "shields" },   /* item type 9 */
    { 8760u,  10456u, 183, "torso" },     /* item type 1 */
    { 9144u,  10648u,  85, "legs" },      /* item type 2 */
    { 9336u,  10744u, 132, "head" },      /* item type 7 */
    { 9624u,  10888u,  78, "arms" },      /* item type 5 */
    { 9784u,  10968u, 101, "feet" },      /* item type 6 */
    { 10008u, 11080u,  52, "accessories" },/* item type 10 */
    { 11164u, 11352u,  88, "important" },  /* item type 12 */
};
#define BAG_KINDS ((int)(sizeof BAG / sizeof BAG[0]))

static uint32_t r32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t r16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }

/* The three CRC-32s of one adventure half (card.c's own rule, the save
 * editor's CHECKSUM_* offsets): 16 covers 20-36, 36 covers 40-132, 132
 * covers 136-28644. */
static uint32_t crc32_buf(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static int slot_valid(const uint8_t* b) {
    static const int ck[3][3] = { { 16, 20, 36 }, { 36, 40, 132 }, { 132, 136, 28644 } };
    if (memcmp(b, SLOT_MAGIC, 15)) return 0;
    for (int i = 0; i < 3; i++) if (r32(b + ck[i][0]) != crc32_buf(b + ck[i][1], (size_t)(ck[i][2] - ck[i][1]))) return 0;
    return 1;
}
int journal_slot(const uint8_t* img, uint32_t size) {
    if (!img) return -1;
    for (uint32_t s = 0; s + SLOT_SIZE <= size && s < 2 * SLOT_SIZE; s += SLOT_SIZE)
        if (slot_valid(img + s)) return (int)s;
    return -1;
}

/* A character's name, as the game keeps it (the same text the cheats menu's
 * roster reads out of live memory: printable bytes, "<->" a dash). */
static void name_of(const uint8_t* slot, uint32_t rec, char* out, size_t n) {
    const uint8_t* s = slot + rec + CH_NAME;
    size_t o = 0;
    for (int i = 0; i < 10 && o + 1 < n; i++)
        if (s[i] >= 32 && s[i] < 127) out[o++] = (char)s[i];
    out[o] = 0;
    for (char* t; (t = strstr(out, "<->")) != NULL;) { *t = '-'; memmove(t + 1, t + 3, strlen(t + 3) + 1); }
}

static const char* const VOCATIONS[13] = {   /* the save editor's vocation list, by its ids (8 Armamentalist before 9 Paladin!) */
    "Guardian", "Warrior", "Priest", "Mage", "Martial artist", "Thief", "Minstrel",
    "Gladiator", "Armamentalist", "Paladin", "Sage", "Luminary", "Ranger",
};
const char* journal_vocation_name(int v) { return v >= 0 && v < 13 ? VOCATIONS[v] : ""; }

int journal_party(const uint8_t* slot, JournalMember* out, int max) {
    if (!slot) return 0;
    int standby = slot[STANDBY], n = 0;
    for (int i = 0; i < 4 && n < max; i++) {
        uint32_t rec = CH_ARRAY + (uint32_t)(standby + i) * CH_SIZE;
        if (standby + i >= 13) break;                            /* the save's 13 records, no more */
        if (standby + i > 0 && !slot[rec + CH_NAME]) continue;   /* a record that never was: unused */
        JournalMember* m = &out[n++];
        memset(m, 0, sizeof *m);
        name_of(slot, rec, m->name, sizeof m->name);
        m->vocation = slot[rec + CH_VOCATION];
        if (m->vocation < 0 || m->vocation > 12) m->vocation = 0;
        m->level = slot[rec + CH_LEVELS + m->vocation];
        m->revocations = slot[rec + CH_REVOC + m->vocation];
    }
    return n;
}

int journal_quest_state(const uint8_t* slot, int id) {
    if (!slot || id < 0 || id >= JOURNAL_QUESTS) return JQ_NONE;
    return (slot[QUEST_STATUS + (uint32_t)id / 2] >> ((id & 1) * 4)) & 0xF;
}
void journal_quest_counts(const uint8_t* slot, int n[4]) {
    for (int i = 0; i < 4; i++) n[i] = 0;
    if (!slot) return;
    for (int id = 0; id < JOURNAL_QUESTS; id++) n[journal_quest_state(slot, id) & 3]++;
}

static int rd_i32(const uint8_t* slot, uint32_t off) { return (int)(int32_t)r32(slot + off); }
static int rd_i16(const uint8_t* slot, uint32_t off) { return (int)(int16_t)r16(slot + off); }
void journal_records(const uint8_t* slot, JournalRecords* r) {
    memset(r, 0, sizeof *r);
    if (!slot) return;
    r->playtime_h = rd_i16(slot, PLAYTIME_H); r->playtime_m = slot[PLAYTIME_H + 2]; r->playtime_s = slot[PLAYTIME_H + 3];
    r->multiplayer_h = rd_i16(slot, MULTI_H);
    r->battles_won = rd_i16(slot, BATTLES_WON);
    r->quests_cleared = slot[QUESTS_CLR];
    r->grottos_cleared = slot[GROTTOS_CLR];
    r->accolades = slot[ACCOLADES];
    r->guests_canvased = slot[GUESTS_CANV];
    r->recipes_known = rd_i16(slot, RECIPES_KN) >> 7;             /* the save's own count of known recipes */
    r->recipes_known_of = 471;
    r->alchemy_performed = rd_i32(slot, ALCHEMY_DONE);
    r->monsters_defeated = rd_i16(slot, MONSTERS);
    r->items_collected = slot[ITEMS_COLL];
    r->wardrobe_collected = slot[WARDROBE_CL];
    r->battles = rd_i32(slot, BATTLES);
    r->battles_lost = rd_i32(slot, BATTLES_LOST);
    r->gold = rd_i32(slot, GOLD);
    r->gold_bank = rd_i32(slot, GOLD_BANK);
    r->mini_medals = rd_i16(slot, MEDALS);
}

int journal_bag_count(const uint8_t* slot) {
    if (!slot) return 0;
    int n = 0;
    for (int k = 0; k < BAG_KINDS; k++)
        for (int i = 0; i < BAG[k].n; i++)
            if (r16(slot + BAG[k].ids + 2u * (uint32_t)i) != 0xFFFF) n++;
    return n;
}
int journal_bag(const uint8_t* slot, int i, JournalItem* out) {
    if (!slot) return 0;
    for (int k = 0; k < BAG_KINDS; k++)
        for (int j = 0; j < BAG[k].n; j++) {
            if (r16(slot + BAG[k].ids + 2u * (uint32_t)j) == 0xFFFF) continue;
            if (i-- > 0) continue;
            out->id = r16(slot + BAG[k].ids + 2u * (uint32_t)j);
            out->count = slot[BAG[k].counts + (uint32_t)j];
            return 1;
        }
    return 0;
}
int journal_have(const uint8_t* slot, int item_id) {
    if (!slot || item_id <= 0) return 0;
    for (int k = 0; k < BAG_KINDS; k++)
        for (int j = 0; j < BAG[k].n; j++) {
            int id = r16(slot + BAG[k].ids + 2u * (uint32_t)j);
            if (id == 0xFFFF) continue;
            if (id == item_id) return slot[BAG[k].counts + (uint32_t)j];
        }
    return 0;
}

/* ---------------------------------------------------------------- the cartridge
 * The NitroFS reader and the GPC2 unpacker are the ones runtime/transmog_items.c
 * and runtime/mod_data.c already use; copied here so this file is whole on its
 * own (the wiki's NitroFS and GPC2 pages). */
static const uint8_t* rom_file(const char* path, uint32_t* len) {
    if (!g_rom || g_rom_size < 0x200) return NULL;
    uint32_t fnt = r32(g_rom + 0x40), fnt_len = r32(g_rom + 0x44), fat = r32(g_rom + 0x48), fat_len = r32(g_rom + 0x4c);
    if (fnt + fnt_len > g_rom_size || fat + fat_len > g_rom_size || fnt_len < 8) return NULL;
    uint32_t dir = 0xF000;
    for (;;) {
        const char* slash = strchr(path, '/');
        size_t want = slash ? (size_t)(slash - path) : strlen(path);
        uint32_t d = dir & 0xFFF;
        if (8 * d + 8 > fnt_len) return NULL;
        uint32_t sub = fnt + r32(g_rom + fnt + 8 * d), id = r16(g_rom + fnt + 8 * d + 4), found = 0, is_dir = 0, next = 0;
        while (sub < fnt + fnt_len) {
            uint8_t t = g_rom[sub++];
            if (!t) break;
            uint32_t n = t & 0x7F;
            if (sub + n > fnt + fnt_len) return NULL;
            int match = n == want && !memcmp(g_rom + sub, path, want);
            sub += n;
            if (t & 0x80) {
                if (match) { found = 1; is_dir = 1; next = r16(g_rom + sub); break; }
                sub += 2;
            } else {
                if (match) { found = 1; next = id; break; }
                id++;
            }
        }
        if (!found) return NULL;
        if (!slash) {
            if (is_dir || 8 * next + 8 > fat_len) return NULL;
            uint32_t a = r32(g_rom + fat + 8 * next), b = r32(g_rom + fat + 8 * next + 4);
            if (b < a || b > g_rom_size) return NULL;
            *len = b - a;
            return g_rom + a;
        }
        if (!is_dir) return NULL;
        dir = next;
        path = slash + 1;
    }
}

/* Level-5 compression (the wiki's DS-Compression page; the same unpacker as
 * transmog_items.c). A new buffer (free it), or NULL. */
static uint8_t* l5_unpack(const uint8_t* src, uint32_t srclen, uint32_t* outlen) {
    if (srclen < 4) return NULL;
    uint32_t h = r32(src), method = h & 7, size = h >> 3, i = 4, o = 0;
    if (size > (16u << 20)) return NULL;
    uint8_t* out = malloc(size ? size : 1);
    if (!out) return NULL;
    if (method == 0) {
        if (srclen - 4 < size) goto bad;
        memcpy(out, src + 4, size);
    } else if (method == 1) {                                  /* LZ10 */
        while (o < size) {
            if (i >= srclen) goto bad;
            uint8_t flags = src[i++];
            for (int b = 0; b < 8 && o < size; b++) {
                if (flags & (0x80 >> b)) {
                    if (i + 2 > srclen) goto bad;
                    uint32_t x = (uint32_t)src[i] << 8 | src[i + 1]; i += 2;
                    uint32_t n = (x >> 12) + 3, disp = (x & 0xFFF) + 1;
                    if (disp > o) goto bad;
                    for (uint32_t k = 0; k < n && o < size; k++, o++) out[o] = out[o - disp];
                } else {
                    if (i >= srclen) goto bad;
                    out[o++] = src[i++];
                }
            }
        }
    } else if (method == 2 || method == 3) {                   /* Huffman, 4 or 8 bits a leaf */
        int bits = method == 2 ? 4 : 8;
        if (i >= srclen) goto bad;
        uint32_t tree = i, tree_len = ((uint32_t)src[i] + 1) * 2, pos = i + tree_len, cur = 1, val = 0, vbits = 0;
        if (pos > srclen) goto bad;
        while (o < size) {
            if (pos + 4 > srclen) goto bad;
            uint32_t word = r32(src + pos); pos += 4;
            for (int b = 0; b < 32 && o < size; b++) {
                uint32_t bit = word >> (31 - b) & 1, n = src[tree + cur];
                uint32_t child = (cur & ~1u) + (n & 0x3F) * 2 + 2 + bit;
                if (child >= tree_len) goto bad;
                if (n & (0x80 >> bit)) {
                    val |= (uint32_t)src[tree + child] << vbits; vbits += (uint32_t)bits;
                    if (vbits == 8) { out[o++] = (uint8_t)val; val = 0; vbits = 0; }
                    cur = 1;
                } else cur = child;
            }
        }
    } else if (method == 4) {                                  /* RLE */
        while (o < size) {
            if (i >= srclen) goto bad;
            uint8_t f = src[i++];
            if (f & 0x80) {
                if (i >= srclen) goto bad;
                for (uint32_t k = 0, n = (f & 0x7Fu) + 3; k < n && o < size; k++) out[o++] = src[i];
                i++;
            } else {
                for (uint32_t k = 0, n = f + 1u; k < n; k++) { if (i >= srclen) goto bad; out[o++] = src[i++]; }
            }
        }
    } else goto bad;
    *outlen = size;
    return out;
bad:
    free(out);
    return NULL;
}

static uint32_t crc32_of(const char* s) {
    uint32_t c = 0xFFFFFFFFu;
    for (; *s; s++) { c ^= (uint8_t)*s; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}

/* ---- GPC2, the way tools/cheats/rom_text.py reads it (the DQIX wiki's GPC2
 * page, confirmed on all 1,671 archives of the cartridge): the header's
 * twelve-bit count at +4, the name table's offset in words at +8, the data
 * region's in words at +0xA, the entry table's size in words at +0xC
 * (always 3 * count); the entry table at +0x18 — stored plainly when it
 * exactly fills the space up to the name table, else compressed with no
 * marker of which codec (LZ10, either Huffman, or RLE: tried in that order,
 * the first whose CRC-32s come out ascending wins); every member a region
 * of the data region's own. (runtime/transmog_items.c reads the header
 * fields differently and finds nothing in an archive of this shape — see
 * docs/REVIEW.md, cycle 2 M4.) */
static uint8_t* region_at(const uint8_t* g, uint32_t glen, uint32_t off, uint32_t* outlen) {
    if (off + 4 > glen) return NULL;
    uint32_t pre = r32(g + off);
    if ((pre & 7) > 4) return NULL;
    return l5_unpack(g + off, glen - off, outlen);   /* the size travels in the prefix */
}
/* one codec's decode of a whole buffer to a given size (no region prefix) */
static uint8_t* decode_at(const uint8_t* b, uint32_t blen, uint32_t size, int codec) {
    if (size > (16u << 20)) return NULL;
    uint8_t* out = malloc(size ? size : 1);
    if (!out) return NULL;
    if (codec == 0) { if (blen < size) { free(out); return NULL; } memcpy(out, b, size); return out; }
    uint32_t i = 0, o = 0;
    if (codec == 1) {                                          /* LZ10 */
        while (o < size) {
            if (i >= blen) goto bad;
            uint8_t flags = b[i++];
            for (int k = 0; k < 8 && o < size; k++) {
                if (flags & (0x80 >> k)) {
                    if (i + 2 > blen) goto bad;
                    uint32_t x = (uint32_t)b[i] << 8 | b[i + 1]; i += 2;
                    uint32_t n = (x >> 12) + 3, disp = (x & 0xFFF) + 1;
                    if (disp > o) goto bad;
                    for (uint32_t j = 0; j < n && o < size; j++, o++) out[o] = out[o - disp];
                } else {
                    if (i >= blen) goto bad;
                    out[o++] = b[i++];
                }
            }
        }
        return out;
    }
    if (codec == 2 || codec == 3) {                            /* Huffman, 4 or 8 bits a leaf */
        int bits = codec == 2 ? 4 : 8;
        if (i >= blen) goto bad;
        uint32_t tree = i, tree_len = ((uint32_t)b[i] + 1) * 2, pos = i + tree_len, cur = 1, val = 0, vbits = 0;
        if (pos > blen) goto bad;
        while (o < size) {
            if (pos + 4 > blen) goto bad;
            uint32_t word = r32(b + pos); pos += 4;
            for (int k = 0; k < 32 && o < size; k++) {
                uint32_t bit = word >> (31 - k) & 1, n = b[tree + cur];
                uint32_t child = (cur & ~1u) + (n & 0x3F) * 2 + 2 + bit;
                if (child >= tree_len) goto bad;
                if (n & (0x80 >> bit)) {
                    val |= (uint32_t)b[tree + child] << vbits; vbits += (uint32_t)bits;
                    if (vbits == 8) { out[o++] = (uint8_t)val; val = 0; vbits = 0; }
                    cur = 1;
                } else cur = child;
            }
        }
        return out;
    }
    if (codec == 4) {                                          /* RLE */
        while (o < size) {
            if (i >= blen) goto bad;
            uint8_t f = b[i++];
            if (f & 0x80) {
                if (i >= blen) goto bad;
                for (uint32_t j = 0, n = (f & 0x7Fu) + 3; j < n && o < size; j++) out[o++] = b[i];
                i++;
            } else {
                for (uint32_t j = 0, n = f + 1u; j < n; j++) { if (i >= blen) goto bad; out[o++] = b[i++]; }
            }
        }
        return out;
    }
bad:
    free(out);
    return NULL;
}

/* An inner file of a GPC2 archive, unpacked (free it), or NULL. */
static uint8_t* gpc_file(const uint8_t* g, uint32_t glen, const char* name, uint32_t* outlen) {
    if (glen < 0x18 || memcmp(g, "GPC2", 4)) return NULL;
    uint32_t count = r16(g + 4) & 0xFFF;
    uint32_t name_off = r16(g + 8) * 4u, data_off = r16(g + 0xA) * 4u;
    if (!count || count > 4095 || name_off > glen || data_off > glen) return NULL;
    uint8_t* etab = NULL;
    if (name_off - 0x18 == 12u * count && name_off <= glen) {
        etab = malloc(12u * count);
        if (!etab) return NULL;
        memcpy(etab, g + 0x18, 12u * count);                  /* the entry table, stored plainly */
    } else {                                                   /* compressed: no marker says the codec; the first decode whose
                                                                * CRC-32s come out ascending is the entry table (the wiki's rule) */
        static const int TRY[4] = { 1, 2, 3, 4 };
        for (int skip = 0; skip <= 4 && !etab; skip += 4)
            for (int t = 0; t < 4; t++) {
                uint8_t* cand = decode_at(g + 0x18 + skip, glen - 0x18 - skip, 12u * count, TRY[t]);
                if (!cand) continue;
                int ok = 1;
                for (uint32_t i = 1; i < count && ok; i++)
                    if (r32(cand + 12 * (i - 1)) >= r32(cand + 12 * i)) ok = 0;
                if (ok) { etab = cand; break; }
                free(cand);
            }
    }
    if (!etab) return NULL;
    uint32_t want = crc32_of(name);
    uint8_t* out = NULL;
    for (uint32_t k = 0; k < count && !out; k++)
        if (r32(etab + 12 * k) == want) {
            uint32_t off = (r32(etab + 12 * k + 4) & 0xFFFFFF) * 4u;
            out = region_at(g, glen, data_off + off, outlen);
        }
    free(etab);
    return out;
}

/* The game's own text as UTF-8 (transmog_items.c's decode: <'e> e-acute and
 * the like, [grammar] left out, the first letter a capital). */
static void decode_name(const char* s, char* out, size_t cap) {
    static const struct { const char* tag, *lo, *up; } T[] = {
        { "'a", "\xc3\xa1", "\xc3\x81" }, { "'e", "\xc3\xa9", "\xc3\x89" }, { "'i", "\xc3\xad", "\xc3\x8d" },
        { "'o", "\xc3\xb3", "\xc3\x93" }, { "'u", "\xc3\xba", "\xc3\x9a" },
        { "'A", "\xc3\x81", "\xc3\x81" }, { "'E", "\xc3\x89", "\xc3\x89" }, { "'O", "\xc3\x93", "\xc3\x93" },
        { "`a", "\xc3\xa0", "\xc3\x80" }, { "`e", "\xc3\xa8", "\xc3\x88" }, { "`u", "\xc3\xb9", "\xc3\x99" },
        { "^a", "\xc3\xa2", "\xc3\x82" }, { "^e", "\xc3\xaa", "\xc3\x8a" }, { "^i", "\xc3\xae", "\xc3\x8e" },
        { "^o", "\xc3\xb4", "\xc3\x94" }, { "^u", "\xc3\xbb", "\xc3\x9b" },
        { ":a", "\xc3\xa4", "\xc3\x84" }, { ":e", "\xc3\xab", "\xc3\x8b" }, { ":i", "\xc3\xaf", "\xc3\x8f" },
        { ":o", "\xc3\xb6", "\xc3\x96" }, { ":u", "\xc3\xbc", "\xc3\x9c" },
        { ":A", "\xc3\x84", "\xc3\x84" }, { ":U", "\xc3\x9c", "\xc3\x9c" },
        { "~n", "\xc3\xb1", "\xc3\x91" }, { "ss", "\xc3\x9f", "\xc3\x9f" }, { "oe", "\xc5\x93", "\xc5\x92" },
        { ",c", "\xc3\xa7", "\xc3\x87" }, { ",", ",", "," },
        { "1", "'", "'" }, { "6", "'", "'" }, { "9", "'", "'" }, { "66", "\"", "\"" }, { "99", "\"", "\"" },
    };
    size_t o = 0;
    int first = 1;
    while (s && *s && o + 4 < cap) {
        if (*s == '[') {                                       /* German grammar: the name alone */
            const char* e = strchr(s, ']');
            if (e) {
                if (!strncmp(s, "[adjm]", 6)) out[o++] = 'r';
                else if (!strncmp(s, "[adjn]", 6)) out[o++] = 's';
                s = e + 1;
                continue;
            }
        }
        if (*s == '<') {
            const char* e = strchr(s, '>');
            if (e && e - s - 1 <= 3) {
                size_t n = (size_t)(e - s - 1);
                const char* rep = NULL;
                for (size_t k = 0; k < sizeof T / sizeof T[0]; k++)
                    if (strlen(T[k].tag) == n && !memcmp(T[k].tag, s + 1, n)) { rep = first ? T[k].up : T[k].lo; break; }
                if (rep) {
                    size_t rl = strlen(rep);
                    if (o + rl + 1 >= cap) break;
                    memcpy(out + o, rep, rl); o += rl;
                    s = e + 1; first = 0;
                    continue;
                }
            }
        }
        char ch = *s++;
        if (first && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        if (ch != ' ' || o) out[o++] = ch;
        first = 0;
    }
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
}

/* A tagged data table (the wiki's Tagged-Data-Table page): a 16-byte header
 * (instruction count, string-table offset, its size, the string count), then
 * records (u16 tag, u8 count, two bits of type a value, the values), then the
 * string table. 0xFFFFFFFF is padding between records, skipped a word at a
 * time. The callback returns 0 to stop. */
typedef int (*RecFn)(const uint8_t* values, uint16_t tag, int cnt, void* ctx);
static void each_record(const uint8_t* b, uint32_t size, RecFn fn, void* ctx) {
    if (size < 16) return;
    uint32_t stab = r32(b + 4);
    if (stab > size) stab = size;
    uint32_t p = 16;
    while (p + 4 <= stab) {
        if (r32(b + p) == 0xFFFFFFFFu) { p += 4; continue; }
        uint16_t tag = (uint16_t)(b[p] | b[p + 1] << 8);
        int cnt = b[p + 2];
        uint32_t tb = (uint32_t)(cnt * 2 + 7) / 8, hdr = ((3 + tb + 3) / 4) * 4;
        if (p + hdr + 4u * (uint32_t)cnt > stab) break;
        if (!fn(b + p + hdr, tag, cnt, ctx)) break;
        p += hdr + 4u * (uint32_t)cnt;
    }
}

/* The language of the names: the game's own setting, set by the frontend
 * before boot (1 English, 2 French, 3 German, 4 Italian, 5 Spanish; the USA
 * game has English, French, Spanish only). */
static int lang_code(void) {
    int lang = g_fw_language >= 1 && g_fw_language <= 5 ? g_fw_language : 1;
    if (g_rom && g_rom_size >= 16 && g_rom[15] == 'E' && (lang == 3 || lang == 4)) lang = 1;
    return lang;
}

/* ---- item names: data/prm/itemname.gp2, 16 bytes an item (name offset into
 * the texts that follow, plural offset, a grammar word, the item number). */
static struct { const uint8_t* nat; uint32_t len; int n; uint32_t pool; int tried; const uint8_t* rom; } g_names;
static int nat_count(const uint8_t* nat, uint32_t len) { return len >= 4 ? (int)(r32(nat) & 0xFFF) : 0; }
static void names_load(void) {
    if (g_names.tried && g_names.rom == g_rom) return;      /* the caches load once a boot; a new ROM reloads them */
    g_names.tried = 1; g_names.rom = g_rom;
    free((void*)g_names.nat);
    g_names.nat = NULL; g_names.n = 0;
    static const char* const CODE[] = { "en", "en", "fr", "de", "it", "es" };
    uint32_t glen;
    const uint8_t* g = rom_file("data/prm/itemname.gp2", &glen);
    if (!g) return;
    char member[32];
    snprintf(member, sizeof member, "itemname_%s.nat", CODE[lang_code()]);
    uint32_t len;
    uint8_t* d = gpc_file(g, glen, member, &len);
    if (!d && lang_code() != 1) d = gpc_file(g, glen, "itemname_en.nat", &len);
    if (!d) return;
    int n = nat_count(d, len);
    uint32_t pool = 4 + 16u * (uint32_t)n;
    if (pool > len) { free(d); return; }
    g_names.nat = d; g_names.len = len; g_names.n = n; g_names.pool = pool;
}
void journal_item_name(int item_id, char* out, size_t n) {
    if (out && n) out[0] = 0;
    if (!out || n < 2) return;
    names_load();
    if (!g_names.nat) return;
    for (int i = 0; i < g_names.n; i++) {
        const uint8_t* rec = g_names.nat + 4 + 16 * (uint32_t)i;
        if ((int)r32(rec + 12) != item_id) continue;
        uint32_t off = r32(rec);
        const char* s = (const char*)g_names.nat + g_names.pool + off;
        if (g_names.pool + off >= g_names.len || !memchr(s, 0, g_names.len - g_names.pool - off)) return;
        decode_name(s, out, n);
        return;
    }
}

/* ---- quest names: data/bin/questidtbl.bin maps the internal quest number
 * to its questmsg number; data/prm/questmsg.gp2's questmsg_<lang>.bin holds
 * tag-0x67 records (the questmsg number and twelve string offsets, the first
 * the name) with the texts in its string table. */
static struct { int internal, msg; }* g_quest_id; static int g_nquest_id;
static struct { const uint8_t* tab; uint32_t len, stab; int tried; const uint8_t* rom; } g_qmsg;
static int questid_rec(const uint8_t* v, uint16_t tag, int cnt, void* ctx) {
    (void)ctx;
    if (tag != 0x68 || cnt < 2) return 1;
    g_quest_id = realloc(g_quest_id, sizeof *g_quest_id * (size_t)(g_nquest_id + 1));
    g_quest_id[g_nquest_id].internal = (int32_t)r32(v);
    g_quest_id[g_nquest_id].msg = (int32_t)r32(v + 4);
    g_nquest_id++;
    return 1;
}
static void questid_load(void) {
    static const uint8_t* rom;
    static int tried;
    if (tried && rom == g_rom) return;
    tried = 1; rom = g_rom;
    free(g_quest_id); g_quest_id = NULL; g_nquest_id = 0;
    uint32_t len;
    const uint8_t* f = rom_file("data/bin/questidtbl.bin", &len);
    if (f) each_record(f, len, questid_rec, NULL);
}
static void qmsg_load(void) {
    if (g_qmsg.tried && g_qmsg.rom == g_rom) return;
    g_qmsg.tried = 1; g_qmsg.rom = g_rom;
    free((void*)g_qmsg.tab);
    g_qmsg.tab = NULL; g_qmsg.len = g_qmsg.stab = 0;
    static const char* const CODE[] = { "en", "en", "fr", "de", "it", "es" };
    uint32_t glen;
    const uint8_t* g = rom_file("data/prm/questmsg.gp2", &glen);
    if (!g) return;
    char member[32];
    snprintf(member, sizeof member, "questmsg_%s.bin", CODE[lang_code()]);
    uint32_t len;
    uint8_t* d = gpc_file(g, glen, member, &len);
    if (!d && lang_code() != 1) d = gpc_file(g, glen, "questmsg_en.bin", &len);
    if (!d || len < 16) { free(d); return; }
    g_qmsg.tab = d; g_qmsg.len = len; g_qmsg.stab = r32(d + 4);
    if (g_qmsg.stab > len) g_qmsg.stab = len;
}
static int qname_rec(const uint8_t* v, uint16_t tag, int cnt, void* ctx) {
    struct { int msg; char* out; size_t n; int found; }* w = ctx;
    if (tag != 0x67 || cnt < 2 || (int32_t)r32(v) != w->msg) return 1;
    uint32_t off = r32(v + 4);                                  /* the first string offset: the name */
    if (g_qmsg.stab + off >= g_qmsg.len) return 0;
    const char* s = (const char*)g_qmsg.tab + g_qmsg.stab + off;
    if (memchr(s, 0, g_qmsg.len - g_qmsg.stab - off)) { decode_name(s, w->out, w->n); w->found = 1; }
    return 0;
}
void journal_quest_name(int quest_id, char* out, size_t n) {
    if (out && n) out[0] = 0;
    if (!out || n < 2) return;
    questid_load();
    qmsg_load();
    if (!g_qmsg.tab) return;
    for (int i = 0; i < g_nquest_id; i++)
        if (g_quest_id[i].internal == quest_id) {
            struct { int msg; char* out; size_t n; int found; } w = { g_quest_id[i].msg, out, n, 0 };
            each_record(g_qmsg.tab, g_qmsg.stab, qname_rec, &w);
            if (w.found) return;
            break;
        }
}

/* ---- the recipes: data/bin/recipe.gp2, one tag-0x67 record of twenty
 * values a recipe (its number, the item it makes, three ingredients with
 * their counts; the wiki's Alchemy page). */
static JournalRecipe* g_recipes; static int g_nrecipes, g_recipes_tried;
static int recipe_rec(const uint8_t* v, uint16_t tag, int cnt, void* ctx) {
    (void)ctx;
    if (tag != 0x67 || cnt < 8) return 1;
    g_recipes = realloc(g_recipes, sizeof *g_recipes * (size_t)(g_nrecipes + 1));
    JournalRecipe* r = &g_recipes[g_nrecipes++];
    memset(r, 0, sizeof *r);
    r->number = (int32_t)r32(v);
    r->result = (int32_t)r32(v + 4);
    for (int k = 0; k < 3; k++) { r->ing[k] = (int32_t)r32(v + 8 + 4 * (uint32_t)(2 * k)); r->cnt[k] = (int32_t)r32(v + 8 + 4 * (uint32_t)(2 * k + 1)); }
    return 1;
}
int journal_recipes(void) {
    static const uint8_t* rom;
    if (g_recipes_tried && rom == g_rom) return g_nrecipes;
    if (g_recipes_tried) { g_nrecipes = 0; free(g_recipes); g_recipes = NULL; }
    g_recipes_tried = 1; rom = g_rom;
    uint32_t glen;
    const uint8_t* g = rom_file("data/bin/recipe.gp2", &glen);
    if (g) {
        static const char* const CODE[] = { "en", "en", "fr", "de", "it", "es" };
        char member[32];
        snprintf(member, sizeof member, "recipe_%s.bin", CODE[lang_code()]);
        uint32_t len;
        uint8_t* d = gpc_file(g, glen, member, &len);
        if (!d) d = gpc_file(g, glen, "recipe_en.bin", &len);
        if (d) { each_record(d, len, recipe_rec, NULL); free(d); }
    }
    return g_nrecipes;
}
int journal_recipe(int i, JournalRecipe* out) {
    if (i < 0 || i >= journal_recipes()) return 0;
    *out = g_recipes[i];
    return 1;
}

/* ---------------------------------------------------------------- the screens
 * The cheats menu's pattern (runtime/mod_cheatmenu.c): a state machine the
 * frontend ticks once a frame with the window's UI functions; nothing waits. */
enum { J_NONE, J_HOME, J_PARTY, J_QUESTS, J_QUESTS_STATE, J_ALCHEMY, J_ALCHEMY_DIALOG, J_ITEMS, J_RECORDS };
static struct {
    int page;                       /* J_* */
    int sel;                        /* the chosen row of the page */
    int quest_state;                /* J_QUESTS_STATE: which state's list */
    int want_open;                  /* journal_show was called */
} g_j;

void journal_show(void) { g_j.want_open = 1; }
int journal_open(void) { return g_j.page != J_NONE || g_j.want_open; }

/* The save image as it is now: the adventure in use, or NULL. */
static const uint8_t* journal_slot_now(void) {
    uint32_t size;
    const uint8_t* img = backup_image(&size);
    int s = journal_slot(img, size);
    if (s < 0) return NULL;
    return img + s;
}

/* One row of a list (max what the in-game menu shows comfortably). */
#define JROWS 28
typedef struct { char text[160], right[80]; } JRow;
static JRow g_rows[JROWS];
static int g_nrows, g_shown;        /* g_shown: the list page is on the screen */

static void rows_clear(void) { g_nrows = 0; }

/* The party page: name, vocation and level; the right column the revocations. */
static void rows_party(const uint8_t* slot) {
    JournalMember m[4];
    int n = journal_party(slot, m, 4);
    if (!n) { snprintf(g_rows[g_nrows].text, sizeof g_rows[0].text, "(no party in the save yet)"); g_nrows++; return; }
    for (int i = 0; i < n && g_nrows < JROWS; i++) {
        JRow* r = &g_rows[g_nrows++];
        const char* v = journal_vocation_name(m[i].vocation);
        snprintf(r->text, sizeof r->text, "%s", m[i].name[0] ? m[i].name : "(no name)");
        if (v[0]) snprintf(r->right, sizeof r->right, "%s Lv %d", v, m[i].level);
        else snprintf(r->right, sizeof r->right, "Lv %d", m[i].level);
        if (m[i].revocations) {
            size_t l = strlen(r->right);
            snprintf(r->right + l, sizeof r->right - l, ", revoc. %d", m[i].revocations);
        }
    }
}

/* The quests page: the four states; each opens the quests of that state. */
static const char* const QUEST_STATE_NAME[4] = { "not on offer", "on offer", "in progress", "cleared" };
static void rows_quests(const uint8_t* slot) {
    int n[4];
    journal_quest_counts(slot, n);
    for (int s = 1; s <= 3 && g_nrows < JROWS; s++) {         /* on offer, in progress, cleared */
        JRow* r = &g_rows[g_nrows++];
        snprintf(r->text, sizeof r->text, "%s", QUEST_STATE_NAME[s]);
        snprintf(r->right, sizeof r->right, "%d", n[s]);
    }
}
/* The quests in one state, with their names from the cartridge. */
static void rows_quest_state(const uint8_t* slot, int state) {
    char name[96];
    for (int id = 0; id < JOURNAL_QUESTS && g_nrows < JROWS; id++) {
        if (journal_quest_state(slot, id) != state) continue;
        JRow* r = &g_rows[g_nrows++];
        journal_quest_name(id, name, sizeof name);
        if (name[0]) snprintf(r->text, sizeof r->text, "%s", name);
        else snprintf(r->text, sizeof r->text, "Quest %d", id);
        snprintf(r->right, sizeof r->right, "%d", id);
    }
    if (!g_nrows) { snprintf(g_rows[g_nrows++].text, sizeof g_rows[0].text, "(none)"); }
}

/* The alchemy page: the save's own counters, then the recipes. The right
 * column says whether you hold the ingredients. The known-recipes filter
 * (the save's per-recipe array) is this cycle's named gap: its indexing is
 * not established in any source this tree holds, so the whole book is shown
 * (docs/OPTIONS.md, the Journal's note). */
static void recipe_row(JRow* r, const JournalRecipe* rec, const uint8_t* slot) {
    char name[96];
    journal_item_name(rec->result, name, sizeof name);
    if (name[0]) snprintf(r->text, sizeof r->text, "%s", name);
    else snprintf(r->text, sizeof r->text, "Item %d", rec->result);
    int missing = 0, total = 0;
    for (int k = 0; k < 3; k++) {
        if (!rec->ing[k]) continue;
        total++;
        if (journal_have(slot, rec->ing[k]) < rec->cnt[k]) missing++;
    }
    if (total) snprintf(r->right, sizeof r->right, missing ? "need %d of %d" : "can make", missing, total);
    else r->right[0] = 0;
}
static void rows_alchemy(const uint8_t* slot) {
    JournalRecords rec;
    journal_records(slot, &rec);
    JRow* r = &g_rows[g_nrows++];
    snprintf(r->text, sizeof r->text, "Recipes known");
    snprintf(r->right, sizeof r->right, "%d of %d", rec.recipes_known, rec.recipes_known_of);
    r = &g_rows[g_nrows++];
    snprintf(r->text, sizeof r->text, "Alchemy performed");
    snprintf(r->right, sizeof r->right, "%d", rec.alchemy_performed);
    int n = journal_recipes();
    if (!n) { r = &g_rows[g_nrows++]; snprintf(r->text, sizeof r->text, "(the recipe book needs the game's ROM)"); return; }
    for (int i = 0; i < n && g_nrows < JROWS; i++) {
        JournalRecipe q;
        if (!journal_recipe(i, &q)) continue;
        recipe_row(&g_rows[g_nrows], &q, slot);
        g_nrows++;
    }
}

/* The items page: the bag, name and count from the cartridge and the save. */
static void rows_items(const uint8_t* slot) {
    int n = journal_bag_count(slot);
    if (!n) { snprintf(g_rows[g_nrows++].text, sizeof g_rows[0].text, "(the bag is empty, or nothing saved yet)"); return; }
    char name[96];
    for (int i = 0; i < n && g_nrows < JROWS; i++) {
        JournalItem it;
        if (!journal_bag(slot, i, &it)) break;
        JRow* r = &g_rows[g_nrows++];
        journal_item_name(it.id, name, sizeof name);
        if (name[0]) snprintf(r->text, sizeof r->text, "%s", name);
        else snprintf(r->text, sizeof r->text, "Item %d", it.id);
        snprintf(r->right, sizeof r->right, "x%d", it.count);
    }
}

/* The records page: every number the save keeps of the adventure. */
static void rows_records(const uint8_t* slot) {
    JournalRecords r;
    journal_records(slot, &r);
    struct { const char* label; char right[80]; } v[16];
    int n = 0;
    v[n].label = "Playtime"; snprintf(v[n].right, sizeof v[0].right, "%dh %02dm", r.playtime_h, r.playtime_m); n++;
    v[n].label = "Battles won"; snprintf(v[n].right, sizeof v[0].right, "%d", r.battles_won); n++;
    v[n].label = "Battles lost"; snprintf(v[n].right, sizeof v[0].right, "%d", r.battles_lost); n++;
    v[n].label = "Quests cleared"; snprintf(v[n].right, sizeof v[0].right, "%d", r.quests_cleared); n++;
    v[n].label = "Grottos cleared"; snprintf(v[n].right, sizeof v[0].right, "%d", r.grottos_cleared); n++;
    v[n].label = "Monsters defeated"; snprintf(v[n].right, sizeof v[0].right, "%d", r.monsters_defeated); n++;
    v[n].label = "Guests canvassed"; snprintf(v[n].right, sizeof v[0].right, "%d", r.guests_canvased); n++;
    v[n].label = "Accolades"; snprintf(v[n].right, sizeof v[0].right, "%d", r.accolades); n++;
    v[n].label = "Gold"; snprintf(v[n].right, sizeof v[0].right, "%ld", r.gold); n++;
    v[n].label = "Gold in the bank"; snprintf(v[n].right, sizeof v[0].right, "%ld", r.gold_bank); n++;
    v[n].label = "Mini medals"; snprintf(v[n].right, sizeof v[0].right, "%ld", r.mini_medals); n++;
    for (int i = 0; i < n && g_nrows < JROWS; i++) {
        JRow* row = &g_rows[g_nrows++];
        snprintf(row->text, sizeof row->text, "%s", v[i].label);
        snprintf(row->right, sizeof row->right, "%s", v[i].right);
    }
}

/* The ingredient list of a recipe, as words (the detail dialog of a recipe). */
static void recipe_text(const JournalRecipe* rec, const uint8_t* slot, char* out, size_t n) {
    size_t o = 0;
    char name[96], res[96];
    journal_item_name(rec->result, res, sizeof res);
    o += (size_t)snprintf(out + o, n - o, "Makes: %s (item %d)\n", res[0] ? res : "?", rec->result);
    for (int k = 0; k < 3 && o + 1 < n; k++) {
        if (!rec->ing[k]) continue;
        journal_item_name(rec->ing[k], name, sizeof name);
        int have = journal_have(slot, rec->ing[k]);
        o += (size_t)snprintf(out + o, n - o, "%dx %s (you hold %d)%s", rec->cnt[k], name[0] ? name : "item",
                              have, have < rec->cnt[k] ? "  MISSING" : "");
        if (k < 2 && rec->ing[k + 1] && o + 1 < n) out[o++] = '\n';
    }
    if (o && o + 1 < n && out[o - 1] != '\n') out[o++] = '\n';
    snprintf(out + o, n - o, "Recipe number %d", rec->number);
}

void journal_tick(const struct ModUi* ui) {
    if (!ui) return;
    if (g_j.want_open) {                                   /* asked for from the menu: open under the in-game menu */
        g_j.want_open = 0;
        g_j.page = J_HOME;
        g_j.sel = 0;
        ui->menu_open();
        g_shown = 0;
    }
    if (g_j.page == J_NONE) return;
    if (g_j.page == J_ALCHEMY_DIALOG) {                    /* a recipe's ingredients: answered? */
        if (ui->dialog_result() == -1) return;              /* still open */
        g_j.page = J_ALCHEMY;
        g_shown = 0;
    }

    const uint8_t* slot = journal_slot_now();
    if (g_shown) {                                         /* the page is on the screen: what was chosen? */
        int r = ui->list_result();
        if (r == -2) return;                               /* still open */
        if (r == -1) {                                     /* back */
            g_shown = 0;
            if (g_j.page == J_HOME) { g_j.page = J_NONE; return; }
            g_j.page = (g_j.page == J_QUESTS_STATE) ? J_QUESTS : J_HOME;
            g_j.sel = 0;
        } else {
            g_shown = 0;
            g_j.sel = r;
            switch (g_j.page) {
            case J_HOME:
                switch (r) {
                case 0: g_j.page = J_PARTY; break;
                case 1: g_j.page = J_QUESTS; break;
                case 2: g_j.page = J_ALCHEMY; break;
                case 3: g_j.page = J_ITEMS; break;
                case 4: g_j.page = J_RECORDS; break;
                }
                g_j.sel = 0;
                break;
            case J_QUESTS:
                g_j.quest_state = r + 1;                   /* the states, in the order shown */
                g_j.page = J_QUESTS_STATE;
                g_j.sel = 0;
                break;
            case J_ALCHEMY: {                              /* a recipe: its ingredients, in a dialog */
                if (r < 2) break;                          /* the two counters are not recipes */
                JournalRecipe rec;
                if (journal_recipe(r - 2, &rec)) {
                    char text[800];
                    recipe_text(&rec, slot, text, sizeof text);
                    ui->dialog("Journal: a recipe", text, NULL, 0, 0, 0);
                    g_j.page = J_ALCHEMY_DIALOG;
                }
                break;
            }
            }
        }
        if (g_j.page == J_NONE || g_j.page == J_ALCHEMY_DIALOG) return;
    }

    /* (re)build the page's rows and show them */
    rows_clear();
    switch (g_j.page) {
    case J_HOME: {
        static const char* const PAGES[] = { "Party", "Quests", "Alchemy", "Items", "Records" };
        for (int i = 0; i < 5 && g_nrows < JROWS; i++) snprintf(g_rows[g_nrows++].text, sizeof g_rows[0].text, "%s", PAGES[i]);
        break;
    }
    case J_PARTY: rows_party(slot); break;
    case J_QUESTS: rows_quests(slot); break;
    case J_QUESTS_STATE: rows_quest_state(slot, g_j.quest_state); break;
    case J_ALCHEMY: rows_alchemy(slot); break;
    case J_ITEMS: rows_items(slot); break;
    case J_RECORDS: rows_records(slot); break;
    default: g_j.page = J_NONE; return;
    }
    const char* items[JROWS], * rights[JROWS];
    for (int i = 0; i < g_nrows; i++) { items[i] = g_rows[i].text; rights[i] = g_rows[i].right[0] ? g_rows[i].right : NULL; }
    static const char* const TITLES[] = { "Journal", "Journal: the party", "Journal: quests", "Journal: quests",
                                           "Journal: the recipe book", "Journal: a recipe", "Journal: the bag", "Journal: records" };
    int title = g_j.page - 1;
    if (title < 0 || title > 7) title = 0;
    ui->list(TITLES[title], items, rights, g_nrows, g_j.sel,
             "A / Enter: choose     B / Esc: back");
    g_shown = 1;
}
