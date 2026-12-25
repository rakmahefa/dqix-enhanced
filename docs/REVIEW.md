# Code review — cycle 1 (M1)

The review M1 asks for: the risky core read once, its invariants and weak
points written down, and every known defect given a severity. Findings are
grouped by module and carry the decision taken (fix now, fix in M2, harden in
M3, or deliberately leave alone with the reason).

Reviewed in cycle 1: `runtime/air.c`, `runtime/session.c`, `runtime/relay.c`,
`runtime/wfc.c`, `tools/relay/worker.js`, `tools/launcher/launcher.cpp`, and a
targeted pass over `runtime/gpu3d.c`, `runtime/gl_render.c`,
`runtime/menu_ingame.c` (polygon clipping, vertex buffers, texture upload
paths, text fitting) rather than a full line-by-line read. `runtime/wifi.c` and
`runtime/frontend_sdl.c` are the largest files we did **not** read this cycle;
they are first in line for cycle 2.

Severity: **P0** data loss / crash / broken session · **P1** wrong behaviour ·
**P2** cosmetic, hardening, or developer-facing.

## Triage of what is known

The tracker has no open issues (0 open on `rakmahefa/dqix-enhanced` as of
2026-11-27), so the defect list is one the upstream roadmap carried (that
document was removed with the upstream-sync retirement). Proposed labels, to
be mirrored into issues as they are worked:

| Report | Where | Severity | Cycle |
|---|---|---|---|
| Turnstile in Gortress's prison drawn away from its shadow, one arm stretched across the floor (also Classic) | upstream roadmap, v35 | P1 | M2 |
| Letters cut short in battle panels ("Lv '1") | upstream roadmap, v35 | P1 | M2 |
| Zoom menu smears (Dynamic Widescreen) | upstream roadmap, v35 | P2 | M2 |
| Flicker after leaving the attribute-points menu | upstream roadmap, v35 | P2 | M2 |
| Paler backup sky visible at the far sides in battles | upstream roadmap, v35 | P2 | M2 |
| Upover inn window light flickers (not on a DS) | upstream roadmap, v35 | P2 | M2 |
| Lag with four players | upstream roadmap, polish | P1 | M2 (measured first) |
| Relay hit Cloudflare's 100,000-request daily cap (2026-10-30) | upstream roadmap, polish | P1 | M2 |
| A coup de grâce goes wrong in some battles (no report yet) | upstream roadmap | P1 | open — needs an F10 report |
| One test save never canvasses another in tag mode | upstream roadmap, loose ends | P2 | open |
| 528 small jump stubs on the slower dispatch path | upstream roadmap, loose ends | P2 (speed) | M2 |
| macOS claimed experimental, never run on a real Mac | `README.md` | P2 (claim) | M5 |
| Steam Deck claimed "on the way" / experimental, untested | `README.md`, upstream roadmap | P2 (claim) | M4/M5 |

No P0 is known. The two P1 code defects (turnstile, cut letters) are both in
the recompiled core and both need a reference emulator frame to close, which is
why they lead M2 rather than being patched blind.

## `runtime/air.c` — shared memory between consoles

**Invariants (sound, keep them).** One ring per sender, single writer, so no
locks; `wr` published with a release store and read with an acquire load
(`st`/`ld`); a receiver's `rd[me][k]` is written only by that receiver; the deaf
window (`g_deaf_until`) is derived from ticks only, so every PC drops the same
frames and a session cannot drift because one PC was faster.

- **P2 — `air_input_put` keeps writing past the ring when the reader is `gone`.**
  The wait loop is `while (c - read >= INRING && !con[k].gone)`, so a console
  that left stops blocking the writer, which is intended; but the ring index
  then collides with what `air_input_peek` still answers for the last
  `INRING` frames. A late `air_input_get` (a hidden console catching up) can
  read inputs of another frame. Low impact today because a `gone` console is
  also told `AIR_INPUT_END`, but the two mechanisms should not depend on each
  other. Decision: add a comment and an explicit early-return on `gone` in the
  peek path when the frame is older than the ring, in M3.
- **Note.** `air_wait_describe` / `air_status` are used from the network thread
  while written from the game thread; fields are plain `int`/`double`, so a
  torn read is possible in the diagnostic strings only. Not a bug we will
  spend a cycle on, but it is why those strings occasionally show a stale
  tick.

## `runtime/session.c` — lobby, lockstep, hosted consoles

**Invariants (sound).** One message-prefixed stream per peer, length-prefixed
and re-framed by `peer_msg`; inputs are ring-buffered through `air.c` so the
lockstep does not need the network thread to be in step; a build fingerprint
(`build_id`) is exchanged and merely logged, not enforced — only
`DQIX_VERSION` is, which is the right call (separately compiled builds are
usually byte-identical in behaviour).

- **P1 — desync detection can go silent.** `got_hash` keeps at most 64 pending
  fingerprints (`g_pending[64]`); beyond that a new one is dropped without a
  trace.   A long stall is exactly when many arrive at once, so the moment
  detection matters most is the moment it can thin out. **Fixed in M2:**
  `got_hash` counts the drops and writes one `front.log` line per dropped
  fingerprint (frame, player, running total); the player-facing behaviour is
  unchanged.
- **P2 — the network thread wakes every millisecond.** `net_thread` ends each
  pass with `sleep_ms(1)`, doing `peer_io` on up to four sockets, `send_mine`,
  `check_hashes`, `check_children` and `watch` each time. That is 1000 wakeups
  per second per player whether or not anything happened. Measured cost is not
  known yet (see `docs/PERF.md`), so it is listed, not changed: the fix is to
  block on `select` with the same 1 ms ceiling and only run the periodic work
  when its own timer expired.
- **P2 — `kill(0, SIGTERM)` in `kill_children`.** Intentional and guarded: the
  process becomes its own group leader first (`setpgid(0, 0)`), so it only
  reaches our own hidden consoles. Kept; noted so a future reader does not
  "fix" it into a leak of orphan consoles.
- **P2 — `session_boot` spins on the main thread** (`while (g_state != 3)`)
  calling `session_lobby_hook` or sleeping 10 ms. Fine for a lobby screen, but
  it is also the path taken when a join fails, so the game cannot start its
  own frame loop; if the lobby hook ever goes away, this becomes a 100 Hz spin.

## `runtime/relay.c` — WebSocket client and TCP bridge

**Invariants (sound).** Every message is `[type, id, data...]`; a host's
`RM_MULTI` bundle is length-prefixed per 64 KB piece and the receiver's
`total` computation in `flush_all_host` matches the writer's header size
exactly; `R.c[id]` is indexed by a byte, so `MAXC` 256 covers the protocol's id
space legitimately.

- **P2 — `ws_recv` accumulates fragments with no upper bound.** Each fragment
  is capped at 16 MiB, but a message made of many fragments is reallocated
  without a total limit, and the payload is then `realloc`'d again per
  fragment. A hostile or broken relay can make the client allocate until the
  OS says no. **Fixed in M2:** a whole message is capped at 16 MiB and the
  connection is treated as ended if it exceeds that; the same edit checks the
  `realloc` result.
