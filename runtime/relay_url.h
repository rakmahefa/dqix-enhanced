/* The relay for playing with friends far away (relay.h, tools/relay): set by
 * tools/relay/deploy-relay.bat's output. Empty: no relay (friends then need
 * a direct connection). DQIX_RELAY overrides it (tests).
 *
 * Fork decision (docs/RELEASE.md, cycle 2 M2): this fork ships its own relay,
 * not upstream's — upstream's worker version-gates against upstream's own
 * releases and would reject this fork's builds, and this fork's players must
 * not spend upstream's daily request allowance. Empty until this fork's own
 * worker is deployed (tools/relay/deploy-relay.bat); join-by-code, the daily
 * count and research uploads return with it. */
#pragma once
#define DQIX_RELAY_URL ""
