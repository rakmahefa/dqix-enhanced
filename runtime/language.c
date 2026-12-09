/* Language, switched while the game runs (Game > Language: switch at
 * once, settings.ini's language_hot_switch, off by default,
 * experimental): with it on, choosing a language in the Game menu
 * applies at once - the menus, dialogue, item names and battles take
 * the new language as each is next loaded - instead of at the next
 * start. The port plan's M6, after DQ9Recompiled's language switch
 * (src/hooks/language.cpp; birabittoh, MIT). The European ROM: its
 * files carry the five languages; the USA ROM is in English and the
 * menu's language rows stay off for it, as they always were.
 *
 * DQ9 picks the language each time it loads a text file: 0x0200fb08
 * (USA; their 0x0200FB10, +0x10) reads the firmware language before
 * every load and keeps it in the context at 0x020F33D8+5, and their
 * port's first hook reaches that read mid-function inside
 * OS_GetOwnerInfo. This fork owns the firmware: the boot code leaves
 * the user settings in main RAM (runtime/main.c boot_firmware copies
 * the image io7.c builds, the language in the flags at +0x64 =
 * 0x027FFCE4), and the game reads that mirror - so the switch writes
 * the mirror, and the game's own refresh (58 callers in this fork's
 * map) carries it to the context byte before every later load. No
 * hook needed for the override half; the fork's own mechanism is
 * already the seam.
 *
 * What stays in the old language until reloaded: the one text set the
 * game loads once per session - the articles and standard strings,
 * whose loader (func_020e5114 USA, their 0x020E5124, +0x10; one caller
 * in this fork's map, the field loop's frame function) runs at the
 * session's start. Their port calls the loader again from a hijacked
 * loop instruction; this fork calls it through dispatch_call
 * (runtime/cpu.h - the vanish mod's own pattern: the game's functions
 * called by address, the recompiled one when the recompiler made one
 * there) from a wrap on G3_SwapBuffers (func_020d86d0, chained after
 * the M6 second_screen wrap on the same function), gated on the
 * caller - the field loop's swap call returns to 0x0218C7AC, an
 * overlay address, the same in both regions, their own gate - so the
 * reload lands at a pass boundary, exactly where their field driver
 * runs it: after the swap that ended the pass, the caller-saved
 * registers (which the swap's caller holds nothing live in, and which
 * the recompiled caller keeps in its own variables anyway) put back
 * after.
 *
 * What is deliberately not ported - the M6 record (docs/PORTS.md), each
 * with its blocker: the camp menu's text (their hook learns the camp
 * object at ov002 0x02155C34, mid-function in the step at 0x02155C18,
 * r5 = the object - a wrap sees neither the pointer nor the state
 * write it drives; the menu keeps its old language until the next
 * field, their own fallback behaviour), the spell and ability names
 * (their file-manager dance is all-entries here and dispatch-callable,
 * but it rides the game's async file states, which no ROM here has
 * verified - the wave's named follow-up, its mechanism recorded), the
 * title's text and logo (the reload parses into memory of its own
 * through a heap redirect whose two sites sit mid-function in the
 * parsers, ov023 0x021FA670 and 0x021F7AD0 - the camera-clamp class),
 * and the Japanese half (their own rule: only a JP-carrying cartridge;
 * this fork's region set is USA-first with the European ROM beside
 * it, tools/region.py - no JP cartridge in scope, and the game itself
 * maps a language its files lack to English).
 *
 * Off by default: with the option off nothing is written and nothing
 * is called - the menu keeps the boot-time behaviour ("the next time
 * it starts"), byte for byte the old game. On, and with no language
 * change asked, the swap wrap reads only its own state (and the
 * return address, a register) and passes through - the corpus case
 * asserts the identity (language_hot_closed). Deterministic: the one
 * write goes to the fork's own firmware mirror, the one call is the
 * game's own loader at a pass boundary.
 *
 * Unverified on a real ROM here (the GPC2 rule): the loader entry and
 * its sole caller, the swap and its seven callers are this fork's own
 * map; the arena and slot addresses, the mirror cell and the load
 * steps are DQ9Recompiled's documented reverse engineering.
 * Experimental while it is. */
#include "nds.h"

#include "language.h"