- **P2 — allocation results are not checked** in `send_msg`, `flush` and
  `flush_all_host`. A failed `malloc` there is a crash at the exact moment the
  machine is already under pressure. Decision: fold into the same hardening
  pass as above.
- **Note.** `COALESCE_MS 30` is a latency/size trade-off, not a bug: it is the
  first knob M2's relay work should measure (fewer messages = the daily cap
  lasts longer, but every byte waits up to 30 ms).

## `runtime/wfc.c` — the built-in Nintendo Wi-Fi server

**Invariants (sound).** Answers are built from the same files on every PC of a
session, and its RNG is a private deterministic LCG (`wfc_rand`) rather than
the C library's, so a download looks identical on every console. The NoSSL
patch rewrites only strings that name Nintendo's servers or the download path,
and only in main RAM.

- **P2 — the NoSSL patch assumes 4-byte alignment.** `wfc_frame` walks
  `0x200000..0x300000` in steps of 4 and only tests `p[0] == 'h'`. It works
  today because the game's strings are word-aligned, but an unaligned string
  would be silently skipped and the login would fail with a certificate error
  that looks like a network problem. Decision: leave the fast path, and add a
  one-line diagnostic when a `https://` string exists unaligned but was not
  patched (M3).
- **P2 — `http()` does not check its allocation** (`malloc(4096 + 65536)`) and
  assumes the request buffer is NUL-terminated (`sscanf`, `strstr`). **Fixed
  in M2:** the function documents the NUL-termination contract (the caller
  terminates after every chunk) and returns `NULL` when its allocation fails;
  the caller then drops the connection rather than crashing.
- **Note.** `wfc_frame`'s scan measures 0.017 ms per frame (see
  `docs/PERF.md`), i.e. ~0.1 % of a frame. It is not a hotspot; do not
  "optimise" it into a cache without a new measurement.

## `tools/relay/worker.js` — the Cloudflare Worker

- **Invariants (sound).** A code is 8 characters from a 32-letter alphabet
  (~10^12), one host per code, join ids reused only after they are freed, and
  every send is wrapped in `safe()` so a departed socket cannot take the room
  down.
- **P2 — no per-address session cap and no lifetime limit.** The only limit is
  Cloudflare's daily request allowance; a code that leaks lets anyone holding
  it join, and a session can stay up indefinitely. The upstream roadmap
  (removed) already asked for both (`the relay caps sessions per address and
  how long one can last`).
  Decision: M2, with the relay message-count work.

## `runtime/gpu3d.c` and `runtime/gl_render.c`

- **P2 — `clip_plane` writes into `Vtx temp[10]` without a bound.** Ten is
  exactly the worst case for a 4-vertex polygon clipped against one plane
  (4 kept + 2 new per offending vertex, plus the 2 carried when
  `clipstart == 2`). Nothing today produces a polygon with more vertices, so
  this is not a live bug — but a stack overflow here would corrupt the frame
  silently. Decision: keep the array, add the explicit bound and a debug
  assert (M3, with the golden corpus so a regression is visible).
- **Note — `gl_render.c`'s fixed scratch buffers are correct but tight.**
  `static uint8_t big[64 * TXG_S * 64 * TXG_S * 4]`, `up_src[256 * 256 * 4]`
  and `g_upbuf = malloc(512 * 512 * 16)` match the guards that gate them
  (`*w * *h <= 256 * 256`, `f <= 4`), so the upscaled output lands exactly at
  the buffer size. They are shared statics, which is only safe because texture
  upload happens on the render thread; that assumption should be written down
  where the buffers are declared.

## `tools/launcher/launcher.cpp`

- **P2 — `pageName(Page)` is defined and never used** (`launcher.cpp:158`), so
  every build prints
  `warning: 'std::string pageName(Page)' defined but not used`. The build does
  not use `-Werror`, so it is invisible in CI. **Fixed in M2:** deleted; the
  sidebar keeps its own display names. Do not add `-Werror` until the tree is
  warning-clean.


## Merge-surface review — cycle 2 (M1)

The read M1 asks for before merging upstream v36.5: what the 97 commits actually
bring, where the merge will conflict, and what must be decided or done in the
merge commit itself. Method: the surface measured (`git diff --shortstat
21dd0a1 2a0adfd`, the numbers verified exact), a dry-run merge
(`git merge-tree --write-tree dev 2a0adfd`), and a targeted read of the files
the conflict surface and the feature table point at.

### Surface verified (base 21dd0a1 "Stable v34" -> upstream 2a0adfd v36.5)

97 commits, 168 files, +15,843/-313 — the figures are exact.

| Area | Files | What comes |
|---|---|---|
| `runtime/` | 50 (25 new, 25 modified) | cheats engine (`mod_cheats.c`, `mod_cheatmenu.c`, `mod_cheatcore.h`, `livepatch.c`, one file per cheat: `firststrike.c`, `forcebtl.c`, `lowexp.c`, `noflee.c`, `vanish.c`, `challenges.c`), chat (`chat.c/h`), save slots (`saveslots.c/h`), research mode (`research.c/h`), shadow runs (`shadow.c/h`), open-rooms client + `net_leave.c` (clean guest leave), macOS shared-memory fix (`air.c`), quiet-connection give-up (`session.c`, #74), relay protocol 2 (`relay.c/h`), `relay_url.h` (the relay address in its own file), preset-defaults and menu changes (`frontend_sdl.c`, `menu_*`), 3D/2D renderer changes (`gpu3d.c`, `gpu2d.c`, `gl_render.c/h`) |
| `cheats/` | 59 new | `about.tsv`, `verified.txt`, 57 `codes/*.txt` — the code data, applied by the runtime engine, never patched into a shipped file |
| `tools/` | 17 (10 new, 7 modified) | `tools/cheats/` (catalog, apply_code_mods, livepatch, rom_text — the ROM-hack build tools), `tools/research/` (fetch-research.bat/.ps1, schedule-fetch-research.bat, replay.sh, tracediff.py), `rpath_origin.py`; worker.js +456 (see relay findings) |
| `docs/` | 8 | cheats and research docs new; mods and technical docs updated (since removed); 4 new screenshots |
| `backdrops/` | 5 new | menu/chargen/equip backdrop art — the corpus needs widescreen-layout cases for them (merge duty) |
| `.github/` | 1 | the upstream AppImage workflow — stays deleted here (declared `deleted-upstream`) |
| `recomp/` | 1 | minor |

### The conflict surface (dry-run merge, exact)

| File | Kind | Standing |
|---|---|---|
| `.gitignore` | content | `shared` — within the conflict set |
| `README.md` | content | `shared` — within the conflict set |
| `runtime/relay.c` | content | **upstream path — violates the conflict-set rule; decision below** |
| former AppImage workflow | modify/delete | expected: stays deleted (`deleted-upstream` guard) |
| former upstream roadmap | modify/delete | expected: stays deleted (`deleted-upstream` guard) |
| former shell build script | modify/delete | expected: stays deleted (`deleted-upstream` guard) |

`runtime/frontend_sdl.c` and `runtime/menu_items.c` (both `shared`, both
fork-edited) **auto-merge cleanly** — the additive KEEP-list approach held
across 97 commits. `build.mk`, `runtime/session.c` and the technical doc also
auto-merge.

**The `runtime/relay.c` conflict is small and both-sided:** upstream adds
`#include "version.h"`, `RELAY_PROTO 2`, and `RM_UNLIST = 7` to the enum at
line ~71; the fork's edit at the same spot wraps `COALESCE_MS 30` in
`#ifndef/#endif` (the `tests/relay_bench` sweep knob, measured in
docs/PERF.md §5.1). The fork's other relay edit (`ws_recv` 16 MiB cap +
realloc checks, REVIEW cycle 1) does not overlap upstream's hunks. Resolution
is mechanical (keep both), but the policy question is not: an upstream path
that carries fork edits which can conflict must be moved to `shared` with its
reason, or the fork edits move out. **Decision for the merge: move
`runtime/relay.c` to `shared`** — its edits cannot live elsewhere (the
COALESCE knob is a compile-time constant of this file; the hardening patches
its own `ws_recv`), and both are small, marked and measured. Recorded here so
the merge commit just applies it.

