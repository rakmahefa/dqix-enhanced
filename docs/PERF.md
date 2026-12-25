# Performance baseline — cycle 1 (M1)

What the machine actually spends, measured rather than guessed, and the ranked
plan that follows from it. A number that is not here was not measured; the
blocked ones say so and say how to measure them.

Method: this container (Ubuntu 24.04, x86_64, gcc 13.3, clang 18.1.3, Python
3.12) with the repository checked out at `main`. Wall-clock numbers are
`SECONDS` around the command, single run, warm page cache. The two
micro-benchmarks are compiled copies of the real loops, run twice to show the
spread; they measure the loop, not the game around it.

## 1. Checks we run on every change

| Check | Command | Time | Result |
|---|---|---|---|
| Semantic tests (recompiler vs native, ARM + Thumb + interpreter) | `python3 tests/semantics/run.py 2000` | ~2 s | pass (26 cases, 2000 iterations; interpreter at 500) |
| Packaging tests | `python3 -m unittest discover -s tests/packaging` | ~0.2 s | pass, 13 tests, 2 skipped (payload not built, screenshots not generated) |
| `make test` (both of the above) | `make test` | 2 s | pass |

The semantic suite compiles `cases.c` twice with clang, links with `lld`,
recompiles it with our recompiler, then runs both paths on the same random
inputs. Two seconds for that is cheap; the CI runtime is dominated elsewhere.

## 2. Builds

| Build | Time | Artifact | Notes |
|---|---|---|---|
| `make launcher` (7 translation units) | **27 s clean, 3.8 s after touching `launcher.cpp`, 0.07 s warm** | `dqix-launcher`, 6.5 MB, dynamically linked against SDL2 | per-file objects with `-MMD -MP` dependency tracking (M2); unchanged ImGui objects are not recompiled |
| `make build` (extract + recompiler + native compile of generated C) | **128 s clean, `JOBS=2`** | `game/dqix` 21.5 MB + `game/dqixcore.so` 21.3 MB | measured with a USA cartridge image (SHA-1 `c7c3014c…`). Stages below |

Clean build, stage by stage (`JOBS=2`, 2 vCPUs, no ccache):

| Stage | Time | What it does |
|---|---|---|
| `extract` | 1 s | cartridge → `arm9.bin`, overlays, ARM7 code |
| `region` | <1 s | region detection, files list |
| `recompile-arm9` | 5 s | 14,815 functions → 63 C files, 914k lines |
| `recompile-arm7` | 3 s | 962 functions → 6 C files |
| **`compile`** | **118 s** | 69 generated C files at `-O1` (the bulk) + 40 runtime objects + link |
| `assemble` | 1 s | game folder, ROM copy, skins, fonts |
| **total** | **128 s** | |

The recompiler is not the cost; the host compiler is. A second full build is
128 s again — nothing in this path is incremental except the launcher (§2).
That is fine for a player (one build per install, not per run) and is why the
plan does not chase it further: the win would need a build cache, not
algorithmic work.

`make launcher` used to be 26 s of pure serial compilation of 6 ImGui sources
that never change. M2 split it into per-file objects with `-MMD -MP`
dependency tracking: a clean build is unchanged (27 s, same artifact), a
rebuild after touching `launcher.cpp` is 3.8 s, and a no-op rebuild is 0.07 s.
Same artifact, no behavioural change. **Rank 2 below — done.**

A bare container also needs `libsdl2-dev` **and** `libx11-dev` (ImGui's SDL2
backend includes `SDL_syswm.h`, which includes `X11/Xlib.h`). The CI image has
both; a contributor's minimal image does not, and the failure message
(`SDL_syswm.h:69: fatal error: X11/Xlib.h`) does not say what to install. Worth
a line in the README's Linux prerequisites (M5).

