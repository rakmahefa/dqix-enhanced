/* The Journal (Game > Journal): quests, party progress, alchemy and items,
 * read out of the save the game itself keeps. runtime/journal.c is the whole
 * feature; this is what the frontend and the tests call. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* The state of one quest, as the save keeps it (four bits a quest): 0 not on
 * offer, 1 on offer, 2 taken, 3 cleared (the DQIX save editor's values). */
enum { JQ_NONE = 0, JQ_OFFERED = 1, JQ_TAKEN = 2, JQ_CLEARED = 3 };
enum { JOURNAL_QUESTS = 204 };                      /* the save's quest table, ids 0..203 */

/* One party member, out of the save's character records. */
typedef struct {
    char name[16];                                  /* the game's own text, decoded */
    int vocation;                                   /* 0..12 (Guardian..Ranger) */
    int level;                                      /* of the current vocation */
    int revocations;                                /* of the current vocation */
} JournalMember;

/* The numbers page, each field straight from the save. */
typedef struct {
    int playtime_h, playtime_m, playtime_s;
    int multiplayer_h;
    int battles_won, battles, battles_lost;
    int quests_cleared, grottos_cleared;
    int accolades, guests_canvased;
    int monsters_defeated, items_collected, wardrobe_collected;
    int recipes_known, recipes_known_of;            /* the save's own count, and 471 */
    int alchemy_performed;
    long gold, gold_bank, mini_medals;
} JournalRecords;

/* One alchemy recipe, out of the cartridge's recipe table. */
typedef struct {
    int number;                                     /* the recipe's own number, 1..471 */
    int result;                                    /* the item it makes */
    int ing[3], cnt[3];                            /* up to three ingredients; 0 = none */
} JournalRecipe;

/* One item of the bag (or held by a member), as the save keeps it. */
typedef struct {
    int id, count;
} JournalItem;

/* The save's own image comes from runtime/card.c's `backup_image`
 * (declared in runtime/nds.h: the save chip as the game wrote it). The tests
 * provide their own. */

/* ---- the data layer, pure: everything takes the save image the caller holds */
/* The offset of the first real adventure slot in a save image (0 or 0x8000),
 * or -1 if neither half is a valid DQIX save (the magic and the three
 * CRC-32s, the rule card.c already uses). */
int  journal_slot(const uint8_t* img, uint32_t size);
/* The four party members in order (the save keeps the party after the standby
 * characters); the number found. */
int  journal_party(const uint8_t* slot, JournalMember* out, int max);
int  journal_quest_state(const uint8_t* slot, int id);          /* JQ_* */
void journal_quest_counts(const uint8_t* slot, int n[4]);       /* how many in each state */
void journal_records(const uint8_t* slot, JournalRecords* r);
/* The bag: every kind's array, ids 0xFFFF = empty walked past. */
int  journal_bag_count(const uint8_t* slot);
int  journal_bag(const uint8_t* slot, int i, JournalItem* out); /* 0..count-1; 1 found */
int  journal_have(const uint8_t* slot, int item_id);           /* how many of it you hold */

/* ---- the cartridge layer: names and recipes from the player's own ROM.
 * Each call re-reads what it needs the first time only; without a ROM (or
 * without that file) the names fall back to the number and the recipes
 * return 0 — the journal still works, in numbers. */
void journal_item_name(int item_id, char* out, size_t n);       /* "" if unknown */
void journal_quest_name(int quest_id, char* out, size_t n);    /* "" if unknown */
int  journal_recipes(void);                                     /* how many there are, 0 if none */
int  journal_recipe(int i, JournalRecipe* out);                /* 0..count-1 */
const char* journal_vocation_name(int v);                      /* "Warrior"...; "" unknown */

/* ---- the UI (frontend_sdl.c drives it; nothing here waits, so a session
 * with friends goes on while the journal is open) */
struct ModUi;                                                   /* runtime/mod_ui.h */
void journal_show(void);                                        /* Game > Journal */
void journal_tick(const struct ModUi* ui);                      /* once a frame while the game has its window */
int  journal_open(void);                                        /* is it on the screen */