### Relay, version gating and telemetry — the decisions the merge forces

- **The relay is version-gated now.** `RELAY_PROTO 2` and worker.js's
  `MIN_PROTO = 2`: the worker reads `runtime/version.h` from
  **sackchief/dqix-enhanced**'s `stable` and `main` branches every 5 minutes
  and rejects every other version ("out of date for playing online"), with a
  48-hour grace after a stable. A fork build — its version string never on
  upstream's list — **would be rejected by upstream's relay**, breaking
  join-by-code for fork players the moment the merge lands. Conclusion (to
  record in `docs/RELEASE.md` before any release): the fork ships **its own
  relay address** (`runtime/relay_url.h` is designed for exactly this) and
  deploys its own worker (`tools/relay/worker.js`, `wrangler.toml`,
  `deploy-relay.bat` are in-tree and self-service).
- **Daily player count is on by default upstream** (`g_count_me = 1`): once a
  day the build sends version, system, game region, and the relay-assigned
  day/id pair. Fork decision, same record: default on with our own relay, or
  off by default and opt-in.
- **Research mode** (`runtime/research.c`): opt-in
  recordings (inputs, scrubbed saves, filtered settings, coverage) sent to the
  project's relay at close; refuses to record when cheats were used, in
  multiplayer, or in short sessions; nothing about the PC, no screenshots, no
  wireless settings. The README must document the opt-in contract or the
  feature gets stripped — silence is not an option (the milestone's own rule).
- **The "2–3-frame bundling" the defect register hoped for is NOT in the
  surface.** No bundling change exists in `runtime/relay.c`, `runtime/session.c`
  or `tools/relay/worker.js` between v34 and v36.5. What comes instead
  increases relay traffic: open rooms (a `/rooms` browse per player),
  the daily count, research uploads. Register outcome: the 100,000/day cap
  item stays P1 **open**, not fixed by the merge; the measured fix remains
  this fork's relay-side fan-out (docs/PERF.md §5.1), scheduled next cycle.
  With our own worker deployment, the allowance at stake becomes ours.

### Other findings

- **Cheats**: the engine applies codes at runtime (`livepatch.c` rewrites the
  recompiled functions; no ROM data is patched into any shipped file, keeping
  non-negotiable 2). The register already carries the duties: model entry,
  off by default, session policy (the research-mode refusal logic shows
  upstream treats cheats and sessions as exclusive — the matrix cell
  cheats x multiplayer must name that code path), corpus case.
- **`tools/cheats/` builds ROM hacks from the player's own ROM** — build-time
  only; still no ROM shipped (policy note in the milestone's feature table).
- **The golden corpus must be re-captured after the merge**: `gpu2d.c`,
  `gpu3d.c`, `gl_render.c/h` all change (visual code), so the M3 re-run is not
  optional; `backdrops/` adds cases for the widescreen layouts.
- **New upstream paths with no ownership rule today** (a tracked path with no
  match fails `make test`): `cheats/**`, `backdrops/**` and the cheats/research
  docs — the merge commit adds them (`upstream`), and `docs/OWNERSHIP.md` is
  regenerated. Everything else is already covered
  (`runtime/**` takes research/chat/saveslots/relay_url; `tools/**` takes
  tools/cheats and tools/research; `docs/images/**` the new screenshots).
- **Upstream version history**: the merge keeps upstream's log intact and this
  fork's release notes continue separately.

### What the merge commit must do (verified checklist)

1. Resolve `.gitignore`, `README.md` (shared, content) keeping the fork's
   lines; resolve the three modify/delete conflicts to **deletion**.
2. Resolve `runtime/relay.c` (both sides, mechanical) and apply the
   `shared`-category decision recorded above.
3. Add ownership rules: `cheats/**`, `backdrops/**` and the cheats/research
   docs as `upstream`; move `runtime/relay.c` to `shared`; regenerate
   `docs/OWNERSHIP.md`.
4. Record the relay-address, player-count and research-mode decisions in
   `docs/RELEASE.md` (the two first can land as "decided: own relay, on
   by default" only with an owner-confirmed stance).
5. `make test`, `make launcher`, `make golden-check` green on the merged tree;
   the corpus re-capture itself is M3's item.

Severity of the merge overall: **no P0 in the surface**; the version-gating
finding is the one that breaks player-facing behaviour if the merge lands
without the relay decision, so it gates the release, not the merge.

## The M4 pair — the Journal and safer saves (cycle 2, M4)

The two M4 entries were reviewed as they were built, not after; the review
notes are the record. Everything here is against the M4 working tree.

### The GPC2 discrepancy (found while building the Journal, needs a ROM to settle)

`runtime/transmog_items.c`'s archive reader reads the GPC2 header as: entry
table offset at +6 (its value there is 5 on every archive), entry-table
length at +8, data offset at +0xA. The project's own `tools/cheats/rom_text.py`
— written to the DQIX wiki's GPC2 page, which claims the header layout for all
1,671 archives of the cartridge — reads: entry table fixed at +0x18, the name
table's offset at +8, the data region's at +0xA, the entry table's size at
+0xC. The two readings cannot both be right, and `transmog_items.c`'s reading
cannot parse an archive of the wiki's shape (its "entry table offset" is the
version field's constant 5 — bytes 20-23, inside the header — so its unpacker
starts on header bytes and finds nothing).

Consequence: `Mods > Item numbers for transmog` most likely cannot read a real
cartridge's `itemname.gp2` and writes nothing (it fails closed — the feature
returns -1 and no file appears; no crash, no wrong data). It was never
verifiable in this container (no ROM), and this fork's evidence log never
claimed a run of it.

What was done in M4:

- `runtime/journal.c` implements the reader per `tools/cheats/rom_text.py`
  and the wiki (the two agree with each other), and `tests/journal` builds
  GPC2 archives of exactly that shape and reads them back — the journal's
  name and recipe paths are proven on the wiki's shape, not on
  transmog's.
- `transmog_items.c` is **not touched** this cycle: fixing it means reading a
  real `itemname.gp2` first, and that needs a ROM. Recorded as the M4 review's
  one open finding; unblock = one run of `Mods > Item numbers for transmog`
  (or of `rom_text.py`) against a real cartridge. If it fails as the analysis
  says, the fix is to swap in the journal's reader shape.

### The Journal (M4.1) — what was checked

- **Reads only, everywhere**: the journal never writes game state; its only
  writes are its own caches (malloc'd, freed). A session is untouched: the
  journal runs on the window's frame, not in the input stream, so friends'
  consoles never see it.
- **Every address and offset carries its source in a comment** — the save
  layout from the DQIX save editor (`github.com/dqix/editor`,
  `src/game/layout.js`, the same source card.c cites), the cartridge formats
  from the DQIX wiki (`github.com/DQIX/wiki`), the quest-state nibble values
  from the editor's `data.js`, the vocation list from the editor (including
  that ids 8 and 9 are Armamentalist and Paladin, not the alphabetical order
  a hand-written list would get wrong).
- **What is deliberately not shipped**: the known-recipes filter (the save's
  per-recipe array at 15020 is documented by the editor but its indexing —
  by recipe number or by alchemyIdx — is established in no source this tree
  holds; the R4 codes that write it give the length and the two values but
  not the key). The whole book is listed with the save's own counters
  instead; a wrong filter would lie to a player about their own progress,
  which is worse than no filter. The exit criteria in docs/options.json name
  the unblock: one real save.
- **The screens own nothing**: they are the in-game menu's list and dialog
  machinery (`mod_ui.h`), the same the cheats menu rides — controller,
  keyboard, mouse and touch all work, and nothing blocks the frame.

### Safer saves (M4.4) — what was checked

- **Off is byte-identical to yesterday**: with the option off, `card.c`'s
  `backup_flush` and the frontend's `write_save_file` take the exact old
  path (the diff adds a branch, not a rewrite); `tests/saves` proves the old
  path's bytes and the atomic path's bytes agree on the same image, and the
  corpus case `safe_saves_crc` asserts the frame CRCs do not move.
- **The rotation is conservative**: only `-auto-` files are rotated away —
  the player's own exports, slot copies and the rollback's own `rolled-back`
  copies are never touched (tested).
- **The quiet rule**: a snapshot happens only after the image is unchanged
  for three seconds and differs from the last copy — never mid-write (the
  game writes the save chip in bursts of SPI commands; each burst ends in a
  flush, and intermediate images are all identical for three seconds only if
  the write finished). Tested by the harness's clock.
- **Roll-back cannot lose anything**: it snapshots what is playing before
  replacing, validates what it restores through `backup_check_image` (the
  import's own test), and restarts through the same path as a slot switch.

No P0. The one open item is the GPC2 finding above, recorded with its unblock
condition; nothing else in the pair depends on unverified behaviour.

## The port plan's first port — skip intros (M1)

The whole port rests on addresses and semantics this environment cannot
watch (no ROM): every one of them comes from DQ9Recompiled's documented
reverse engineering (its `config/hooks/*.toml` — the hook sites with the
instructions they sit on — and `src/hooks/skip_intros.cpp`, birabittoh,
MIT), cross-read against this fork's own USA symbol map (`config/usa`:
`main` at 0x02000C9C contains the movie compare, `func_ov020_0218b710` at
0x0218B710 contains the logo one) and its region table (`tools/region.py`).

What was verified, and how:

- **The addresses are region-stable**: main's movie compare (0x02000FD8)
  sits below the 16 bytes the European ROM inserts at 0x0200F3B8, the boot
  sequence is in overlay 20 (overlays never move), and the two ctx bytes
  (0x020FB344, 0x020FB4AA) are data (data never moves) — so one wrap entry
  serves both ROMs, and `region.py`'s `map_list` passes it through
  unchanged. Proven from the shift table, not from a ROM.
- **The wrap's own behaviour is proven without the game**
  (`tests/skip_intros`): off reads and writes nothing (the fallback
  proof); on a cold boot it writes the phase 1 and sets the movie byte; on
  a soft reset it leaves the phase alone. Anything outside the two bytes
  fails the harness.
- **The one wrap is the whole feature**: it steers branches the game
  itself takes on every soft reset (the post-logo bookkeeping writes
  phase 5 over the poked 1; the movie skip clears the poked byte). No
  code path is invented.

What is not verified, and what unblocks it: **none of it has been watched
on a real ROM.** Unblock = one boot on either region's ROM with the option
on (logos and movie skipped, title reached, nothing else different) and
one with it off (byte for byte the stock boot). Until then the option
ships experimental, off by default, hidden until switched on — the GPC2
precedent. A wrong byte would steer the player's own boot; that is also
why the wrap writes only inside the two documented bytes and the harness
fails on anything else.

## The port plan's M2 — the convenience wave

Three ports shipped (skip text, keep gathering spots, tag-mode exchange
grace), four re-classed with dated reasons (PORTS.md, the M2 record).
Everything rests, as M1 did, on addresses and semantics this environment
cannot watch; each port's proof is the seam it rides on, cross-read
against this fork's own map and relocs, plus DQ9Recompiled's documented
reverse engineering.

- **Skip text** (runtime/skip_text.c): the wrap cannot reach the
  characters-per-frame register their hook sets mid-function, so it adds
  the same 4096 characters to the accumulator that register feeds - the
  manager found through their owner literal (0x020421BC -> owner+28).
  Known deviation, recorded: a stop reached with B held can leave one
  poked frame's fraction in the accumulator, so the page after the box
  resumes may print faster once with B released. Their register is spent
  only while printing. Unblock: one message box on a real ROM (the option's
  exit criteria carry the exact drill).
- **Keep gathering spots** (runtime/gathering_spots.c): the proof is the
  callee's single caller in this fork's own relocs (the field start's
  call at 0x0208EA5C, the European ROM's 0x0208EA6C exactly +0x10, where
  DQ9Recompiled's site sits) - so skipping the callee is their jump past
  the call. Unblock: one Continue from a church save on a real ROM.
- **Tag-mode exchange grace** (runtime/canvass_exchange.c): the wrap gates
  on the two canvass call sites' return addresses (0x02171840 host,
  0x02171C98 child, both verified in the relocs; overlays never move, so
  both regions share them). Their MP-frame half (two more MP frames on
  the link, against relay bursts) needs a counter the wifi layer keeps
  static in an upstream file - recorded as the port's open item: either
  the layer exposes the counter (an owner task with its own review) or
  the six-call grace is the whole fix, decided on two real machines.
  Over this fork's lockstep net a call is a frame, so the orders match.
- **The four re-classed ports** (PORTS.md, 2026-12-08): quit to title is
  blocked on a `machine_reset()` primitive the runtime does not have
  (`boot_firmware` and the subsystem re-init live in upstream files; the
  two wraps' design is recorded in PORTS.md); recent commands and the
  profile page ride registers mid-function whose enclosing-function
  arguments are not established in any source this tree holds (both move
  to M3's data wave, where the save block is shared with quest limit);
  sound catchup is fast forward's companion and the ARM7 recompiler has
  no wrap rail (hle only) - it moves to M5 with its runner-side parent.

The harness (tests/convenience) proves each wrap's own behaviour without
the game: the fallback (off = nothing read, the option gate
short-circuits), the on-path writes, the grace's counting, reset and
caller gate - and it fails on any address outside the two documented
windows. No P0. The open items are the exit criteria in docs/options.json.

## The port plan's M3 — the data wave

Three ports shipped (battle multipliers, zoom indoors, billboard quads),
six re-classed with the blocker the wave's own dive found (docs/PORTS.md,
the M3 record). Everything rests, as M1 and M2 did, on addresses and
semantics this environment cannot watch; each port's proof is the seam
it rides on, cross-read against this fork's own map and relocs, plus
DQ9Recompiled's documented reverse engineering — and this wave's
strongest evidence is the address discipline: the region shift of all
five ported main-module sites (the RNG 02032370→02032380, the percentage
roller 020742fc→0207430c, the BBY node 020b53f4→020b5404, the shape
command 020b4bec→020b4bfc, and the executor's call site 021EC7A8, which
overlays never move) lands exactly on DQ9Recompiled's documented EU
addresses — five independent confirmations that the sites are the same
code.

- **Battle multipliers** (runtime/battle_mult.c): the five seams are the
  fork's own — the damage function's chain (the wrap is the outermost of
  the three: the executor's call at 0x021EC7A8 returns to 0x021EC7AC,
  proven in this fork's relocs, and the adjacent store means the same
  sp holds the attacker/target ids their hook reads); the rewards
  function's r2 (this fork's own documented seam from the retired XP
  cheat); the gold share (one caller, the call at 0x021F51E8 in the
  relocs); the RNG and the percentage roller, gated on the drop
  function's call sites (0x021F4A08, 0x021F4AD0, 0x021F47EC — all
  three in the relocs), so every other caller of the game's RNG passes
  through. Known deviations, recorded: the EXP scale lands at the
  rewards function's entry (the amounts are scaled in place before the
  game hands them out, this fork's retired cheat's proven seam, cap
  9,999,999) instead of at the battle control block, so the exp-after
  snapshot inside the battle-end function is not rescaled — the results
  message and the applied experience are; the boss-item chance is
  answered as 0 (hit) or the chance (miss) rather than scaled in place,
  which their compare cannot tell apart (the harness proves the
  floor-rule exactly). The arbitration is the M3 bar itself: one entry
  point, the cheats mailbox — the values travel in the session's input
  stream, and the Cheats menu's old Experience x2..x8 row is retired
  into them (its cheats.ini key loads as the single-player local
  default, never while a session is on). Unblock: one battle with each
  multiplier on, on a real ROM, and one battle in a two-machine
  session.