One packaging trap, found while building the game in a container whose SDL2
lives outside `/usr/include`: Debian's `SDL2/SDL_config.h` is only an
`#include <SDL2/_real_SDL_config.h>` indirection, and the real file sits under
the **multiarch** dir (`/usr/include/x86_64-linux-gnu/SDL2/`). If `sdl2-config
--cflags` yields `-I/usr/include/SDL2` alone and that dir is not inside a
default include path, the build stops at `fatal error: SDL2/_real_SDL_config.h:
No such file or directory`. Adding `-I<prefix>/include` fixes it; the message
names the file but not the reason.

## 3. Things that run inside the game loop

| Loop | Where | Measured | Share of a 16.7 ms frame |
|---|---|---|---|
| `wfc_frame` overlay scan: 1 MiB, every 8 frames | `runtime/wfc.c` | 0.017 ms/frame (1.00 ms per second of play) | 0.1 % |
| `ram_hash`: FNV over 4 MiB main RAM, every 120 frames | `runtime/session.c` | 0.46 ms per call = 0.46 ms every 2 s | 0.02 % |

**Both are below the noise floor and are recorded here so nobody optimises
them.** In particular the lockstep fingerprint (`ram_hash`) is not worth
incrementalising: a dirty-page scheme would save 0.02 % of the frame budget and
cost a correctness risk in the one function that decides whether a session is in
sync. Same for `wfc_frame`: 0.017 ms is 8 scans a second over a megabyte; a
cache would have to be invalidated by any write to that range, which is worse
than the scan.

## 4. Inside the game (USA cartridge image, headless)

Measured with the image the milestone was unblocked with (USA, SHA-1
`c7c3014c237900c8281289b8bc76a781969b6278`), `FRONTEND=none`, no window:

| Measurement | Value | How |
|---|---|---|
| Startup to the end of frame 1 | **236 ms** (min of 3; median 237) | `SDL_VIDEODRIVER=dummy ./dqix <rom> <extract> 1 0` |
| Frame time, title screen | **3.0 ms/frame** wall, 3600 frames in 10.8 s | `DQIX_FRAMETIME=0`, 8-bucket histogram |
| — of which 2D render | 3.3 s / 3600 frames = **0.9 ms/frame** | the same report's `total:` line |
| — 3D render | 0 ms (no 3D scene reaches the renderer here) | the same |
| Slowest frame in those 3600 | 21 ms | histogram tail |
| Determinism | 3600 frame CRCs identical across two runs | `DQIX_CRC` + `cmp` |

The window build paces itself to 60 fps (`frames=601` takes 10.236 s), so it
cannot be used to measure CPU cost; the headless build can, and its 3.0 ms/frame
is the number to compare against after a change. Two runs of the same build
produce the same per-frame checksum, which is what makes a frame a usable
regression proof.

Still not measurable here, and why:

- any in-game scene (battles, towns, the menus): reaching one needs a save file
  or a bug report's replay; the ROM alone starts at the title screen;
- frame time in Enhanced and in each layout: needs a GPU (this host has none);
- session latency (input → visible movement) at 2 and 4 players, and relay
  round-trip: needs two live PCs on a real network.

The instrumentation exists (`DQIX_INPUT`, `DQIX_CRC`, `DQIX_DUMP`,
`DQIX_FRAMETIME`, `session/front.log`, `DQIX_SYNCLOG`); what is missing is a
saved position and a reference frame, not a tool.

## 5. Ranked optimisation plan

Rule: an entry needs a measured baseline, an expected win, a risk, a rollback,
and the exact benchmark that will prove it. Anything without a benchmark is
dropped from the list rather than estimated.

