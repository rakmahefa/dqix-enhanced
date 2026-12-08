/* Tag-mode exchange grace (Game > Tag-mode exchange grace, settings.ini's
 * canvass_grace, off by default): the last frame of a canvassed guest
 * card goes out before the link is ended, so the peer keeps the whole
 * card. The port plan's M2, after DQ9Recompiled's canvass grace
 * (src/hooks/canvass_exchange.cpp and its sites in config/hooks/
 * dq9_arm9_ov003.toml; birabittoh, MIT).
 *
 * Both sides of a canvass send their 224-byte card as 12-byte messages,
 * five per MP frame; each frame the exchange state (ov003: the host
 * func_02171764, the child func_02171ba0) asks the all-sent checker
 * (func_0205e488: the send queue is empty and the outgoing frame holds
 * no message) and, once it says so and the peer's card is in, the next
 * frame ends the link. As "sent" turns true before the MP frame that
 * carries the last messages is on the air, the end request can beat
 * it: the peer never gets the end of the card and drops the round.
 * Their fix: sent only counts once it has held for a few frames.
 *
 * Here the checker is wrapped (main 0x0205e488; the European ROM moves
 * it to 0x0205e498, +0x10, and region.py carries the wrap entry). The
 * wrap gates on the caller's return address - the two canvass sites
 * (0x02171840 host, 0x02171C98 child, verified in this fork's own
 * relocs; in an overlay, so the same address in both regions) - so the
 * checker's other callers (the guestbook and the field's link code,
 * ov017 and ov026) pass through untouched. The all-sent answer is then
 * held for the first five calls, passing on the sixth, resetting
 * whenever it reads not-sent: their frame half. Their MP-frame half
 * (two more MP frames on the link, against relay bursts) needs a
 * counter this fork's wifi layer does not expose yet - recorded as the
 * port's open item with its exit criterion (REVIEW.md); over this
 * fork's lockstep session net a call is a frame, so the six-call grace
 * holds the same order. Off = pass-through. Deterministic: it only
 * delays one branch of the game's own exchange. */
#include "nds.h"

#include "canvass_exchange.h"

#define HOST_SITE 0x02171840u   /* ov003, right after the host's all-sent call */
#define CHILD_SITE 0x02171C98u /* ov003, right after the child's */
#define GRACE_CALLS 6           /* sent passes on the sixth all-sent call */

static int g_canvass_grace;
static int g_held;

void canvass_grace_set(int on) { g_canvass_grace = on != 0; g_held = 0; }
int canvass_grace_enabled(void) { return g_canvass_grace; }

/* func_0205e488 (main, wrap.txt): "was everything sent" - called each
 * frame by the canvass exchange states, and by the guestbook and the
 * field's link code (those pass through). */
void wrap_canvass_exchange_orig(Cpu* c);
void wrap_canvass_exchange(Cpu* c) {
    wrap_canvass_exchange_orig(c);
    if (!g_canvass_grace) return;
    const uint32_t lr = c->r[14];
    if (lr != HOST_SITE && lr != CHILD_SITE) return;  /* only the canvass exchange */
    if (c->r[0] == 0) { g_held = 0; return; }          /* not all sent: the grace resets */
    g_held++;
    if (g_held < GRACE_CALLS) c->r[0] = 0;             /* held: the first five calls */
}