- **Zoom indoors** (runtime/zoom_indoors.c): their hook makes the
  chooser's compare see 2 for 1, mid-function — the fork's wrap clears
  the ceiling flag at the flight starter's call instead, which is the
  outdoor branch's own call with its own argument values: the game's
  own code either way. The two call sites (0x02165F24 outdoors,
  0x02165FE4 under a roof) are in this fork's relocs; which argument
  carries the ceiling is their documented reverse engineering. The
  flight starter's other two callers (0x0215853C, 0x0209360C) pass
  through — if the chimaera wing rides one of those with the flag set,
  it stays as it is (a possible gap, recorded). Unblock: one Zoom from
  under a roof on a real ROM, one chimaera wing, one place that refuses
  Zoom at all.
- **Billboard quads** (runtime/billboard_quads.c): the two entries are
  this fork's own SDK-named map (RenderCommand_8, RenderCommand_5) at
  exactly the addresses the region shift gives their EU sites; the
  render-state walk, the shape dictionary and the display-list parse
  are their code, ported line for line, and the harness proves the
  rotation (centre and edge length kept, z flattened) and the refusals
  (matrices, relative vertices, more than one quad, no node first).
  Their port runs unconditionally; this fork's options model wants the
  switch — a recorded stance, not a deviation of behaviour. Unblock: one
  church torch on a real ROM with the option on, and the GL golden
  capture before and after.