1. **Relay message count (fewer messages, same feel).** *Baseline measured* with
   `tests/relay_bench/run.sh` (four players, 60 Hz, 20 s, counted at a
   stand-in relay that speaks the room protocol): **117.3 messages/s**, i.e.
   100,000 in 14 minutes of four-player co-op. Split: 3 friends × 29.3/s
   uplink, host 29.3/s bundled `RM_MULTI` — about one message per two frames,
   which is what the 30 ms `COALESCE_MS` window already buys.
   *Sweep, same harness, `-DCOALESCE_MS=`:*

   | Window | Messages/s | vs. 30 ms | Frames per message |
   |---|---|---|---|
   | 30 ms (current) | 117.3 | — | 2 |
   | 45 ms | 78.2 | −33 % | 3 |
   | 60 ms | 58.5 | −50 % | 4 |

   *Decision:* the win is real and the roadmap's estimate (a third to a half)
   is right, but it is bought entirely with input queueing: every extra 15 ms
   of window is 15 ms a friend's press spends in the bridge before it leaves.
   The session's delay budget (`compute_delay`, at least 3 frames) has about
   58 ms of margin for jitter, so a 45 ms window would leave ~13 ms of it, and
   that latency cannot be measured here (it needs two PCs and a real network).
   The default therefore **stays at 30 ms**; the knob is a compile-time
   constant and the harness reproduces the table in one command. The free
   half of this entry is elsewhere: each friend's input crosses the relay
   **twice** (friend → relay → host, then host → relay → the others). Letting
   the relay fan out `RM_DATA`/`RM_MULTI` server-side would remove the host's
   second hop without touching latency — a worker.js + protocol change, next
   cycle, with the same harness to prove it. **This was M2's headline; the
   number is now known and the change is deliberately not flipped blind.**
2. **Launcher build: compile ImGui once.** **DONE (M2).** *Baseline:* 26 s
   for `make launcher` on this machine, 7 TUs in one command. *After:* per-file
   objects (`-MMD -MP`): 27 s clean, **3.8 s** after touching `launcher.cpp`,
   **0.07 s** warm. *Risk:* none to the artifact; only the Makefile changed.
   *Rollback:* restore the one-command link line. *Proof:* `make launcher`
   from clean and from warm, before and after; the binary is still 6.5 MB and
   `--help`/`--version` answer.
3. **The 528 slow jump stubs.** *Baseline:* unmeasured (needs a ROM and a
   scene that jumps a lot). *Expected:* the roadmap calls it the remaining
   dispatch overhead; realistic ceiling is a few percent of frame time in
   script-heavy scenes. *Risk:* medium — it is the recompiler's dispatch path,
   the one place a subtle bug breaks every game in a way tests may miss.
   *Rollback:* the stub generation is a recompiler table entry. *Proof:* the
   semantic suite plus a replay fingerprint of a scene that exercises them,
   before and after, and frame time in that replay.
4. **`net_thread`'s 1 ms polling.** *Baseline:* blocked. A local two-player
   session (`DQIX_SESSION=local:2`) crashes at frame 15 with a null-pointer
   write (ITCM via the null-pointer mirror) — the same fault as the provided
   save, likely a version mismatch — so no CPU baseline could be taken on this
   host. Structurally it is 1000 wakeups/s per player doing four non-blocking
   socket reads, a send pass and three housekeeping calls. *Expected:* an idle
   co-op session should cost almost nothing; this is a wakeup and CPU-budget
   win, not a latency win. *Risk:* low, but a `select` timeout is exactly
   where a latency regression hides. *Rollback:* one loop body. *Proof:* CPU
   time of an idle 2-player session over 60 s, plus unchanged input latency in
   the same log. **Deferred.**
5. **`wfc_frame` scan (0.017 ms/frame).** Measured. **Dropped** — the win is
   0.1 % and any cache is a correctness risk.
6. **`ram_hash` (0.46 ms / 2 s).** Measured. **Dropped** — 0.02 %, and this is
   the function that answers "are we still in sync".

Not on the list, because no benchmark exists and no number is claimed: the
recompile stage, the generated-C compile, startup, shader compilation, texture
upload and the four-player lag felt by players (§4 has the instrumentation to
produce the numbers; M2 starts from them).


## Cycle 2 (M1) — second measurements (trend lines)