#define CTX 0x020F33D8u                 /* the main loop's context */
#define FW_LANGUAGE_FLAGS 0x027FFCE4u   /* the boot code's mirror of the firmware user settings, +0x64: bits 0-2 the language */
#define SESSION_TEXT_ARENA 0x02153680u  /* the session tables' arena descriptor (set up by the field loop) */
#define SESSION_TEXT_SLOT 0x02153694u   /* the first of the two 24-byte slots: bit 31 once it holds a table */
#define FIELD_LOOP_SWAP_RETURN 0x0218C7ACu  /* ov17: the field loop's bl G3_SwapBuffers, an overlay address, both regions alike */
#define SWAP_USA 0x020D86D0u            /* G3_SwapBuffers, USA numbers (the dispatch_call's "from") */

static int g_lang_hot;                  /* the option */
static int g_lang_wanted;               /* the language asked for (1-5), 0 = none asked */
static int g_lang_session;              /* what the session tables were loaded in, 0 = not yet */

void language_hot_switch_set(int on) { g_lang_hot = on != 0; }
int language_hot_switch_enabled(void) { return g_lang_hot; }

/* the game's own rule (their language.cpp): a code the game has no text
 * for - Japanese, Chinese, Korean, anything past the five - becomes
 * English */
static uint32_t game_language(uint32_t code) {
    return code >= 2 && code <= 5 ? code : 1;
}

/* the switch itself: called from the Game menu's language rows (the
 * European ROM only - the rows are off for the USA one, which is in
 * English). Writes the firmware mirror's language bits; the game's own
 * refresh before every later text load carries it to the context, and
 * the swap wrap below reloads the session tables. With the option off
 * the frontend does not call this at all. */
void language_switch_now(int code) {
    if (code < 1 || code > 5) return;
    g_lang_wanted = code;
    const uint32_t flags = mem_read16(FW_LANGUAGE_FLAGS);
    mem_write16(FW_LANGUAGE_FLAGS, (flags & ~7u) | (uint32_t)code);
}

/* func_020e5114 (main, wrap.txt language_session): the session text
 * loader, called once at the session's start by the field loop's frame
 * function (its sole caller) and by the swap wrap's dispatch when a
 * switch reloads it. It loads in the language the game reads - the
 * mirror, through the game's own refresh - which is what it loaded. */
void wrap_language_session(Cpu* c);
void wrap_language_session_orig(Cpu* c);
void wrap_language_session(Cpu* c) {
    g_lang_session = (int)game_language(mem_read16(FW_LANGUAGE_FLAGS) & 7u);
    wrap_language_session_orig(c);
}

/* A main-module address in USA numbers -> this ROM's: the European ROM
 * has 16 bytes more near the start of the main code (tools/region.py's
 * EUR_SHIFTS; the vanish mod's own copy of the same helper). */
static uint32_t usa_main(uint32_t a) {
    return rom_is_eur() ? (a >= 0x0200FB20u && a < 0x020EEBD0u ? a + 0x10u
               : a >= 0x0200F3B8u && a < 0x0200FB20u ? a + 8u : a) : a;
}

/* func_020d86d0 (main, wrap.txt language_swap - the outermost of the
 * two M6 wraps on G3_SwapBuffers, second_screen chained inside it):
 * once per presented frame. After the pass ends - the field loop's
 * call, battles included (the field loop runs them) - a switch
 * reloads the session text tables through the game's own loader, at
 * a pass boundary. */
void wrap_language_swap(Cpu* c);
void wrap_language_swap_orig(Cpu* c);
void wrap_language_swap(Cpu* c) {
    wrap_language_swap_orig(c);
    if (!g_lang_hot || !g_lang_wanted) return;
    if (c->r[14] != FIELD_LOOP_SWAP_RETURN) return;   /* only the field loop's passes */
    if (g_lang_session == (int)game_language(g_lang_wanted)) return;
    /* the session tables live? (the arena set up and a table in the first slot) */
    const uint32_t arena = mem_read32(SESSION_TEXT_ARENA);
    if (arena == 0 || (mem_read32(SESSION_TEXT_SLOT) & 0x80000000u) == 0) return;
    /* the loader, called as the game's own code: the caller-saved
     * registers are put back after (the swap's caller holds nothing
     * live in them), the callee-saved ones the loader preserves
     * itself, as every guest function does. */
    const uint32_t r0 = c->r[0], r1 = c->r[1], r2 = c->r[2], r3 = c->r[3], r12 = c->r[12];
    dispatch_call(c, usa_main(0x020E5114u), SWAP_USA);
    c->r[0] = r0; c->r[1] = r1; c->r[2] = r2; c->r[3] = r3; c->r[12] = r12;
}