## The port plan's M4 — the camera wave

One port shipped (camera zoom, the M-class), camera rotation re-classed
with its blocker and analog movement struck as already covered
(docs/PORTS.md, the M4 record). The same rule as M1-M3: nothing here has
been watched on a real ROM; the port's proof is its seams, which are
this fork's own map's strongest kind — the projection builder
(Mat4x4_MaybeWriteFrustum, 0x020c28a0) has exactly one caller in the
whole map (the scene camera's apply, func_0202e0a4, whose 0x0202E0B4 EU
address is DQ9Recompiled's own documented apply), and the fog helper
(0x020c54a4, their G3X_SetFog 0x020C54B4 exactly +0x10) has exactly two
callers, the per-frame lighting recompute (LightingManager::
RecomputeAdvancedLighting, 0x02051d28) and the zone change — so the wrap
gate (the return address inside the recompute) picks the per-frame fog
and nothing else, with no address arithmetic beyond the function entries
themselves. The region shifts land as the discipline predicts: all three
wraps are main-module, +0x10 for the European ROM (0x0202e0a4 → their
0x0202E0B4, 0x020c28a0 → their 0x020C28B0, 0x020c54a4 → their
0x020C54B4).

What is not verified, and what unblocks it:

- **The register and offset meanings** — r3 the near plane and r4 the
  camera at the projection call, the camera's position +0x120 and target
  +0x12C, the fog block's shift +0x54 / offset +0x58 / 32 densities
  +0x64 with r7 the block at the call — are DQ9Recompiled's documented
  reverse engineering (their `config/hooks/dq9_arm9.toml` carries the
  instructions each site sits on). The camera zoom's exit criteria (the
  option's decision in docs/options.json) carry the drill: a 150% walk,
  the fog pair, the scene gates.
- **The dolly's landing** deviates on purpose and is recorded: theirs
  modifies the apply's sp copy after the shake, sway and orbit adds; this
  fork's dollies the camera object before them, so the adds keep their
  own amplitude (at 2x their version doubles the shake; this keeps it as
  the game authored it) and the orbit rotation commutes with the scaling
  (a rotation about the target is linear, so the scaled radius stays
  scaled). The apply wrap restores the object at the apply's end, which
  is their sp-copy invariant one step later: the game's own camera
  control never sees a moved camera.
- **Fixed-fog maps** keep the map's own fog when zoomed (thicker, their
  own comment's trade-off): their redirect (the mid-function beq at
  0x02051D64 EU jumping to the tail at 0x02052208) is a branch jump no
  wrap can take, so the per-frame tail never runs there and the fog wrap
  never fires. The restore is still automatic: at 100% nothing is
  written anywhere. Unblock, if the deviation ever bothers anyone: the
  renderer-side derived fog (a Classic-mode renderer change, not a port)
  or the ROM's encodings at the beq.