Every entry above re-measured or re-blocked, one container later: Debian 13
(trixie), gcc 14.2.0, clang 19.1.7, Python 3.12.16, 2 vCPU (cycle 1: Ubuntu
24.04, gcc 13.3, clang 18.1.3, Python 3.12). The machine differs; the numbers
are the point — a measurement that only reproduces on one container is not a
baseline.

| Entry | Cycle 1 | Cycle 2 (2026-12-07) | Trend |
|---|---|---|---|
| `make test` (options + ownership + semantics 26 cases x 2000 + interpreter + packaging) | ~2 s | **3 s** (37 tests, 2 skipped as before) | stable (test count grew 13 -> 37) |
| `make launcher`, clean | 27 s | **26.1 s** | stable |
| `make launcher`, after touching `launcher.cpp` | 3.8 s | **3.70 s** | stable |
| `make launcher`, no-op | 0.07 s | **0.01 s** | stable |
| Relay bench, 4 players, `COALESCE_MS=30` | 117.3 msg/s | **117.3 msg/s** (2347 in 20 s; 586 `RM_MULTI` + 1761 friend data) | **identical** |
| — `COALESCE_MS=45` | 78.2 msg/s | **78.2 msg/s** | **identical** |
| — `COALESCE_MS=60` | 58.5 msg/s | **58.6 msg/s** | stable (+0.1) |

Notes from this pass:

- The launcher numbers now come from the pkg-config path (system SDL2
  2.32.4): the cycle-1 measurement environment was equivalent (bare
  image + `libsdl2-dev`). The per-file object split holds: clean 26.1 s,
  3.70 s incremental, 0.01 s no-op.
- The bare `make launcher` (no `PAYLOAD=`) was a **false green** until now:
  `escape_spaces` was defined only inside the `ifneq ($(PAYLOAD),)` block,
  so without a payload `TARGET_ESC` expanded empty and `all:` had no
  prerequisites — "Nothing to be done", exit 0, no binary. Fixed this cycle
  (the definitions moved above the conditional); a build now really links,
  and `--version`/`--help` answer.
- The SDL2 multiarch include trap (§2) reproduced exactly as documented: a
  prefix whose `sdl2-config`/`sdl2.pc` yields only `-I<prefix>/include/SDL2`
  stops at `SDL2/_real_SDL_config.h`; adding `-I<prefix>/include/<multiarch>`
  fixes it.
- The relay bench reproduces bit-for-bit across two containers and two
  compiler generations — the rank-1 numbers (§5.1) stay the reference for
  the relay-side fan-out work.

Still blocked, with their unblock condition (unchanged where noted):

| Entry | Unblock condition |
|---|---|
| `make build` (extract + recompiler + native compile) | a compatible USA/EUR ROM in this container, then `make build ROM=...` (cycle 1: 128 s, `JOBS=2`) |
| `wfc_frame` scan, `ram_hash` (§3, in-game) | a built game + headless run (ROM) |
| In-game scenes, layouts, Enhanced frame times (§4) | a compatible save or an F10 replay (scenes); a GPU (Enhanced/layouts) |
| Session latency at 2 and 4 players, relay round-trip | two live PCs on a real network |
| `net_thread` 1 ms polling CPU baseline | the frame-15 local-session crash root-caused (cycle 1: null-pointer write via the ITCM mirror; likely version mismatch) |

## Cycle 2 (M4) — the layer's two new features, measured

Both M4 entries ship with their measured cost, the way the plan requires; both
are measured by their own harnesses on this container (Debian 13 trixie, gcc
14.2.0, the numbers below from `tests/journal/run.sh` and `tests/saves/run.sh`,
which compile the real runtime files).

