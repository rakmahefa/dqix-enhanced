# Milestones — the eight-milestone port plan, branch `dev`

A linear plan, no longer a repeating cycle: six milestones port the hook
system and the features of `birabittoh/DQ9Recompiled` into this fork's own
mechanisms (`wrap.txt` / `hle.txt` / `patches.txt` and the C runtime), the
seventh brings the launcher and the payload to Android with the Enhanced
mode, and the eighth closes on CI and distribution. This file is the whole
plan; there is deliberately no `ROADMAP.md` in this fork (the upstream one
was removed — ownership rule `deleted-upstream`). The repeating-cycle model
ran for two cycles; cycle 2's completed plan lives under the tag
`milestones/cycle-2`, and cycle 3 was replaced by this plan on 2026-12-08,
the day it opened, before any work landed (nothing to freeze, no tag).

**Branch model.** `upstream` tracks `sackchief/dqix-enhanced`; upstream
merges land on `upstream-dev` (the sync unit). **`dev` is the work branch**:
cut from `upstream-dev`, all plan work lands on it, and it merges from
`upstream-dev` with normal merge commits. No rebase, no reset.

## Non-negotiables (unchanged since cycle 2)

1. **Canonical artifact = the two-archive release** (`make release`,
   `tools/launcher/package.py` since cycle 2's M5): the product archive
   (launcher + SDL2 payload, per architecture) and the source archive (once
   per version). A source-only archive is not the product.
2. **No ROM, no generated game code, no saves** in any distributed file.
3. **Upstream stays mergeable:** merge commits only; fork logic lives in
   fork files; conflicts only in the declared `shared` paths (thirteen as of
   cycle 2's M5: the eleven after the v36.5 merge plus
   `.github/workflows/macos-ci.yml` and `runtime/mod_cheats.c`, both with
   recorded reasons — `docs/OWNERSHIP.md`).
4. **Every optimisation has a benchmark; every fix a proof of no
   regression** (replay fingerprint, golden frame or test).
5. **Upstream deletions stay deleted:** AppImage packaging,
   `tools/build-game.sh`, `docs/LINUX-APPIMAGE.md`, `ROADMAP.md` —
   guarded by `tools/ownership.py` and
   `tests/packaging/test_upstream_policy.py`, extended, never weakened.
6. **Evidence closes milestones:** a green CI run, a recorded number, a
   published artifact, a reviewed diff — never "looks fine".

## Standing rules (the old cycles' M1–M3 duties, always on, never a milestone)

- **First-push green.** `dev` green on the first push of each change; a red
  check costs a fix-up push — at most one per milestone, named in the log.
  CI green on `dev` **and** `upstream-dev`.
- **Upstream absorbed as it lands.** The next merge, whenever upstream
  ships one, with 0 conflicts outside the declared shared set; the drill
  timed in `docs/UPSTREAM-SYNC.md`; the known-defect register re-triaged,
  **P0 = 0**, verified against the merged tree. The macOS `link.h` fix
  upstream needs is still to be filed by the owner (fixed here since
  cycle 2's M5).
- **Six marks or not shipped.** Every feature — ported or native — carries
  its options-model entry, off-by-default switch, matrix cell, corpus case,
  measured cost and fallback proof at its milestone's close.
- **Classic identity is the standing gate.** Anything that touches graphics
  (M4, M5 and M6 here) asserts the golden capture on a GL machine with a
  ROM; it is never skipped, only blocked with a named unblock.
- **Ports are fail-closed on unverified addresses.** A hook site not
  verified against a real ROM ships disabled, with its REVIEW.md row
  carrying the unblock — the GPC2 precedent. DQ9Recompiled's sites are EU
  (YDQP) addresses; this fork is USA-first with `tools/region.py`.

## The plan

| # | Milestone | Question it answers | Bar |
|---|---|---|---|
| M1 | The port map, and the first port as the measurement | What exactly gets ported, in what order, and what does one port cost? | `docs/PORTS.md` complete: every DQ9Recompiled hook file and README feature classified *port* (sites, mechanism, wave, cost class) / *already covered* / *out of scope*, each struck entry with a dated reason; the EU→USA address discipline proven on a real site; **skip intros** shipped with all six marks; the per-port cost (wrap entries, tests, CI seconds) recorded |
| M2 | Convenience wave | Do the game-logic ports land as routine? | Seven ports — skip text, quit to title, recent commands, profile page, sound catchup, gathering spots, canvass exchange — each with all six marks, off by default; every port's cost inside the M1 band (+50%); no red first push |
| M3 | Data and battle wave | Does the data layer port without colliding with the cheats layer? | quest limit, inn guests, grotto draw, battle multipliers, battle targets, zoom indoors, billboard quads — all six marks each; the cheats-layer arbitration recorded; the corpus grows with every port |
| M4 | Camera and movement wave | Can the camera hooks drive the game's own matrices from our controls? | camera zoom, camera rotation, analog movement (`controls.c`: wheel, stick) — all six marks each; the golden capture asserted on a GL machine with a ROM; every address ROM-verified or fail-closed |
| M5 | Speed wave | Can the game run faster without changing what it computes? | fast forward (x2/x3/x4, during the turn only — closes the carried M4.3 row) and the 60 FPS mode (Fast/Accurate) re-implemented against this fork's own frame loop; 1x replay fingerprints unchanged; before/after benchmarks in `docs/PERF.md` |
| M6 | Display and language wave, the strike record final | Do the display ports add to the Enhanced mode instead of forking it? | 2nd-screen overlay (arbitrated against Dynamic Widescreen), text box size (arbitrated against HD text), language hot-switch (+ JP) — all six marks; the out-of-scope record final (mouse menus, touch buttons, virtual stylus: absorbed by M7's own input layer; netplay relay: this fork keeps its own); **no `?` cell left in the matrix**; the corpus re-captured |
| M7 | Android, with the Enhanced mode | Does the product run on Android with the Enhanced 3D? | the payload built for Android (aarch64 NDK, the SDL2 frontend), a Gradle launcher APK (DQ9Recompiled's `android/` as the MIT reference), Enhanced 3D + HD text validated on an Android GPU, touch controls through the existing input layer; the APK joins the product archives; no ROM in the artifact; end-to-end on hardware — or an emulator, with its limits recorded |
| M8 | CI and distribution close | Is what we publish right, and is everything green? | the Android job in CI green; the release published — or the relay gate carrying a dated owner task; every evidence number linked to a hosted run; budgets re-measured (artifact size, CI minutes, corpus coverage); `docs/PORTS.md` closed — every entry shipped or struck with a dated reason; upstream current at close |

## Where we stand (assessed 2026-12-08, the plan opening)

This fork (`dev` @ `1b53990` = upstream v36.5 merged + cycle-2 work + the
port plan's M1-M2; no release since v34.0.1 — the publish is gated on this
fork's own
relay, `docs/RELEASE.md`). Upstream (`sackchief/dqix-enhanced`, `main` @
`2a0adfd`, v36.5): their macOS CI is red on `main` (the cheats mailbox's
glibc `link.h`, fixed here and to be filed upstream by the owner); nothing
newer than v36.5 was merged at cycle-2 close. M1 is closed (skip intros,
all six marks); M2 is closed (three ports shipped, four re-classed with
dated reasons); M3 is closed (three ports shipped — battle multipliers,
zoom indoors, billboard quads — six re-classed with the blockers the
wave's dive found, docs/PORTS.md); M4 is closed (camera zoom shipped with all six marks on the fork's own three seams — the M-class port; camera rotation re-classed on the clamp branches, analog movement struck as already covered); M5 is closed (fast forward's cap and 60 FPS Accurate shipped — the frame-locked guest clock answered their whole runner half by construction; the Fast mode, the sound catchup and the 2D half-rate struck with dated reasons; the carried M4.3 row closed); M6 is closed (the exact battle-HUD read, UI size's 3D half and the language hot-switch shipped with all six marks, each arbitrated against this fork's own mechanisms — the layouts, HD text, the fork's own firmware; the strike record final: mouse menus, touch buttons and the virtual stylus with M7's input layer, the netplay relay this fork's own, the JP half off its region set; the camp menu, the actions' names and the title reload re-classed with their named unblocks; no `?` cell left in the matrix). M7 is closed (the payload builds for aarch64 — the NDK clang, the fork's own aarch64 coroutine switch where bionic has none, proven under qemu in CI — and the Gradle APK assembles, the APK template joining the product archives with no game code in any of it; the owner's first device install caught the template dying inside its own load, and the sixth fix-up's empty game surface closed it — the template starts and explains itself now; the Enhanced-on-Android-GPU pass and the hardware end-to-end blocked with their named unblocks, the touch buttons and the virtual stylus decided against for the pass). M8 is open — widened by the owner's call to the launcher itself: the same launcher + payload system on the phone, the payload and the source directly integrated in the one APK, and Android in the RecompLauncher zips.

### The fork's own layer, carried into the plan

| Capability | Evidence |
|---|---|
| Two-archive release: product (3.8–3.9 MB/arch) + source (12.6 MB/version), deterministic, checksummed | `tools/launcher/package.py`, `make release`, `tests/packaging/test_artifact_contract.py`, cycle-2 run #50 |
| Own CI on three platforms: Linux checks (57 s), Linux x86_64 matrix (3 min), macOS (88 s) — all on `dev` and `upstream-dev` | `.github/workflows/checks.yml`, `rakmahefa_matrix.yml`, `macos-ci.yml` |
| Options model + interaction matrix + golden corpus (45 options, 7 features, 25 cases) | `docs/options.json`, `docs/OPTIONS.md`, `tests/golden/` |
| Ownership map and conflict budget enforced by tests (13 shared paths) | `tools/ownership.py`, `docs/OWNERSHIP.md`, `tests/packaging/test_upstream_policy.py` |
| Journal + Safer saves (cycle 2's M4), off by default, with proofs without the game | `runtime/journal.c`, `runtime/safe_save.c`, `tests/journal/`, `tests/saves/` |
| Measured performance baseline, relay benchmark, atomic-save cost | `docs/PERF.md`, `tests/relay_bench/` |

### Carried backlog (outside the plan's waves; taken between waves or after M8)

- `M4.2` `[local]` **Minimap markers** — chests, pots, quest givers, grotto
  chest ranks; interior maps drawn from collisions.
- `M4.3` **closed in M5** — faster battles: the capped fast forward
  (x2/x3/x4 in 3D scenes) holds through a battle's turns; the automatic
  victory messages stay open, re-dated (a fork-native idea, no port).
- `M4.5` `[local]` **Modern windows / battle HUD style** — spike first: one
  window style on one menu, cost measured, Classic untouched.
- **Boat steering with the stick** — upstream's own open row; the cycle-2
  pick record (D-pad steering confirmed, no in-tree boat state address, no
  ROM here) is the first thing to re-test on a machine that has a ROM.

## M1 — The port map, and the first port as the measurement

**Goal:** the whole port surface classified once, and one port shipped as
the measured cost of them all.

- [x] **`docs/PORTS.md` written** — every DQ9Recompiled hook file
      (`src/hooks/`, ~30 features) and README feature classified: *port*
      (source files, hook sites by module + address, target mechanism
      `wrap` / `hle` / `patch`, options entry, wave, cost class), *already
      covered here* (the heap-leak patch, DQVC/Wi-Fi, netplay, Discord,
      Enhanced resolution, the options UI — each with the dated reason it
      is not ported), or *out of scope* (dated reason). The file is added
      to the ownership map as fork.
- [x] **The address discipline proven** — one real hook site translated
      EU (YDQP) → USA, its `tools/region.py` path green; unverified sites
      fail closed (off by default + a REVIEW.md row). Skip intros' two
      sites are region-stable from the shift table (below the 0x0200F3B8
      insert, and in an overlay), so one wrap entry serves both ROMs; the
      first moving site (M5's 020439DC, +0x10) is named in PORTS.md.
- [x] **Skip intros shipped with all six marks** — the smallest port (two
      sites, one option); the C++ translated into the C runtime, one wrap
      entry in `wrap.txt`'s delimited fork block (the file moved to
      shared, the fourteenth, with its reason — the block's markers are
      the only conflict surface).
- [x] **The cost recorded** — wrap/patch entries, tests added, CI seconds
      delta: the per-port number the next five milestones are held to
      (docs/PORTS.md, "The cost measured").

## M2 — Convenience wave

**Goal:** seven game-logic ports shipped as routine, at the measured cost.

- [x] **Seven ports, each shipped with all six marks or re-classed with a
      dated reason (docs/PORTS.md's M2 record):** shipped — skip text,
      keep gathering spots, tag-mode exchange grace (all off by default,
      fork-owned files only, one wrap each); re-classed — quit to title
      (blocked on the `machine_reset()` primitive, the two wraps' design
      recorded), recent commands and profile page (the panel/go seams need
      the ROM dive M3 takes anyway), sound catchup (fast forward's
      companion, to M5).
- [x] **The M1 cost band held** — every shipped port came in at the S
      class the map predicted: one wrap + one runtime file + the six
      marks; the measured numbers (skip text 33.4 ns on / 2.1 ns off per
      frame-wrapped call, gathering 0.4 ns on, canvass 2.3 ns on) are in
      docs/PERF.md and PORTS.md.
- [x] **The matrix and corpus grow with every port** — three cases
      (`skip_text_closed`, `gathering_spots_closed`, `canvass_grace_closed`)
      and three matrix cells added; no `?` introduced.

## M3 — Data and battle wave

**Goal:** the data-layer ports in, without colliding with the cheats layer.

- [x] **Three ports shipped, all six marks each:** battle multipliers
      (the arbitration port), zoom indoors, billboard quads — four
      re-classed with the blocker the wave's own dive found, and the two
      M2 carryovers (recent commands, profile page) re-classed with the
      dive's evidence: the mid-function seams this fork's wraps cannot
      reach (docs/PORTS.md, the M3 record, each with its unblock).
- [x] **The cheats-layer arbitration recorded** — the battle multipliers
      get one entry point, shared with the existing cheats mailbox (the
      live-cheat lists; the values travel in the session's input
      stream), and the Cheats menu's old Experience x2..x8 row is
      retired into them; upstream's own exp/gold code mods stay
      upstream's, the pair recorded in the model's interaction.
- [x] **A corpus case per option port's on/off identity**, named in the
      golden corpus (`zoom_indoors_closed`, `billboard_quads_closed`;
      the multipliers, a live cheat, are proven by the harness's caller
      gates instead — no corpus case can toggle a cheat).

## M4 — Camera and movement wave

**Goal:** the camera hooks driving the game's own matrices from our
controls.

- [x] **The wave's dive first:** all five camera-zoom sites and the two
      rotation compares are mid-function (their own tomls say so: register
      hooks and branch jumps), and the analog-movement site is a branch
      jump — so the wave went as the M3 one did: one port shipped on this
      fork's own seams (camera zoom, all six marks), one re-classed with
      its blocker (camera rotation: the clamp runs before the position is
      computed, so no wrap-side seam exists; the setter 0x0202e6a8 named
      by their own jump target, the unblock recorded), one struck as
      already covered (analog movement: `walk_any_direction`'s stylus walk
      is the fork's own, older, session-safe; docs/PORTS.md's M4 record,
      each with the dated reason).
- [x] **Camera zoom shipped with all six marks:** three wraps on this
      fork's own map (the projection builder's sole caller is the apply;
      the fog helper's per-frame caller is the lighting recompute; the
      region shifts land exactly on their EU addresses), the wheel and
      the right stick as the controls, the scene gates (battle, cutscene,
      full-screen page, title keep the game's own framing), the eased
      distance, the near plane moved out with the camera, and the fog
      resample (the harness proves the invariant: each pixel keeps the
      fog it had at 100%). The deviations recorded (REVIEW.md): the dolly
      lands before the apply's own adds (the shake keeps its amplitude),
      the fog reads the wrap state, Auto is struck (this fork's
      widescreen layouts own the window question), and fixed-fog maps
      keep the map's own fog (their redirect is a mid-function branch
      jump no wrap can take).
- [x] **The golden capture asserted** — or blocked with its named
      unblock, per the standing gate: blocked, no ROM here. The corpus
      case `camera_zoom_closed` is declared (the option on, the title
      window, byte-identical — the fallback proof); the zoomed-out
      walk's `crc_differs` case needs a GL machine with a ROM
      (REVIEW.md's unblock row).
- [x] **Every address ROM-verified or fail-closed:** the three wrap
      entries sit on function entries proven in this fork's own map
      (sole-caller and two-caller edges), the register and offset
      meanings are DQ9Recompiled's documented reverse engineering, the
      option ships off by default experimental (the GPC2 rule), and the
      region shifts land exactly (+0x10 on all three).

## M5 — Speed wave

**Goal:** faster play with 1x unchanged — and the carried M4.3 row closed.

- [x] **Two ports shipped, all six marks each:** fast forward speed (the
      cap x2/x3/x4 in 3D scenes, sampled at the VBlank on the guest's own
      thread, no limit the default = the old pacing exactly) and the 60
      FPS mode, Accurate — re-implemented against this fork's own frame
      loop, not ndsrecomp's: the fork's frame-locked guest clock makes
      their whole runner half (the ARM9 overclock, the card speedup, the
      scheduler windows) unnecessary, so the port is the guest's own
      wait — the VBlank handler's count doubled — plus the battle
      slow-motion's float-to-int answered at its one call. Their Fast
      mode (the renderer's interpolation), the sound catchup (answered by
      this fork's lockstep by construction) and the 2D window's
      half-rate (mid-function branches) are struck with dated reasons
      (docs/PORTS.md's M5 record).
- [x] **1x replay fingerprints unchanged** — with both options off the
      three wraps read and write nothing and only pass through (proven
      by tests/speedwave); the corpus carries the fallback proofs
      (`ff_speed_closed`, `fps60_closed` — both on, the title window,
      byte-identical), and the real-ROM replay fingerprint is the exit
      criteria's item (the standing unblock: no ROM here). Before/after
      benchmarks added to docs/PERF.md (the wave's table, plus the
      carried host cost noted: 60 FPS is about twice the game's work
      per second of game time, their own Accurate measurement).
- [x] **M4.3 closed in the backlog** — the capped fast forward answers
      "faster battles": a cap of x2/x3/x4 holds through a battle's
      turns, the slow enemy turn animations run at the cap, the menus
      around them uncapped (docs/PORTS.md's M5 record); the automatic
      victory messages are re-dated, still open, a fork-native idea no
      port carries.

## M6 — Display and language wave, the strike record final

**Goal:** the display ports added to the Enhanced mode, not forking it.

- [x] **Three ports, all six marks each:** the exact battle-HUD read
      (the 2nd-screen overlay's data half — the game's own panel records
      read at the swap and published for the HUD, the layout half struck
      as already covered by the fork's own layouts — arbitrated against
      Dynamic Widescreen); UI size (the 3D message and choice windows at
      a fixed size about the centre, the sharpness floor at the Enhanced
      resolution, the choice touch mapped back — the 2D half struck
      against HD text and the layouts' own window question); the
      language hot-switch (the firmware mirror written — the game's own
      refresh before every text load carries it — and the session text
      reloaded through the game's own loader, called by address from
      the swap wrap at a pass boundary: the vanish mod's dispatch_call
      pattern, the first port to use it). The JP half struck with their
      own rule (only a JP-carrying cartridge; this fork's region set is
      USA + EU); the camp menu, the actions' names and the title reload
      re-classed with their named unblocks (docs/PORTS.md's M6 record).
- [x] **The strike record final** — every out-of-scope entry dated
      (2026-12-09): mouse menus, touch buttons, virtual stylus (absorbed
      by M7's own input layer — final); netplay relay (this fork keeps
      its own — final). The M5 Fast-mode row's re-decision, which this
      wave owed: struck for good.
- [x] **No `?` cell left in the matrix** — every M6 cell supported and
      named to its code path (docs/OPTIONS.md; the assertable ones in
      the corpus); the corpus re-captured: the three fallback cases
      declared (`battle_hud_exact_closed`, `ui_size_closed`,
      `language_hot_switch_closed`), the effects' own captures the GL/ROM
      machine's unblock rows (REVIEW.md's M6 section, the standing gate).

## M7 — Android, with the Enhanced mode

**Goal:** the product on Android, Enhanced 3D on.

- [x] **The payload on Android** — the aarch64 NDK build of the SDL2
      frontend, the same runtime, no fork in the game's code: `make
      android` (the payload as libdqix.so, SDL_main the same entry the
      desktop has) and `make android-sdl2` (SDL2 for arm64 from its own
      pinned source). The one platform gap — bionic has no
      makecontext — closed by the fork's own aarch64 switch
      (runtime/coro.h + runtime/coro_aarch64.c, the one definition),
      proven by tests/coro under qemu in CI; the
      whole runtime cross-compiles with the NDK's clang, and the hosted
      consoles' scheduler rides the same switch (session.c).
- [x] **A Gradle launcher APK** — android/, after DQ9Recompiled's
      project (MIT, the attribution kept in android/NOTICE), the
      versioning, the signing recipe, the manifest; CI assembles it and
      uploads it. The launcher's install and update flow on Android is
      the player's own PC build (make android ROM=... into the APK's
      jniLibs slot, then gradle) — the no-ROM rule's answer: the APK
      template is the product, the game's own code the player's build,
      and they never meet in a download.
- [ ] **Enhanced 3D + HD text validated on an Android GPU** — BLOCKED
      with its named unblock (an Adreno 6xx / Mali-G7x class device,
      GLES 3.1+, the GLSL 330-to-ES pass written against it, not
      blind; the first Android pass runs Classic by the GL-fallback
      construction — REVIEW.md's unblock row).
- [x] **Touch through the existing input layer** — no separate control
      path: SDL2 delivers the touch as the mouse, the game's own layer
      feeds it as the stylus, the gamepad rides SDL2's controllers, the
      in-game menu is the menu. The touch buttons and the virtual
      stylus: decided against for this pass, dated (docs/PORTS.md's M7
      record) — re-decided with the Android UI pass.
- [x] **The APK joins the product archives** — package.py grows the
      platform (the third per-platform archive, the same two-download
      contract, one platform more), held to the same names, checksums
      and determinism by the artifact contract tests; no ROM in the
      artifact, and no game code either.
- [ ] **End-to-end on hardware** — BLOCKED with its named unblock (the
      CI runners have no GPU and no KVM for an emulator — the
      emulator's limits recorded, not pretended; the same device pass:
      install, boot, a battle, a save round-trip). The saves
      compatibility is by construction (the same files, the same
      formats, the same folder layout over USB).

## M8 — CI and distribution close

**Goal:** publish right, on evidence; everything green — and, the
owner's call after the first device install, the launcher + payload
system on Android itself: the same product, one download, the player
picking the ROM and the workspace folder on the phone.

- [x] **The launcher in the APK** — the same launcher + payload system
      the desktop ships, directly integrated: LauncherActivity (the
      app's first screen: choose the ROM, choose the workspace folder,
      prepare, play, export the source), the on-device extractor
      (runtime/rom_extract.c, the C port of tools/extract_rom.py held
      byte-identical by a synthetic-ROM test — never a real one), the
      game running through the interpreter with its own timing
      (runtime/interp.c, the estimate the generated code always fed
      the same counters), the source riding in the APK (make
      android-source). Blocked only on the hardware pass: the
      interpreter's speed and the flow itself on the owner's device
      (docs/REVIEW.md's M8 rows).
- [x] **Android in the RecompLauncher zips** — make-release.py --apk:
      DQIX-Enhanced-\<version\>-Android-arm64.zip (the APK built at the
      tag, ANDROID.txt, recomplauncher.json), the two-download contract
      grown one platform more — one download on Android.
- [x] **The Android job in CI** — green on `dev` (the `upstream-dev` head sits at the v36.5 sync unit, its own CI green there; no upstream merge has moved it since).
- [ ] **The release published** — or the relay gate carrying a dated owner
      task: the fork's worker deployed, `DQIX_RELAY_URL` set, then
      `git tag vX.Y` (one command; the pipeline does the rest, now with
      the APK).
- [ ] **Every evidence number linked to a hosted run**; budgets
      re-measured: artifact size, CI minutes, corpus coverage.
- [ ] **`docs/PORTS.md` closed** — every entry shipped or struck with a
      dated reason; no wave left half-landed.
- [ ] **Upstream current at close** — the last upstream merge absorbed
      under the standing rules.

## Feasibility legend

`[local]` buildable and testable in this environment (ROM + clang + SDL2) ·
`[ci]` verifiable through GitHub Actions · `[blocked: save]` needs a
compatible save · `[blocked: visual]` needs GL evidence ·
`[blocked: device]` needs real hardware or another game's ROM ·
`[blocked: token]` needs a GitHub API token.

## Plan header

- Plan: **the eight-milestone port plan** — opened 2026-12-08; the
  repeating-cycle model ended with cycle 2 (tag `milestones/cycle-2`);
  cycle 3 was replaced by this plan the day it opened, before any work
  landed
- Work branch: **`dev`** @ `7d055f9` (the M8 follow-through, GL pass head)
- Target: the first release carrying the port plan's waves and the Android
  build — gated on the fork's relay deployment since cycle 2's M2
- Owner of the plan: rakmahefa

## Evidence log (the port plan)

| Milestone | Evidence | Value / link | Date |
|---|---|---|---|
| M1 (plan opened) | first-push green on the plan-open head, all three workflows | Checks #27, Matrix #23, macOS #5 on `f909328` | 2026-12-08 |
| M1 (closed) | the port map written and the first port shipped, all six marks; first-push green | Checks #29, Matrix #25 on `ab0d858` (macOS #7 left queued: no runner takes it, the owner skipped it for now); the harness: on 5.05 ns / off 1.74 ns per wrap call, once per boot; Checks 66 s against its 57–79 s band — the ten new tests within noise, the harness +0.2 s local (`make test` 16.0 s → 16.2 s) | 2026-12-08 |
| M2 (closed) | the convenience wave: three ports shipped with all six marks, four re-classed with dated reasons (docs/PORTS.md); first-push green | Checks #31 (44 s), Matrix #27 (146 s) on `1b53990` (macOS #9 queued: no runner, skipped as before); the harness (tests/convenience): skip text on 33.4 ns / off 2.1 ns per frame-wrapped call, gathering spots 0.4 ns on, canvass grace 2.3 ns on — every port inside M1's S-class band; `make test` 66 tests green, 16.4 s | 2026-12-08 |
| M3 (closed) | the data wave: three ports shipped with all six marks (battle multipliers — the arbitration port —, zoom indoors, billboard quads), six re-classed with the blockers the dive found (docs/PORTS.md); the cheats-layer arbitration recorded (one entry point, the cheats mailbox; the old Experience row retired into it); one fix-up push, named: the first push's ownership check had no rule for the wave's new paths (checks #33 / Matrix #29 red, both the same root cause) | Checks #34 (95 s), Matrix #30 (150 s) on `58130f8` (macOS #12 queued: no runner, skipped as before); the harness (tests/datawave): battle multipliers damage 12.0 ns on / 6.9 ns off per hit, rewards 52.7 ns once per battle, odds 2.4 ns per roll, zoom indoors 1.8 ns on / 2.3 ns off per flight, billboard node 2.1 ns / shape 2.0 ns per command — the option ports inside the S band, the M-class port's costs all per-battle or per-hit; `make test` 68 tests green, 16.7 s | 2026-12-08 |
| M4 (closed) | the camera wave: camera zoom shipped with all six marks — the M-class port on this fork's own three seams (the dolly and the near plane at the projection builder's call, whose only caller is the apply; the restore at the apply's end; the fog resample at the per-frame fog call, gated on the lighting recompute; the wheel and the right stick as the controls, the scene gates, the eased distance) — camera rotation re-classed on the clamp branches (the setter 0x0202e6a8 named by their own jump target, the unblock recorded), analog movement struck as already covered (walk_any_direction's stylus walk, session-safe); the golden capture blocked with its named unblock (no ROM here, the standing gate), the corpus case camera_zoom_closed declared; one fix-up push, named: the first push tracked the launcher preview's workspace file (ownership's red, both workflows the same root cause) | Checks #37 (41 s), Matrix #33 (172 s), macOS #15 (336 s — the first macOS run the plan actually got: both architectures green, arm64 and x86_64) on `9509849`; the harness (tests/camerawave): near wrap 2.1 ns off / 172.4 ns on per camera build (the scene gates ~20 bus reads, the dolly and the near plane, the apply's restore in the pass — the harness's bounds-checked window, the real bus is a direct array), apply wrap 2.2 ns, fog wrap 2.1 ns off / 522.8 ns on once per frame, and at the untouched distance 1000 the three wraps read and write nothing; `make test` 70 tests green, 16.9 s | 2026-12-08 |
| M5 (closed) | the speed wave: fast forward's cap shipped with all six marks (x2/x3/x4 in 3D scenes, the scene sampled at the VBlank on the guest's own thread, no limit the default = the old pacing exactly; with it the carried M4.3 "faster battles" row closes: a cap holds through a battle's turns) and the 60 FPS mode, Accurate, shipped with all six marks — the VBlank handler's count doubled (ctx+0x3C8) so the main loop's wait for the second VBlank is gone and it draws 60 at its own speed (the fork's frame-locked guest clock makes their whole runner half - overclock, card, scheduler - unnecessary, the wave's own finding), and the battle slow motion's float-to-int answered at its one call (the return to ov000 02160A10, region-stable); the Fast mode (their renderer's interpolation), the sound catchup (this fork's lockstep answers it by construction) and the 2D window's half-rate (mid-function branches) struck with dated reasons (docs/PORTS.md's M5 record); the wave also carries the M4 follow-up the dive named: the fog gate's EU margin widened 0x514→0x52C (the tree's first main-module caller-range gate); one red first push, not the code's: Checks #39's safe-saves harness measured the atomic save at 24.97 ms against its 20 ms bound on a slow runner disk — the re-run of the same commit went green, no fix-up push needed | Checks #39 (66 s, green on the re-run after the runner-disk flake), Matrix #35 (142 s) on `3fc4005` (macOS #17 cancelled: no runner online, skipped by the owner's call, as M1-M3 were); the harness (tests/speedwave): the pace wrap 2.1 ns off (nothing read at all with no cap set) / 17.9 ns on per VBlank (the scene sampled), the 60 FPS VBlank wrap 2.1 / 10.3 ns, the float-to-int wrap 2.2 ns both ways - the hottest wrap in the tree, one compare; with both options off the three wraps read and write nothing (the 1x identity, the corpus cases ff_speed_closed and fps60_closed declared); `make test` 72 tests green, 17.0 s | 2026-12-08 |
| M6 (closed) | the display and language wave: three ports shipped with all six marks, each arbitrated against this fork's own mechanisms (the wave's question answered per port — add, don't fork) — the exact battle-HUD read (the 2nd-screen overlay's data half: the game's own panel records, ctrl+14176, read once per presented frame at G3_SwapBuffers on the guest's own thread and published double-buffered for hud_update, which prefers them to its picture analysis while valid and falls back on any bad pointer; the layout half struck as already covered by the fork's own layouts), UI size (the 3D message and choice windows at a fixed size about the centre: wraps on the two callees where their hooks sit mid-function at the call sites — func_02066cf0 and func_0205c96c, the four choice callers matching their toml one for one — the game's own GX push/scale/pop, the sharpness floor 1/render_scale, the choice touch mapped back at the fork's own feed; the 2D half struck against HD text and the layouts' window question), and the language hot-switch (this fork owns the firmware, so the boot code's mirror 0x027FFCE4 is the write and the game's own refresh before every text load carries it — no hook at all, their OS_GetOwnerInfo override unneeded; the session text reloaded through the game's own loader func_020e5114, called by address from the swap wrap at a pass boundary — the vanish mod's dispatch_call pattern, the first port to use it; the camp menu, the actions' names and the title reload re-classed with named unblocks, JP struck with their own rule); the strike record final (mouse menus, touch buttons, virtual stylus: M7's input layer; the netplay relay: this fork's own; all dated 2026-12-09) and the M5 Fast-mode row's re-decision taken (struck for good); no `?` cell left in the matrix — every M6 cell supported and named to its code path | Checks #44 (43 s), Matrix #40 (162 s) on `b4491b3`, first push green (no fix-up push); macOS #22 cancelled by the close push's own concurrency group while its arm64 job still waited for a runner — the x86_64 job had already run green (the runtime with the M6 frontend edits compiled, the recompiler semantic tests ran) — and the close push's own macOS #23 then ran green on both architectures, so the branch head is green on all three platforms; the harness (tests/displaywave): the exact read 2.2 ns off / 88.5 ns on per swap in battle (~40 bus reads, the panel chain — cheaper than the pixel scan it replaces), the UI size window wrap 4.5 / 98.8 ns, the choice wrap 7.7 / 112.3 ns (the flags read, the touch state published, the eight GX writes), the language swap wrap 2.1 / 2.2 ns (a switch reloads once, at a pass boundary); with the options off the wraps read and write nothing (the identity, the corpus cases battle_hud_exact_closed, ui_size_closed and language_hot_switch_closed declared); `make test` 67 tests green, 17.3 s | 2026-12-09 |
| M7 (closed) | the Android platform: the payload builds for aarch64 with the NDK's clang (`make android` — libdqix.so, SDL_main the same entry the desktop has; `make android-sdl2` — SDL2 for arm64 from its pinned source), the one platform gap closed by the fork's own aarch64 switch (runtime/coro.h + runtime/coro_aarch64.c, the one definition — bionic has no makecontext), proven under qemu by tests/coro before any device; the Gradle launcher APK (android/, after DQ9Recompiled's project, the MIT attribution kept), the touch through the existing input layer (SDL2 delivers the touch as the mouse, the game's own layer feeds the stylus — no separate control path), and the APK joining the product archives (package.py's third per-platform archive; no ROM and no game code in any of it — the player's own ROM build stages into jniLibs); the Enhanced-3D-on-Android-GPU pass and the hardware end-to-end blocked with their named unblocks (an Adreno 6xx / Mali-G7x device, GLES 3.1+; the runners have no GPU and no KVM — docs/REVIEW.md's M7 rows); the linked-console session struck on Android this pass (bionic below 26 has no shm_open and a phone is one console anyway — the relay never used the air, the cheats mailboxes stay anonymous and private by construction); five fix-up pushes, named: the x19 entry load the qemu proof caught, the marks test's session guard, bionic's shm_open, bionic's timespec_get below 29 (TIME_UTC is defined on every level — the guard is the platform, and bionic's own headers name clock_gettime as the answer, the clock every other ms_now already uses) with the coro asm's duplicate-symbol move to its one definition — the whole runtime pre-verified locally against the NDK's API-24 bionic first: 109 objects, then every undefined symbol classified (328: bionic, SDL2 or the game's own generated code — none missing), and the adaptive icon's API-26 gate (the same nine-pointed star rasterised for 24/25; the same push repairing the ownership doc a stale --write had left — three workflows' red, the one root cause, caught by the check as it is there to) | Checks #52 (54 s), Matrix #48 (122 s), macOS #30 (59 s), Android #6 (116 s — every step green, the first full pass: SDL2 from source, the switch run under qemu, the runtime cross-compiled, the payload linked, the APK assembled and uploaded, 3.8 MB) on `b6968e9`; the platform's cost (tests/coro, docs/PERF.md's M7 record): the host ucontext pair 754.6 ns, the naked aarch64 switch structurally cheaper (ten store-pairs, ten load-pairs, two branches, no frame, no signal mask — its number is the device's to take) | 2026-12-09 |
| M7 (sixth fix-up, after the close) | the owner's first device install caught the template APK dying inside its own load — dlopen could not locate `g_recomp_func_count`, the first in relocation order of the fixed surface the runtime imports from the generated code; the empty game surface rides in CI's payload now (runtime/stub_game.c: the tables empty, the counts zero, every chain advance an empty landing) and the payload link turned strict (`--no-undefined`, the surface asserted defined), so an unloadable payload fails CI at link time, never a phone again; pre-verified locally against the host first | Checks #54 (91 s), Matrix #50 (151 s), macOS #32 (86 s), Android #8 (221 s) green on `888ec49` — the record this row closes, the session having been cut off before it was written | 2026-12-09 |
| M8 (the launcher, open — the release is the owner's) | the launcher + payload system on Android, one APK the whole product: LauncherActivity the app's own first screen (choose the ROM — the system picker, .nds or a zip with one inside; choose the workspace folder — the app's own dirs per volume plus internal, persisted; prepare; play; export the source), the on-device prepare the payload's own extractor (runtime/rom_extract.c, the C port of tools/extract_rom.py with check-rom.py's header check, held byte-identical to the Python by tests/packaging/test_rom_extract.py on a synthetic ROM — never a real one; the JNI seam runtime/android_launcher.c, Android-only), the game running through the interpreter with its own timing (runtime/interp.c: the per-instruction estimate into the same counters the generated code feeds, the budget handed over between instructions — tests/interp pins the exact totals; without it the all-interpreted game waits on its first VBlank forever; the semantics suite's interp harness rides it every push), the source riding in the APK (make android-source: git archive under `source/`, the launcher's Export writes the workspace's `source/` — the two-download contract, one download), and Android in the RecompLauncher zips (make-release.py --apk: the APK built at the tag, ANDROID.txt, recomplauncher.json — tests/packaging/test_android_launcher.py holds the shape); the interpreter's speed and the launcher's hardware pass blocked with their named unblocks (the device's own numbers — docs/REVIEW.md's M8 rows), the desktop's golden-capture re-run recorded beside them (the six anti-piracy functions ride the timing now, a more faithful estimate); one fix-up push, named: the source asset's own folder (make android-source assumed the assets dir existed; git archive -o will not make one — the android job's red step, its message naming the miss) | Checks #56 (66 s), Matrix #53 (193 s), macOS #34 (58 s), Android #10 (136 s — every step green: the runtime with the extractor and the JNI surface cross-compiled, the strict payload link, the source asset, 671 entries, the launcher APK assembled, 14.8 MB with the source in it) on `5726e4e`; `make test` 91 tests green, 21.6 s | 2026-12-09 |
| M8 (follow-through, after the record — the phone's own console) | the owner's first Play crashed with nothing to read, and that was the design's own hole, not the device's alone: Android drops the native stdout and stderr into /dev/null and SDL2 routes nothing to logcat (the M7 note in exe_main.c saying it did is wrong, corrected in the wave), so every rt_log and rt_fatal line the runtime ever printed on a phone died in silence — the run writes its own log now: last-run.log in the workspace (runtime/android_log.c: the standard streams dup2'd into it, unbuffered, so a crash keeps its tail; the header names the version and the date), the crash's own line before the system's tombstone (SIGSEGV and its kin: the signal, the fault address, pc/lr/sp on arm64), a kept last-run-crash.log (a run without a clean end survives the re-run that follows — the last log means the last crash), SIGPIPE ignored outright (the network gone under a backgrounded game must not kill the relay's sends — a plausible death for the first Play, one the log will name if it is the one), and a logcat mirror (adb logcat -s dqix) for the live path; the launcher keeps its own launcher.log beside it (every step the screen takes, a Java crash's stack included — the uncaught handler writes before re-throwing), and Export-the-log sends it all as one text file wherever the player wants it (the system's save-as picker: the device's own line first, both logs, the kept crash, the newest reports/ folder); profiling rides the same line — every ten seconds the fps, where the frame's milliseconds go (game, 2d, gl, present — the PerfRec ring the bug reports already ship) and the interpreter's own pace (g_interp_steps), the numbers that say whether this phone runs the template's all-interpreted game full speed or wants the player's own ROM build; the workspace the launcher chose is handed to the game itself at Play (DQIXActivity passes it as the one SDL argument, exe_main.c chdirs to it, the saved prefs the cold-start fallback) — before, a removable card or the internal one would have shown the app's empty-folder message at Play; the device log's behaviour proven on a host harness (the x86_64 crash path is glibc's own, the logic identical: the file appears, the crash line lands, the clean end is written, the re-run keeps the crash), and the whole template rebuilt on the host and soaked through the owner's own EU dump (the private roms repo, never this one: the extractor names the game, 35 overlays, then 3600 clean frames headless and 1200 through the SDL frontend's dummy drivers — the all-interpreted boot runs clean, so the phone's own crash is an Android-specific one the exported log will name); the surface held by tests/packaging/test_android_launcher.py (seven new tests); two fix-up pushes, both named, both the APK's own javac catch: a literal newline inside a string in LauncherActivity's appendFile (unclosed literal — the packaging suite reads source text, not Java, so it never saw it; the quote-parity scan now guards the file; the first attempt's red was Maven Central's own 429s on the runner, named in its log), and the export's version line asking getPackageInfo without catching its checked NameNotFoundException (caught on its own line, 'unknown' the worst case) — both activities javac-checked against a minimal stub of the API they use before every push since | Checks #60 (72 s), Matrix #57 (190 s), macOS #38, Android #14 (149 s — every step green) on `2bc5213`; macOS #38's own tail named: the x86_64 job green on the first attempt (60 s), the arm64 job cancelled twice with no newer push on dev — a runner that never booted a step, the second provably so (the job record carries none: six minutes into the first attempt, fifteen into the second; GitHub's own macOS pool, not the code — the same runtime green on both architectures at macOS #36 on the wave's first push, and the two fix-ups since touch only the Android Java the macOS job never builds) — green on the third attempt (39 s); `make test` 97 tests green, 21.7 s | 2026-12-09 |
| M8 (follow-through, the GL pass — the log read, the request answered) | the owner's second device run exported its own log and the log named the crash: the launcher flow itself worked on the POCO F1 (Android 14 — the ROM picked and copied through the system picker, 35 overlays extracted in four seconds, the game started at Play), and the death was one line, `SDL_CreateWindow failed: Could not initialize OpenGL / GLES library` — a request error, not a device one: try_gl asked desktop SDL for a 3.3 core context, Android's one library set is GLES, and SDL puts SDL_WINDOW_OPENGL on every window there (SDL_video.c's DefaultGraphicsBackends — the backend is EGL), so the desktop profile poisoned the software fallback's window too, and the fatal exit(1) tore its own atexit chain into the SIGSEGV the log showed after the summary. Three changes, none in the renderer's own drawing: the request (frontend_sdl.c asks an ES 3.2 context on Android — the version carrying the indexed per-draw-buffer state the DS's translucency rules use on the second output, glColorMaski/glEnablei/glDisablei being ES 3.2 on the Khronos refpages and always there on the desktop's 3.3 core), the translation (runtime/glsl_es.c, one pure function applied at compile() on Android only: GLSL 330 → ES 300 is the version line, the default precision ES requires — highp float, int and the three sampler types, the fog reads 24-bit depth out of a colour and a lowp sampler would eat it — and noperspective, which ES has not; only the edge weights' barycentrics used it, and they go perspective-correct, the same falloff to zero at each edge distributed slightly differently along a perspective view), and the clean death (fatal_start: the message, the device log's end marker, `_exit` — the desktop keeps the exit(1) it always had). The desktop-only symbols (the indexed three, and glBindFragDataLocation, which never runs — the shaders bind their outputs with layout(location)) load as optional, gl_render_init refuses an ES context without the indexed three by name, and the software fallback's window works again (its library load healed by the ES profile): every Android plays — Classic below ES 3.2, Enhanced on it, the Adreno 630 a 3.2. The pass held by tests/packaging/test_gles_pass.py (six tests): all eleven of gl_render.c's own shaders through the real function (tests/gles_pass/driver.c, stdin to stdout), asserted by shape and compiled as ES 300 by glslangValidator — glslang-tools now in the checks job, the pass written against a compiler on every push, not blind; the whole runtime cross-compiled for aarch64 locally first (82 objects, the NDK r27c recipe the android job runs), the strict payload link clean, both host templates rebuilt and soaked through the owner's own EU dump with the changes in (3600 clean frames headless, 1200 through the SDL frontend's dummy drivers), the ownership map carrying the three new files as fork (572 tracked paths), PORTS.md's M8 record and REVIEW.md's M8 rows and android/README.md carrying the story | Checks #62 (65 s, glslangValidator riding in the checks job now), Matrix #59 (198 s), macOS #40 (53 s x86_64 / 43 s arm64, both first-attempt green), Android #16 (141 s) green on `7d055f9`, first push; `make test` 103 tests green, 21.9 s | 2026-12-09 |
