/* Skip text (Game > Skip text, settings.ini's skip_text, off by default):
 * while B is held, a message box still printing its text shows the rest
 * of the box at once, up to the next page break, wait or choice - the
 * game's own stops. The port plan's M2, after DQ9Recompiled's skip text
 * (src/hooks/text_instant.cpp; birabittoh, MIT).
 *
 * Their hook sets the print step's characters-per-frame register to
 * 0x1000 while B is held. The print step (func_02065990, reached through
 * the state table at 0x020444DC) is recompiled here, and a wrap cannot
 * reach a register computed mid-function - but that register only feeds
 * one thing: the accumulator at mgr+0x80 gains (characters << 4) each
 * printing frame (a 4-bit fraction), and the game then prints the whole
 * characters and keeps the fraction. So the wrap adds 0x1000 << 4 to the
 * accumulator at the step's entry while B is held: the same huge
 * advance, spent the same way, and the game still stops at its own
 * stops.
 *
 * The message manager is found as their code finds it: the owner literal
 * at 0x020421BC, the manager at owner+28. B is bit 1 of the game's key
 * object at 0x02114E30 (u16 held, u16 held-last-frame). The poke happens
 * only while text remains (mgr+0x78, the next character, before mgr+0x6C,
 * the length), so a box waiting at a stop does not bank a whole instant
 * page for later. Known deviation (REVIEW.md): a stop reached with B
 * held can leave one poked frame's worth in the fraction, so the page
 * after the box resumes may print faster once even with B released -
 * their register is spent only while printing. Off by default: with the
 * option off the wrap reads and writes nothing and only passes through.
 *
 * Unverified on a real ROM here (the GPC2 rule): the sites and offsets
 * are DQ9Recompiled's documented reverse engineering, cross-read against
 * this fork's symbol map (func_02065990, the print step). Experimental
 * while it is. Deterministic: it only adds to an accumulator the game
 * itself consumes. */
#include "nds.h"

#include "skip_text.h"

#define OWNER_LITERAL 0x020421BCu /* the message owner's address, as a literal */
#define OWNER_MANAGER 28u         /* the message manager hangs at owner+28 */
#define KEYS 0x02114E30u          /* the game's key object: u16 held, u16 last */
#define KEY_B 0x0002u             /* B is bit 1 */
#define MGR_LENGTH 0x6Cu          /* s16: the text's length */
#define MGR_NEXT_CHAR 0x78u       /* s16: the next character to print */
#define MGR_ACCUMULATOR 0x80u     /* s32: whole characters << 4, the low 4 bits the fraction */
#define INSTANT_CHARS 0x1000u     /* their per-frame value: 4096 characters */

static int g_skip_text;

void skip_text_set(int on) { g_skip_text = on != 0; }
int skip_text_enabled(void) { return g_skip_text; }

/* func_02065990 (main, wrap.txt): the message manager's print step, once
 * per frame while a message box is up. */
void wrap_skip_text_orig(Cpu* c);
void wrap_skip_text(Cpu* c) {
    if (g_skip_text && (mem_read16(KEYS) & KEY_B) != 0) {
        const uint32_t owner = mem_read32(OWNER_LITERAL);
        const uint32_t mgr = owner != 0 ? mem_read32(owner + OWNER_MANAGER) : 0;
        if (mgr != 0 &&
            (int16_t)mem_read16(mgr + MGR_NEXT_CHAR) < (int16_t)mem_read16(mgr + MGR_LENGTH))
            mem_write32(mgr + MGR_ACCUMULATOR,
                        mem_read32(mgr + MGR_ACCUMULATOR) + (INSTANT_CHARS << 4));
    }
    wrap_skip_text_orig(c);
}