- **The golden capture** (the standing gate: M4, M5 and M6 touch
  graphics, so the capture is asserted on a GL machine with a ROM) is
  blocked with this named unblock: no ROM in this environment. The
  corpus case `camera_zoom_closed` (the option on, the title window,
  byte-identical) is declared and asserts identity once captured; the
  zoomed-out walk's `crc_differs` case needs the GL machine's capture
  added to the corpus, with the same fixed RTC and input script the
  other field cases use.
- **A session with one zoomed PC**: the zoom is presentation-only (it
  scales the camera object's position and the near plane around the
  apply, and the object is restored), but the published camera and the
  geometry buffer do diverge per PC while it is on. The input lockstep
  does not hash them; upstream's netplay runs the same design (each
  client's camera_distance is a local setting) and nothing in this
  fork's session net reads the published camera back. Unblock: one
  two-machine session with one PC zoomed, played a while.

The harness (tests/camerawave) proves what it can without the game: off
and at 1000 nothing is read or written at all (the fallback proof), the
dolly is exact (integer scaling on the object's own line), the near
plane follows their MovedNear cap (half the dolly at most), the eased
distance and the scene gates behave (battles and pages switch at once,
cutscenes glide, the title keeps its own), and the fog resample's
invariant holds against the harness's own copy of the depth math: the
fog a pixel at world distance d got at 100% is the fog the pixel at
d + dolly gets now, to within one density unit (the old curve's very
end, one entry-step — the clamp smoothing). Camera rotation's blocker
and analog movement's strike are recorded in PORTS.md with their dated
reasons.

## The port plan's M5 — the speed wave

Two ports shipped (fast forward's cap, 60 FPS Accurate), three struck
with dated reasons (docs/PORTS.md's M5 record: the Fast mode is their
renderer's interpolation, the sound catchup is answered by this fork's
lockstep by construction, the 2D window's half-rate sits on mid-function
branches). The wave's own finding, recorded for the future: this fork's
frame-locked guest clock (`runtime/io.c`: `time_cycles` derives from the
frame and the line, not the host) makes the whole runner half of their
60 FPS port unnecessary — a pass per VBlank is 16.7 ms of the game's own
time by construction, so the game times itself correctly at 60 without
the overclock, the card speedup and the scheduler windows their
cycle-based runner needs.

What is not verified, and what unblocks it (the GPC2 rule, as M1-M4):

- **The loop shape and the offsets** — the main loop's wait for two
  VBlanks (ov17 0x0218B710's `2 - ctx->vblanks`), ctx+0x3C8 the count the
  VBlank handler (main 0x02012BD8, their 0x02012BE8, +0x10 EU) adds one
  to, and the battle slow motion's scaled milliseconds (ov000 0x02160620,
  the float-to-int returning to 0x02160A10, an overlay address, both
  regions alike) — are DQ9Recompiled's documented reverse engineering.
  The fork's map confirms the functions themselves (the handler, `_ffix`
  below the European insert, the slow-motion step in ov000). The option's
  exit criteria carry the drill: a field walk at 60 at the game's own
  speed, a reflected spell ending its slow motion, the title unchanged.
- **The counting-twice design** deviates on purpose and is recorded:
  theirs lowers the loop's bound mid-function (the 2 becomes 1); this
  fork cannot reach it, so it counts faster instead — the loop reads 2
  after the first VBlank and the arithmetic lands where theirs does (a
  pass of k VBlanks reads 2k, and 2 - 2k <= 0 never waits, as their
  1 - k never does). The title and boot accumulate the doubled count
  into a field their loops never read, and the first field pass sees a
  count past any bound exactly as without the option.
- **The 1x identity** (the wave's own bar): with both options off the
  three wraps read and write nothing and only pass through — proven in
  the harness and asserted by the corpus cases once captured; the
  replay-fingerprint check on a real ROM is the exit criteria's third
  item.
- **The M4 follow-up this wave carries, named**: the camera zoom fog
  gate was the tree's first main-module caller-range gate, and the
  European build's +0x10 shift must ride inside the range — widened from
  0x514 to 0x52C so both regions' whole lighting function bodies match
  (runtime/camera_zoom.c, the comment names it; the next function is 8
  bytes and calls nothing).
- **The capped pacing** is frontend-side and outside the harness: the
  beat waits out one frame period over the cap, and with no cap set the
  old no-wait branch runs byte for byte. The scene the cap rests on is
  sampled at the VBlank on the guest's own thread — the overlay loader's
  slot table must not be read from the frontend thread, where it turns
  to 0 on some frames (their own warning; the wrap keeps the read where
  it is safe).

## The port plan's M6 — the display and language wave

Three ports shipped (the exact battle-HUD read, UI size's 3D half, the
language hot-switch), the strike record final, and every out-of-scope
entry dated (docs/PORTS.md's M6 record). The wave's own finding,
recorded for the future: this fork already owns two of the three
display surfaces their ports touch — the second screen over the main
one is the layouts' own (Basic Widescreen's small screen, the battle
HUD, the see-through fill), and the windows' placement question is the
widescreen layouts' own (the moved-right windows, the camera wave's
record) — so each display port ships as the additive half its
arbitration left: the exact data (the battle's own panel records) for
one, the 3D scale for the other. The language port's finding is the
cleanest of the plan: their override hook at OS_GetOwnerInfo is
mid-function and unportable, but this fork builds the firmware itself —
the boot code's own mirror of the user settings is the fork's to write,
and the game's own refresh before every text file load (main 0x0200fb08,
fifty-eight callers in this fork's map) carries the switch to everything
that loads after it, no hook at all.

What is not verified, and what unblocks it (the GPC2 rule, as M1-M5):

- **The golden capture** (the standing gate: M4, M5 and M6 touch
  graphics) — no GL machine with a ROM here. The corpus carries the
  three fallback proofs (`battle_hud_exact_closed`,
  `ui_size_closed`, `language_hot_switch_closed`: all on, the title window,
  byte-identical — each option gated off outside its scene), and the
  effects' own captures are the exit criteria's items: the exact read's
  panels beside the game's own records in a real battle (the choosing
  and the acting states, a party of one included, and a fade into a
  battle where the picture analysis flickers), the shrunk field dialogue
  and battle message in Enhanced at 2x or more with the floor holding
  the letters sharp, and the switched-language field on the European
  ROM.
- **The panel manager's chain** — ctx+0x3718, +1708, ctrl+14176, the
  records at +2392 (the member at +76, the pixel x/y at +68/+72, the
  tall flag at +36) and the seven windows at +644 — is DQ9Recompiled's
  documented reverse engineering. The fork's map confirms the sample
  point (G3_SwapBuffers func_020d86d0, seven callers including the
  field loop's frame function whose swap call returns to 0x0218C7AC,
  their own gate, an overlay address, both regions alike). The harness
  proves the read itself, the fail-closed paths and the double-buffered
  publish; a real battle proves the records' meaning.
- **The pixel-space pass and the choice-list flags** — the orthographic
  0..256 x 0..192 pass the message window draws in, the centre
  anchoring (128, 96), the nested choice list through the thunk
  (0x02044530, which the map shows among the choice draw's four
  callers), and the list's shown flags (list+0x233, +0x232) are their
  documented reverse engineering. The fork's map confirms the two
  wrapped entries and their callers (the message window draw
  func_02066cf0 called by the manager's draw func_020444e0 — the field,
  battles and ov019 — and the choice draw func_0205c96c's four callers
  matching their toml one for one). The GX commands are the game's own
  (gpu3d.c's PUSH/POP/SCALE/TRANS, the same FIFO), so what a real ROM
  proves is the geometry, not the mechanism.
- **The session text's arena and slots** (0x02153680, 0x02153694) and
  the boot code's firmware mirror (0x027FFCE4) are their documented
  reverse engineering; the fork's map confirms the loader entry
  (func_020e5114, its sole caller the field loop's frame function) and
  the swap's callers. The dispatch_call driver — calling the game's own
  loader by address from a wrap, the vanish mod's pattern, the first
  port to use it — is proven in the harness (the target's region
  arithmetic, the caller-saved registers restored, the once-only
  reload); a real ROM proves the loader's own behaviour when driven at
  a pass boundary, the same place their field driver runs it.
- **The session discipline** (the language port's multiplayer half):
  the switch itself is host state (the menu row, the firmware write),
  so every PC of a session sees its own player's choice exactly as
  after a restart; the reload is one deterministic call at a pass
  boundary, the same on every PC. The exit criteria carry the replay
  check; a session with a mid-game switch is the reviewer's drill.

The wave's deviations, recorded: the 2nd-screen overlay's layout half
and the UI size's 2D half are deliberately not ported (the arbitration
records in docs/PORTS.md — the layouts and HD text own those
questions); the touch mapping applies only to the 3D choice lists (the
2D windows' touches read 1:1, as on the DS); the camp menu, the spell
and ability names and the title keep the old language until their next
load (each with its named unblock — the r5 pointer, the async file
states, the mid-function heap redirect), which is their own port's
fallback behaviour, their own log lines for it.

## The port plan's M7 — Android, the platform

The wave's own finding, recorded for the future: the platform gap was
one primitive wide. Bionic ships no `makecontext`/`swapcontext` (the
NDK's are aborting stubs), and the game's whole scheduling — every
OS_SaveContext/OS_LoadContext the recompiled SDK makes, the ARM7 CPU's
own hop, the session scheduler's hosted consoles — rides on that one
switch. The aarch64 backend (runtime/coro.h, its one definition in
runtime/coro_aarch64.c - asm in the header was a definition per
includer, and the payload's link caught it) is a naked switch: the
callee-saved set ucontext itself saves on this architecture (x19-x30,
d8-d15, sp, and a resume address), no frame of its own, so the stack
cannot drift; tests/coro drives it under qemu in CI (a thousand
switches with the state held, switching from inside five-deep
recursion), so the arm switch's first proof needed no device. The rest
of the runtime cross-compiles with the NDK's clang and the same
portable flags (no fork in the game's code, anywhere).

What is not verified, and what unblocks it (the GPC2 rule, as M1-M6):

- **The aarch64 switch under qemu, not on metal.** qemu user-mode
  executes the instructions faithfully, but the cache, the big.LITTLE
  scheduling and the real memory latency are the device's own. The
  game's threads switching correctly on a real phone is part of the
  hardware pass below. Unblock: one boot-to-title on the device pass.
- **Enhanced 3D + HD text on an Android GPU.** The renderer is desktop
  GLSL 330 core; Android speaks GLES 3.x. The pass (the `#version`
  line, the precision qualifiers, the context attributes in
  frontend_sdl.c) is deliberately NOT written blind: this fork's rule
  is a capture, not a claim. The first Android pass runs Classic (the
  GL context fails, the game falls back to its own software renderer,
  the same path a desktop without GL takes). Unblock: an Adreno 6xx /
  Mali-G7x class device, GLES 3.1+, the shaders moved to ES and the
  golden capture compared against the desktop's.
- **The end-to-end on hardware.** Install, boot, the touch stylus, a
  battle, a save round-trip against the Linux payload's. The CI
  runners have no GPU and no KVM for an emulator; a software-emulated
  arm64 image crawls past usefulness (the emulator's limits recorded,
  not pretended away — the milestone's own "or an emulator, with its
  limits recorded" clause, taken as blocked rather than as a bad
  capture). The install step happened first (2026-12-09, the owner's
  device) — the load-time death it found is closed (the record in
  docs/PORTS.md's M7 section); boot-to-title waits on the owner's
  ROM-built payload. Unblock: the same device pass.
- **The APK on a real install.** The first one happened (the owner's
  device, 2026-12-09): the template installed, launched — and died
  inside its own load, dlopen unable to locate `g_recomp_func_count`,
  the first of the four generated-code table symbols the runtime
  imports. The empty game surface (runtime/stub_game.c) now rides in
  CI's payload, so the template starts and explains itself on an
  empty launch instead; the payload link is strict (`--no-undefined`),
  so an unloadable payload fails CI, never a phone. Still open on the
  device: the template's own message screen, then the real payload
  (the player's ROM build) through boot-to-title. The signing story
  (the sideload keystore) is the player's own to create; the
  debug-signed CI artifact is the template proof. Unblock: the device
  pass, with an install-over-update kept (the saves survive it) as one
  of the checks.
- **The touch buttons / virtual stylus, decided.** Struck for this
  pass (the dated record in docs/PORTS.md's M7 section): the
  single-touch stylus and the gamepad cover the controls; a button
  layer needs the per-device layout work only real hardware can
  verify. Re-decided with the GLES pass, when the Android UI exists.

The no-ROM rule held its hardest test here: the Android product ships
as an APK template (the runtime and SDL2, installable, explaining
itself on an empty launch) plus the player's own `make android
ROM=...` build staged into the same slot — no game code in any
distributed file, the generated arm64 C built on the player's own PC
from their own ROM, exactly as the desktop product does it.

## The port plan's M8 — Android, the launcher in the APK

The owner's first device install settled the shape of it: the template
starts and explains itself over USB — and the USB step is the
PC-shaped hole. M8's launcher closes it on the phone itself: pick the
ROM, pick the workspace, prepare, play, the payload and the source
integrated in the one download. The records are docs/PORTS.md's M8
section; the two things not yet verified are here, with their unblocks:

- **The interpreter's speed on a device.** The all-interpreted game is
  the M8 launcher's own path: the runtime's interpreter was always the
  universal fallback (dispatch.c sends every address outside the
  recompiled tables to it), and since M8 it passes emulated time the
  way the generated code does (interp.c: the per-instruction cycle
  estimate into g_cyc/g_cyc7, the budget handed over between
  instructions — tests/interp pins the exact totals; the semantics
  suite runs whole programs through the interpreter against
  native-compiled results on every push). Correct, yes; full speed,
  the device's own number to take. Unlock: one boot-to-title on the
  owner's phone with the frame rate read — and if the number is not
  enough, the PC-built payload path (make android ROM=...) stays open
  beside it, the same workspace and the same saves.
- **The launcher's own hardware pass.** Choose the ROM through the
  system picker, choose the workspace folder among the app's own
  volumes, prepare (the on-device extraction — proven byte-identical
  to the build's own Python extractor on a synthetic ROM, and run
  against the owner's real EU dump on a host build of the template
  this pass: the game named, 35 overlays, the folder the desktop
  build's own), play, and a save round-trip against the Linux
  payload's. The owner's first Play on the device crashed — with
  nothing to read: Android drops the native stdout and stderr into
  /dev/null, so the crash died in silence (the M8 follow-through
  this pass closes: last-run.log in the workspace, the crash line
  before the tombstone, the kept last-run-crash.log, the launcher's
  Export-the-log button — docs/PORTS.md's M8 section; the same
  template, rebuilt with the log and soaked on the host through the
  real dump's first minute, runs clean, so the phone's own crash is
  an Android-specific one the log will name). **The second run read
  its own log, and the log named it** (2026-12-09, the POCO F1,
  Android 14): the whole launcher flow worked — the ROM picked and
  copied, 35 overlays extracted in four seconds, the game started —
  and the death was one line, `SDL_CreateWindow failed: Could not
  initialize OpenGL / GLES library`, a request error, not a device
  one: the code asked desktop SDL for a 3.3 core context and Android
  has only GLES. The GL pass is the answer (the M8 follow-through's
  second wave, docs/PORTS.md's M8 record): the ES 3.2 request, the
  GLSL 330-to-ES-300 translation held by glslangValidator in CI, the
  desktop-only symbols optional, and a startup failure that ends the
  process clean instead of tearing its own atexit chain into the
  SIGSEGV the first log showed after the summary. Unlock: the same
  device pass, an install-over-update kept (the saves survive it) as
  one of the checks — a boot-to-title with the ES renderer's own line
  in the log (`GL renderer: <vendor> / OpenGL ES 3.2...`), and the
  profile line's fps with it.
- **The desktop's timing delta.** interp.c now counts cycles for the
  desktop's own interpreted functions too (the six anti-piracy ones,
  overlay 29) — a strictly more faithful estimate, those cycles were
  simply missing before — but the CPI calibration (CPI_DEFAULT 31,
  calibrated so the frame-by-frame progress matches a reference DS
  emulator) was taken without them. The replay fingerprint and the
  golden capture on a GL machine with a ROM are the standing gate's
  own checks, and they re-run with this change on them. Unlock: the
  owner's next golden-capture run (the standing rule: blocked with the
  hardware, never skipped).

## Audit cycle 3 — Lots A–C (2026-12-25)

A targeted hardening pass over memory, file writes, bounds and concurrency.
The changes are source-reviewed and C-syntax-checked; `make test` runs green
(109 tests, 3 skipped). No graphic frontend, Android device, Windows/macOS
build or real ROM session was available here.

Fixed in this pass:

| Area | Files | Finding and decision |
|---|---|---|
| Atomic writes | `runtime/rom_extract.c`, `runtime/snapshot.c`, `runtime/frontend_sdl.c`, `runtime/controls.c`, `runtime/saveslots.c`, `runtime/mod_cheatcore.h`, Android `DQIXActivity` | A crash during a write could leave a truncated settings/state/save file. All now write a temporary file, fsync/`_commit`, then rename/`MoveFileExA`; failures remove the temporary and keep the previous file. |
| Data bounds and allocations | `runtime/chat.c`, `runtime/frontend_sdl.c`, `runtime/gl_render.c`, `runtime/mod_cheatcore.h`, `runtime/air.c` | Checked image/texture dimensions, allocation results, truncated paths, index bounds and skin/rect values. `pack_scan` no longer accepts a truncated path; texture dumps mark success only after the write. |
| Menu and name limits | `runtime/menu_ingame.c`, `runtime/menu_win32.c`, `runtime/menu_macos.m`, `runtime/battle_log.c`, `runtime/frontend_sdl.c` | Fixed 40-row/8-depth limits and `_99` collisions replaced by bounded growth and longer free-name searches. |
| HD text state and lookup | `runtime/text_hd.c`, `runtime/gl_render.c`, `runtime/text_hd_glyphs.c/.h` | Shadow lookup uses a per-frame per-engine hash index with a linear fallback; font/mask/compose resets invalidate cached glyph state. |
| Concurrency and shared memory | `runtime/mod_cheatcore.h`, `runtime/mod_cheatmenu.c`, `runtime/air.c` | Host-follow/host-on flags are atomic; `air_input_get` validates the shared mapping and index; `gone` uses atomic loads/stores; the shared-memory owner unlinks its name at exit. |
| Battle overlay | `runtime/mod_hud.c`, `runtime/mod_hud.h`, `runtime/frontend_sdl.c` | Keyboard/controller focus and activation, visible focus ring, and a non-negative enemy sprite width. |
| Launcher and Android | `tools/launcher/launcher.cpp`, Android `DQIXActivity` | Minimum window size, HiDPI scaling, preview cleanup/state reset, resettable workspace buffer, keyboard-focusable invisible buttons, streamed font copies with hash checks. |

Deliberately left open or unverified:

- **Launcher build**: `third_party/imgui` is not initialized in this local
  checkout, so `make launcher` and the rendered preview could not run here.
  Syntax and tests were checked; a launcher build and visual pass are still
  needed.
- **Windows/macOS menus**: `menu_win32.c` and `menu_macos.m` cannot be compiled
  or exercised on this Linux host.
- **Android**: no device or NDK build was run; the Java font-copy changes are
  reviewed only.
- **Graphic overlays**: HUD navigation, screenshots of the second window and
  the DPI changes need a display/GL run with a ROM to confirm visually.
- **`tools/options_model.py`**: now accepts the `settings_write` helper split
  out of `settings_save`; this was a tooling adjustment, not a behaviour
  change in the game.