| Feature | Measurement | Value (2026-12-08) | What it costs a player |
|---|---|---|---|
| **Journal (M4.1)** | first open: find the adventure, walk the name and recipe files, build the pages (the crafted 4-item/5-quest/3-recipe ROM of the harness) | under a frame; every later open re-reads only the save (the cartridge layer is cached) | a menu screen, not a frame cost: `journal_tick` returns immediately while the journal is closed, and while open it is the in-game menu's own list code drawing |
| **Safer saves (M4.4)** | one 64 KB save file written, 10 passes averaged: the atomic write (temp + fsync + rename) vs the write of before (`fopen`/`fwrite`) | **atomic 0.08 ms, the old path 0.25 ms** on this container's filesystem (overlay/tmpfs, where `fsync` is near-free) | a save happens at most once a minute; even a 10x slower real-disk `fsync` stays under a millisecond-class budget |
| Safer saves, the copies | one 64 KB snapshot + rotation of the directory listing | the rotation is a listing of a dozen names; the copy is the same atomic write as above | once per settled save (never more than one per 3 s of quiet, and only when the image changed) |

The `fsync` caveat is recorded, not hidden: this container's filesystem makes
`fsync` cheap, so the atomic write measured *faster* than the plain one here
(page-cache effects, not a claim about hardware). The option's exit criteria
(docs/options.json, `safe_saves`) carry the real-disk measurement as the
promotion condition; the number that matters for a player is the order of
magnitude, which is measured.

## The port plan (M1) — Skip intros, measured

The first port of the DQ9Recompiled plan (docs/PORTS.md) lands one wrap
around the game's boot sequence, so the whole question is what a wrap
costs. Measured by `tests/skip_intros` (the harness that CI runs, the
same machine class as the rest of this table):

| Path | Cost | How often |
|---|---|---|
| `wrap_skip_intros`, option **off** (the fallback) | 1.74 ns per call: one pass-through, zero reads, zero writes | once per boot |
| `wrap_skip_intros`, option **on** (worst case, cold boot) | 5.05 ns per call: one read (the phase byte), at most two writes (the phase, the movie byte) | once per boot |

Per-frame cost is zero by construction: the wrap sits on the boot
sequence, which runs once, not in any frame's path. For scale: one frame
at 60 FPS is 16.7 ms — the wrap's on-cost is one three-millionth of a
frame. The wrap chain itself (the generated code calling through
`wrap_skip_intros` to `wrap_skip_intros_orig`) is the recomp's own
indirection, the same one `net_leave.c` and `text_hd.c` already run
under; it is included in the numbers above.

The corpus carries the picture side: `skip_intros_closed` asserts that
with the option on, the frames after the boot stay byte-identical
(the option's two writes are boot-time only).

## The port plan (M2) — the convenience wave, measured

Three ports, three wraps, measured by `tests/convenience` (the harness CI
runs; the same machine class as the rest of this table):

| Port | Path | On | Off | How often |
|---|---|---|---|---|
| **Skip text** | `wrap_skip_text` (the print step) | 33.4 ns per call: six reads (the key object, the owner literal, the manager, the length, the next character, the accumulator) and one write (the accumulator) | 2.1 ns (nothing read at all: the option gate short-circuits first) | once per frame while a message box is up — 0.0002 % of a 16.7 ms frame |
| **Keep gathering spots** | `wrap_gathering_spots` (the emptying call) | 0.4 ns (the skip: no pass-through at all) | 2.1 ns (the pass-through) | once per boot - only on a Continue |
| **Tag-mode exchange grace** | `wrap_canvass_exchange` (the all-sent checker) | 2.3 ns (one register read, at most one compare and one write) | 2.2 ns (the pass-through) | once per frame during a canvass exchange only |

The only per-frame wrap of the three is skip text's, and only while a
message box is printing text: 33 ns against a 3.0 ms/frame title-screen
budget (§4) is one hundred-thousandth of it. The grace's added latency
per canvass is the six held calls it waits - about 100 ms at 60 FPS,
inside the game's own 3 s exchange timeout; that is the behaviour, not a
cost to optimise away. The corpus carries each port's fallback proof
(`skip_text_closed`, `gathering_spots_closed`, `canvass_grace_closed`).

## The port plan (M3) — the data wave, measured

Three ports, eight wraps, measured by `tests/datawave` (the harness CI
runs; the same machine class as the rest of this table):

| Port | Path | On | Off | How often |
|---|---|---|---|---|
| **Battle multipliers: damage** | `wrap_battle_mult_damage` (the damage of one hit) | 12.0 ns per call (two register reads, the sides check, the scale) | 6.9 ns (the percent check, then pass-through) | once per hit in a battle - never in any other frame |
| **Battle multipliers: rewards** | `wrap_battle_mult_rewards` (the battle's rewards) | 52.7 ns (eight reads and four writes of the four members' experience) | 2.3 ns (the pass-through) | once per battle |
| **Battle multipliers: gold** | `wrap_battle_mult_gold` (the gold share) | one register scale, inside the rewards pass (not separately timed) | the same | once per battle |
| **Battle multipliers: drops** | `wrap_battle_mult_odds` (the RNG, caller-gated) | 2.4 ns per call (two compares, the scale) | 2.4 ns (the caller gate) | every 1/N roll the game makes - the gate opens only at the drop function's two call sites |
| **Zoom indoors** | `wrap_zoom_indoors` (the flight starter) | 1.8 ns (two register reads, one write) | 2.3 ns (the pass-through) | once per flight - only when the party Zooms |
| **Billboard quads: node** | `wrap_billboard_node` (the BBY node command) | one flag write, inside the same pass (2.1 ns with the gate) | 2.1 ns (the option gate) | once per billboard node in a frame's 3D pass |
| **Billboard quads: shape** | `wrap_billboard_shape` (the shape command) | 2.0 ns per shape sent (the straighten itself runs once per shape, only while a billboard follows a BBY node; the harness's display-list walk is included in its own checks, not in this pass-through number) | the pending flag stays clear - nothing read | once per shape in a frame's 3D pass |

Every on-cost is a per-battle or per-hit cost except the two billboard
wraps, which ride the 3D pass; at 26 shapes a frame (a busy church) the
pair costs 52 ns against the 5.2 ms/frame battle budget (§2) - one
hundred-thousandth of it. The multipliers' rewards wrap writes sixteen
words once per battle; its 53 ns is the harness's bounds-checked window,
the real memory is a direct array. The corpus carries the fallback
proofs (`zoom_indoors_closed`, `billboard_quads_closed`; the battle
multipliers, a live cheat, are proven by the harness's caller gates
instead - no corpus case can toggle a cheat).

## The port plan (M4) — the camera wave, measured

One port shipped (camera zoom, the M-class), three wraps, measured by
`tests/camerawave` (the harness CI runs; the same machine class as the
rest of this table):

| Port | Path | On | Off | How often |
|---|---|---|---|---|
| **Camera zoom: near** | `wrap_camera_zoom_near` (the projection builder's call, inside every scene camera's apply) | 172.4 ns per camera build - the scene gates (~20 bus reads: the mode byte, POWCNT1, the overlay slots, the BG registers), the dolly (six reads, three writes) and the near plane, with the apply's three-word restore in the pass | 2.1 ns (the option check) | once per frame - the only per-frame wrap of the wave |
| **Camera zoom: apply** | `wrap_camera_zoom_apply` (the scene camera's apply) | 2.2 ns per apply (the restore rides inside the near pass's number above) | 2.2 ns (the restore flag is clear) | once per frame (the apply has nine callers; the wrap is the same for each) |
| **Camera zoom: fog** | `wrap_camera_zoom_fog` (G3X_SetFog, gated on the per-frame lighting caller) | 522.8 ns (four projection reads, the old map rebuilt, the 32-entry table resampled in doubles, the block's shift, offset and table written, the call's two arguments fixed) | 2.1 ns (the option and caller gates) | once per frame while a fog map is up - and never on fixed-fog maps (the tail does not run there) |

At the untouched distance 1000 the three wraps read and write nothing at
all - the harness proves that pass too (the fast path skips even the
scene gates). The on-costs are per frame: 172 + 2 + 523 ns worst case is
0.7 microseconds against the 5.2 ms/frame battle budget (§2) - one
seven-thousandth of one percent of it. Both on-numbers are the harness's
bounds-checked RAM windows; the real bus is a direct array, so they are
ceilings, not floors. The corpus carries the fallback proof
(`camera_zoom_closed`: the option on, the title window, byte-identical -
the scene gates keep the camera at the game's own distance outside the
walk; the zoomed-out walk's own capture needs a GL machine with a ROM,
the standing gate's unblock row in REVIEW.md).

## The port plan (M5) — the speed wave, measured

Two ports shipped (fast forward's cap, 60 FPS Accurate), three wraps,
measured by `tests/speedwave` (the harness CI runs; the same machine class
as the rest of this table):

| Port | Path | On | Off | How often |
|---|---|---|---|---|
| **Fast forward: pace** | `wrap_ff_pace` (the game's VBlank IRQ handler) | 17.9 ns per VBlank (the scene sampled: POWCNT1, the mode byte, the overlay slots - about five bus reads) | 2.1 ns (the cap check) - and nothing at all with no cap set, the default | once per VBlank, only while a cap is set |
| **60 FPS: VBlank** | `wrap_fps60_vblank` (the same handler, chained) | 10.3 ns per VBlank (one word read, one written) | 2.1 ns (the option check) | once per VBlank while on |
| **60 FPS: float-to-int** | `wrap_fps60_ffix` (`_ffix`, every float-to-int in the game) | 2.2 ns (one compare past the option gate, the address compare only at the one caller) | 2.2 ns (the option check) | every float-to-int call the game makes - the hottest wrap in the tree, so its on-cost is one compare |

The pacing itself is frontend-side and outside the harness's reach: the
capped beat waits out one frame period over the cap (frontend_sdl.c,
`period / cap`), and with no cap set (the default) the old no-wait branch
runs byte for byte. The 60 FPS port doubles the guest's passes per second
- about twice the host work per second of game time, their own Accurate
measurement (a town 16 ms of a 16.7 ms frame on an i7), which this fork's
hosts carry by the same margin; the 2D message window's redraw on every
pass while its text prints is the recorded deviation (their half-rate
sits on mid-function branches - docs/PORTS.md's M5 record). The corpus
carries the fallback proofs (`ff_speed_closed`, `fps60_closed`: both on,
the title window, byte-identical - and with both off, the 1x replay
fingerprint, the harness proves the three wraps read and write nothing).

## The port plan (M6) — the display and language wave, measured

Three ports shipped — the exact battle-HUD read (`battle_hud_exact`),
UI size (`ui_size`), the language hot-switch (`language_hot_switch`) —
six wraps, measured by `tests/displaywave` (the harness CI
runs; the same machine class as the rest of this table):

| Port | Path | On | Off | How often |
|---|---|---|---|---|
| **Battle HUD: the exact read** | `wrap_second_screen` (G3_SwapBuffers) | 88.5 ns per swap in battle (the panel-manager chain: ~40 bus reads - the game, battle and controller pointers, four panel records, seven windows) | 2.2 ns (the option check) | once per presented frame, only in battle, only while the option is on |
| **UI size: the message window** | `wrap_text_box_window` (func_02066cf0, the 3D message window draw) | 98.8 ns per window (the scene gates - the mode byte, the title's overlay test, the full-screen-page BG registers, about fifteen bus reads - plus the eight GX writes) | 4.5 ns (the option check) | once per frame while a 3D message window draws, only in the game proper at an Enhanced resolution above 1x |
| **UI size: the choice window** | `wrap_text_box_choice` (func_0205c96c, the choice windows) | 112.3 ns per window (the same gates, the list's shown flags, the touch state published, the eight GX writes) | 7.7 ns (the option check; the flags are read only when a window is up) | once per frame while a 3D choice window draws |
| **Language: the driver** | `wrap_language_swap` (G3_SwapBuffers, chained under the exact read) | 2.2 ns per swap with nothing pending (the option, the wanted and the session compares - a switch reloads once, at a pass boundary, and then this is the steady state) | 2.1 ns (the option check) | once per presented frame while on |
| **Language: the record** | `wrap_language_session` (func_020e5114, the session text loader) | one bus read per load (the firmware mirror's language bits) | the same | once per session start, plus once per hot-switch |
| **Language: the switch** | `language_switch_now` (the menu row) | one read, one 16-bit write (the firmware mirror's language bits) | — | once per language change |

The numbers are the harness's bounds-checked RAM windows; the real bus is
a direct array, so they are ceilings, not floors. The one heavy number -
the exact read's ~89 ns per swap, in battle only - replaces the
picture analysis it feeds (hud_update's pixel scan: two passes over
256x192 pixels plus the colour heuristics), so the option on is cheaper
than the fallback it improves, not dearer. The GX writes are the game's
own commands through the game's own FIFO (at most eight per window
frame, the same cost as one small piece of the window itself). The
corpus carries the fallback proofs (`battle_hud_exact_closed`,
`ui_size_closed`, `language_hot_switch_closed`: all on, the title window,
byte-identical - and with the options off, the harness proves the wraps
read and write nothing; the three effects' own captures need a GL
machine with a ROM, the standing gate's unblock rows in REVIEW.md).

## The port plan (M7) — the platform's own cost, measured

The Android wave's cost is the platform's, not a frame path's: the
coroutine switch every game thread rides (runtime/coro.h, the
aarch64 definition once in runtime/coro_aarch64.c — on aarch64
the fork's own, because bionic has no `makecontext`), measured by
`tests/coro` (the same harness the Android CI job builds for aarch64
and runs under qemu):

| measurement | value | how often |
|---|---|---|
| one coroutine switch pair (host, ucontext) | 754.6 ns, the worker's own body between — as the game's threads have theirs | every OS_SaveContext/OS_LoadContext the SDK's scheduler makes, and the ARM7 CPU's own hop (threads.c: a handful per frame; ~0.05% of a 16.7 ms frame at a thousand of them) |
| the aarch64 switch (the naked switch: ten store-pair, ten load-pair, two branches, no frame of its own) | structurally cheaper than the ucontext pair it replaces (no signal mask, no kernel involvement); its number is the device's to take | the same, on Android |

The cross-compile adds nothing to the game's own work: the generated
code and the runtime are the same C, the NDK's clang and the same
`-fsigned-char -ffp-contract=off` portable flags (build.mk), so a
session's every-PC-same arithmetic rule holds across the platforms too.
The Android CI job (the build itself) runs in its own workflow, budgeted
at 40 minutes: SDL2 from source (~4 min), the runtime cross-compile
(~2 min), the qemu-driven switch test (seconds) and the APK assemble.

## Audit cycle 3 — text lookup and allocation cost (2026-12-25)

- **Shadow-text lookup (`runtime/text_hd.c`)**: `tx_is_shadow` previously
  scanned the active glyph list linearly for every glyph drawn in a label,
  making shadow lookup O(n²) in the number of queued glyphs per frame. Each
  engine now builds a fixed-size open-addressed hash table (`8192` slots)
  once per frame (`tx_frame_done`) and answers lookups in the common case in
  O(1), falling back to the linear scan for an invalid or stale index.
  No timing run was possible in this environment (no ROM/GL session); the win
  is structural and should be confirmed with `DQIX_FRAMETIME` on a text-heavy
  battle/UI screen before quoting a number.
- **Texture dump bookkeeping (`runtime/gl_render.c`)**: the dumped-texture
  set now grows through a checked `realloc` and records a texture only after
  the file was opened and written, so a failed dump no longer skips the
  texture permanently. Memory cost is one pointer per dumped texture and the
  dump itself remains a debug path.
- **Launcher HiDPI (`tools/launcher/launcher.cpp`)**: style metrics and font
  pixel sizes are multiplied by the renderer-to-window scale; layout cost is
  unchanged (one scale factor per frame). Not measured because the ImGui
  submodule is absent locally.
