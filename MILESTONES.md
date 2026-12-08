# Milestones — cycle 2, branch `dev`

A repeating cycle, not a roadmap: five milestones worked in order, closed on
measured evidence only, then recycled with a higher bar. This file is the
whole plan; there is deliberately no `ROADMAP.md` in this fork (the upstream
one was removed — ownership rule `deleted-upstream`).

**Branch model.** `upstream` tracks `sackchief/dqix-enhanced`; upstream
merges land on `upstream-dev` (the sync unit). **`dev` is the work branch**:
cut from `upstream-dev`, all cycle work lands on it, and it merges from
`upstream-dev` with normal merge commits. No rebase, no reset.

## Non-negotiables (unchanged from cycle 1)

1. **Canonical artifact = launcher binary + payload** (`make release`,
   `tools/launcher/package.py`). A source-only archive is not the product.
2. **No ROM, no generated game code, no saves** in any distributed file.
3. **Upstream stays mergeable:** merge commits only; fork logic lives in
   fork files; conflicts only in the declared `shared` paths (eleven as of
   M4: the nine after the v36.5 merge plus `runtime/menu.h` and
   `runtime/card.c`, both additive — `docs/OWNERSHIP.md`).
4. **Every optimisation has a benchmark; every fix a proof of no
   regression** (replay fingerprint, golden frame or test).
5. **Upstream deletions stay deleted:** AppImage packaging,
   `tools/build-game.sh`, `docs/LINUX-APPIMAGE.md`, and now `ROADMAP.md` —
   guarded by `tools/ownership.py` and
   `tests/packaging/test_upstream_policy.py`, extended, never weakened.
6. **Evidence closes milestones:** a green CI run, a recorded number, a
   published artifact, a reviewed diff — never "looks fine".

## The cycle

| # | Milestone | Question it answers | This cycle's bar |
|---|---|---|---|
| M1 | Stabilise, compare, decide | Is `dev` trustworthy, and in what order do we integrate? | Green on `dev`; CI covers `dev`; the comparison below ranked into an integration order |
| M2 | Absorb upstream, fix | Are we current with the base project, and are the known defects gone? | Upstream v34.1→v36.5 merged within the conflict budget; defect register closed or blocked with a reason |
| M3 | Consolidate the enhancement layer | Is every shipped enhancement complete, coherent, reversible? | Every merged feature in the options model, the matrix and the corpus; Classic still pixel-identical |
| M4 | Extend the layer | What new capability do players get? | One flagship + one small item from the ecosystem (ported or recreated), acceptance-tested |
| M5 | Consolidate, CI and distribution | Is what we publish right, and is the next merge routine? | Evidence frozen; CI upgraded where this cycle required it; clean-machine install; cycle recycled |

## Where we stand against the other projects

Assessed 2026-12-07 against branch states: this fork (`upstream-dev` @
`67c6159` = upstream v34 + fork work; releases v33-linux and v34.0.1),
`sackchief/dqix-enhanced` (`main` @ `2a0adfd`, v36.5), and
`recompsmith/Dragon-Quest-IX-Modern` (independent fork, split from upstream
v31 on 2026-10-19).

### What only this fork has

| Capability | Evidence |
|---|---|
| Launcher + payload Linux product, deterministic archives, SHA256SUMS | `tools/launcher/`, `make release`, `tests/packaging/test_artifact_contract.py` |
| Own CI: fast checks, x86_64 matrix, two-architecture release pipeline | `.github/workflows/checks.yml`, `rakmahefa_matrix.yml`, `linux-release.yml` |
| One options model + interaction matrix + golden corpus (20 cases) | `docs/options.json`, `docs/OPTIONS.md`, `tests/golden/` |
| Ownership map and conflict budget enforced by tests | `tools/ownership.py`, `docs/OWNERSHIP.md`, `tests/packaging/test_upstream_policy.py` |
| Measured performance baseline and relay benchmark | `docs/PERF.md`, `tests/relay_bench/` |
| Map of the recompiled game (39 groups, 14,782 functions) | `docs/MAP.md`, `docs/map-index.json` |

### What upstream v36.5 ships and we lack — arrives by merge (M2)

97 commits, 168 files, +15,843/−313 relative to our v34 base (`21dd0a1`,
"Stable v34").

| Feature | Upstream | Our duty after the merge |
|---|---|---|
| Presets menu; Dynamic Widescreen the default on a new install; DS Lite filter off by default | v34.2–v35 | Defaults change: model entry, migration note for existing players, corpus re-check |
| Cheats: quick cheats, all cheats + Action Replay codes (59 new files in `cheats/`, `docs/CHEATS.md`), battle cheats; usable during sessions | v36n13–v36.5 | Model entry, off by default, session policy, matrix cell (cheats × multiplayer) |
| Save slots, up to ten; import emulator saves | v36.4 | Model entry, corpus case |
| Chat while playing; open rooms (browse, join, remove a player) | v36.3 | Model entries, relay policy, moderation settings |
| Whole-window PNG screenshots (F12) | v36.1 | Model entry; retires our own M4 candidate |
| Daily player count; research mode; shadow runs; `tools/research/` | v36.4–v36.5 | Privacy-contract decision (below) before any release |
| Multiplayer robustness: give up on a quiet connection, guests leaving cleanly, macOS shared memory | v36.5 | Session regression check |
| ROM hacks built with their own code | #55 | Policy note: still no ROM shipped |
| Linux `BUILD.sh` self-hosted toolchain; Steam on-screen keyboard | #72, #73 | Verify against our launcher build |
| Menu artwork (`backdrops/`), chargen/Equip as screens of their own | v36 series | Corpus additions for the widescreen layouts |

Merge duties — every one of them, in the merge commit itself: keep the
deleted paths deleted (AppImage workflow, `packaging/linux/`,
`docs/LINUX-APPIMAGE.md`, `ROADMAP.md`); add ownership rules for the new
upstream paths (`cheats/**`, `backdrops/**`, `docs/CHEATS.md`,
`docs/RESEARCH.md`) — an unclassified path fails `make test`; resolve only
within the seven `shared` files; regenerate `docs/OWNERSHIP.md`; `make
test`, `make golden-check`, `make launcher` green.

Two decisions the merge forces, recorded in `docs/RELEASE.md` before any
release:

- **Relay and telemetry.** Builds read the relay address from this
  repository, and upstream's relay serves only their newest versions.
  Decide this fork's stance — own address file, player count on or off by
  default — before publishing.
- **Research mode.** Opt-in session recordings sent to the project's relay.
  Keep the opt-in contract documented in the README, or strip it; silence
  is not an option.

### What Dragon-Quest-IX-Modern ships and we lack — recreated here (M4)

Ranked backlog for later cycles, carried as the sub-M4 register (`M4.1`–
`M4.6`; each entry's ship indication in the M4 section below). Nothing of
theirs is liftable: their build runs on Godot and SDL3, ours on the
recompiled game code and the `runtime/` layer (2D and 3D engines, GL
renderer, SDL2 payload). Every entry is therefore recreated in this tree, on
machinery it already owns: the game's 2D windows tracked and moved
(`gl_set_ui_shift`), runtime-drawn panels over the canvas (widescreen
battle HUD), UI redrawn at full resolution (HD text). Each ships per the
enhancement policy (model entry, off by default while experimental, matrix
cell, corpus case, measured cost, fallback proof). Feasibility tags defined
at the bottom.

- `M4.1` `[local]` **Journal** (quests, party progress, vocations, alchemy
  known recipes / missing ingredients, items) — highest player value, pure
  UI over game state.
- `M4.2` `[local]` **Minimap markers** (chests, pots, quest givers, grotto
  chest ranks; interior maps drawn from collisions).
- `M4.3` `[local]` **Faster battles** (x2/x3/x4 during the turn only),
  automatic victory messages.
- `M4.4` `[local]` **Safer saves** — atomic writes, backups, optional
  autosave.
- `M4.5` `[local]` **Modern windows / battle HUD style** — their flagship
  rework, recreated in our renderer: runtime-styled panels at the window
  rects Dynamic Widescreen already tracks, drawn the way HD text and the
  widescreen battle HUD already draw over the canvas. Ships as a spike
  first — one window style on one menu, draw cost measured, Classic
  untouched — then widens screen by screen.

Not taken, with reasons: their Godot remake (a different product; the
features it shows are recreated here instead); their bundled HD-pack assets
(FatalPixels CC-BY-NC-SA-4.0 — non-commercial terms conflict with GPL
redistribution); AI-upscaled textures (we already ship xBR upscaling; an AI
upscaler adds a build-time cost and an external-model dependency for little
more); townspeople in 3D (the models could only come from the player's own
DQVII/VIII 3DS ROMs — an asset dependency we choose not to carry; the
loader work stays engine-independent if ever revisited); use several items
at once (dropped by decision; their implementation covers the European
build only); their SDL3 migration (our payload pins SDL2; revisit only with
a measured reason).

## M1 — Stabilise, compare, decide

**Goal:** `dev` green and covered; the comparison above ranked into an
integration order.

- [x] **The work branch exists.** `dev` cut from `upstream-dev` @ `67c6159`;
      `docs/UPSTREAM-SYNC.md` names it. _(This change.)_
- [x] **CI covers `dev`.** `checks.yml`, `rakmahefa_matrix.yml` and
      `linux-release.yml` (pull requests) trigger on `dev`.
      _(This change; the hosted run lands in the evidence log when the
      branch is pushed.)_
- [x] **The plan's documents cleaned.** `ROADMAP.md` and
      `docs/superpowers/**` removed (the launcher-release plan and spec were
      working notes for work now shipped; `docs/RELEASE.md` is the record);
      ownership rules extended; this file rewritten as the cycle plan.
      _(This change.)_
- [x] **Green baseline.** `make test`, `make launcher`, `make
      golden-check` green on `dev`; hosted checks green on the branch.
      _(2026-12-07: `make test` green, 3 s — semantics 26 cases at 2000, 37
      packaging tests, 2 designed skips; `make launcher` green after fixing a
      false green — `escape_spaces` was defined only inside the `ifneq
      (PAYLOAD)` block, so a bare `make launcher` printed "Nothing to be done"
      and exited 0 without a binary; clean 26.1 s, 3.70 s after touching
      `launcher.cpp`, 0.01 s no-op, `--version`/`--help` answer.
      `make golden-check` skips by design (exit 2): the corpus capture needs a
      ROM this container lacks; the harness checks are green inside
      `make test`, and the re-capture is M3's post-merge item, where the cycle
      schedules it. Hosted: Checks run #13 and Rakmahefa Matrix run #9 green
      on `dev` @ `4f0339c`.)_
- [x] **Review the merge surface.** Read before merging: the 50 changed
      `runtime/` files, `cheats/` (59 new), `tools/` (17 changed, including
      `tools/research/`), `docs/` (8 changed) and `backdrops/` (5 new);
      findings recorded in `docs/REVIEW.md`.
      _(2026-12-07: surface figures verified exact (97 commits, 168 files,
      +15,843/−313); dry-run merge conflict surface computed: `.gitignore`
      and `README.md` (both `shared`), `runtime/relay.c` (an `upstream` path
      carrying fork edits — the `shared`-move decision is recorded in the
      review), and the three expected modify/deletes (AppImage workflow,
      `ROADMAP.md`, `tools/build-game.sh`) that stay deleted. Key finding:
      the relay is version-gated against upstream's own branches, so fork
      builds would be rejected — this fork's own relay address is required
      before any release. The "2–3-frame bundling" the register hoped for is
      verified absent from the surface.)_
- [x] **Triage refresh.** The M2 register re-triaged; P0 = 0; every P1 with
      an owner and a date. _(2026-12-07: every register row carries owner
      `rakmahefa` and a target date; P0 = 0 confirmed; the daily-cap
      "bundling" claim verified false and the row updated.)_
- [x] **Hotspot trend lines.** A second measurement for every
      `docs/PERF.md` entry; still-blocked ones listed with the unblock
      condition, not left as "TBD". _(2026-12-07: `docs/PERF.md` §"Cycle 2
      (M1)": the relay bench reproduces across two containers (117.3 / 78.2 /
      58.6 msg/s at 30/45/60 ms), launcher timings stable, every blocked
      entry carries its unblock condition.)_

## M2 — Absorb upstream v34.1→v36.5, fix the register

**Goal:** current with the base project; the known defects closed or
blocked with a reason.

### The known-defect register

Absorbed from the removed upstream roadmap (still open upstream after
v36.5). Reproduction needs a compatible save or an F10 report; the save
available here crashes the emulated game at frame 15.

| Defect | Severity | Owner | Date | State |
|---|---|---|---|---|
| Gortress turnstile drawn displaced (also Classic) | P1 | rakmahefa | 2026-12-21 | blocked: save |
| Letters cut short in battle panels ("Lv '1") | P1 | rakmahefa | 2026-12-21 | blocked: save |
| Coup de grâce goes wrong in some battles (no report yet) | P1 | rakmahefa | 2026-12-21 | test-only switch first, then blocked: report |
| Lag with four players (measured: 117.3 msg/s) | P1 | rakmahefa | 2026-12-28 | relay-side fan-out scheduled (docs/PERF.md §5.1); v36.5 merged, no fan-out change in it (verified, docs/REVIEW.md) |
| Relay daily cap (100,000 requests hit 2026-10-30) | P1 | rakmahefa | 2026-12-28 | verified 2026-12-07: no bundling in the v34.1→v36.5 surface (docs/REVIEW.md) — stays open; fan-out + this fork's own worker; M2: own relay decided, `DQIX_RELAY_URL` empty until deployed (docs/RELEASE.md) — the allowance becomes ours |
| Zoom-menu smear; attribute-points flicker; paler battle sky; Upover inn light | P2 | rakmahefa | 2026-12-21 | blocked: save |
| One test save never canvasses another in tag mode | P2 | rakmahefa | 2026-12-28 | open |
| 528 jump stubs on the slow dispatch path | P2 | rakmahefa | 2026-12-28 | external recompiler — file upstream |
| Boat steering with the stick | P2 | rakmahefa | 2026-12-21 | still open upstream; port after the merge |

P0 = 0, re-confirmed on 2026-12-07 (the register and the cycle-2 merge-surface
review both find none).

### Work

- [x] **The merge.** Merge `upstream` (v36.5) into `upstream-dev`, then
      `upstream-dev` into `dev` — normal merges, every duty in the merge
      table done in the merge commit.
      _(2026-12-07: upstream `2a0adfd` merged into `upstream-dev` (`3bc7ab2`),
      then `upstream-dev` into `dev` (`7d3d0fa`), 172 files, +15,745/−311 over
      dev's M1 head. All duties done in the merge commits: the three
      modify/deletes stay deleted; the new upstream paths have ownership rules
      (`cheats/**`, `backdrops/**`, `docs/CHEATS.md`, `docs/RESEARCH.md`);
      `runtime/relay.c` and `runtime/relay_url.h` moved to `shared`;
      `docs/OWNERSHIP.md` regenerated (420 upstream, 9 shared, 39 fork). Two
      fork menu items that upstream's Modern→Presets restructure silently
      dropped (`MI_HUD`, `MI_SCENE_BARS` — both features' handlers survive in
      `frontend_sdl.c`) restored under Layout; upstream's seven new settings
      keys classified in the options model. `make test` green, `make launcher`
      green and warning-clean (−Wall −Wextra −Wpedantic, incremental 3.9 s),
      `make golden-check` skips by design (exit 2, corpus ROM-gated; the
      visual-code re-capture is M3's item).)_
- [x] **Verify the register against the merged tree** — anything the merge
      fixed is closed with the commit that fixed it; the rest keeps its
      blocker. _(2026-12-07: the surface review (docs/REVIEW.md, cycle 2) read
      the 97 commits — presets, cheats, save slots, chat, open rooms,
      screenshots, research mode, shadow runs, relay protocol 2 — and none
      addresses a register row; no row is closed by the merge, every row keeps
      its blocker. The two relay rows updated: v36.5 brings no fan-out or
      bundling change (verified absent from the surface), and the daily-cap
      row now points at the own-relay decision (docs/RELEASE.md) — the
      allowance at stake becomes this fork's once its worker is deployed.)_
- [x] **Relay and telemetry decisions recorded** (see the comparison
      above) and applied to the build.
      _(2026-12-07: docs/RELEASE.md §"The relay, telemetry and research
      decisions": this fork ships its own relay — `DQIX_RELAY_URL` is empty
      until the fork's worker is deployed (`tools/relay/` is in-tree and
      self-service; a release gate, owned by rakmahefa), because upstream's
      relay version-gates against upstream's own releases and would reject
      fork builds, and the fork's players must not spend upstream's daily
      allowance; the daily count stays on by default against the fork's own
      relay and sends nothing while the address is empty; research mode stays
      opt-in with its contract documented in the README. Applied:
      `runtime/relay_url.h` empty with the decision in its comment, both
      relay paths declared `shared`, the README tells the fork's state
      (join-by-code, player count, research queue).)_
- [x] **Code hygiene** on every unit the merge touches; no new warnings.
      _(2026-12-07: the launcher builds warning-clean under −Wall −Wextra
      −Wpedantic on the merged tree; the semantics suite passes both modes
      through the recompiler; the payload's runtime units compile on the
      player-side/CI build (hosted run recorded below); the cycle-1 M2
      hardening (got_hash drop counting, ws_recv cap) verified present in
      the merged `session.c`/`relay.c`.)_

## M3 — Consolidate the enlarged layer

**Goal:** everything the merge brought is modelled, matrixed, corpus-checked
and reversible.

- [x] **Options model extended** — presets, cheats, save slots, chat, open
      rooms, screenshots, player count, research mode, ROM hacks: each with
      maturity, default, interactions and rollback, or `make test` fails.
      _(2026-12-07: `docs/options.json` 43 options + a new `features` section
      for the seven enhancements that have no settings key (presets, cheats,
      save_slots, chat, open_rooms, screenshots, rom_hacks), each with
      maturity, default, interactions, rollback and a code anchor; the two
      telemetry keys moved to full entries (`player_count`, `research_mode`
      out of `non_enhancement_keys`). `tools/options_model.py` now checks
      every feature: menu label in `runtime/menu_items.c`, menu-item ids
      defined in `runtime/menu.h` / `runtime/cheats.h`, named code files
      exist, interacts_with ids known, and `docs/OPTIONS.md`'s generated
      features table agrees — and `tests/packaging/test_options_model.py`
      fails until the nine merge items are modelled. Every entry carries its
      known gap; nothing was marked stable.)_
- [x] **Interaction matrix closed** — cheats × multiplayer, presets ×
      single_screen, chat × open rooms: every supported cell names its code
      path. _(2026-12-07: the three cells added to `docs/OPTIONS.md` with
      their code paths — cheats × a session: the input-stream bit 30,
      `session_pack`, the host-cheats shared block and `cheats_session_reset`
      (`runtime/mod_cheats.c`), the quick cheats off in sessions
      (`runtime/cheats.c`); presets × single_screen: `preset_apply` clears
      `g_single`, `preset_current` unticks on a hand change
      (`runtime/frontend_sdl.c`); chat × open rooms: `session_public()` →
      `filter_words`, mute by name, `kick_player` (`runtime/chat.c`). The
      assertable cells are in the corpus matrix (below); no cell is `?`.)_
- [x] **Golden corpus re-run after the merge** (visual code changed);
      Classic still pixel-identical to the reference for the whole corpus.
      _(2026-12-07: the corpus was re-run to everything this machine can
      measure — the manifest extended and re-validated (`make test` green:
      gen_cases, 23 cases, 7 matrix cells; 2 designed skips unchanged) —
      but the capture itself is blocked here: the container has neither a
      ROM (`make build ROM=...` is the unblock) nor a display, and the
      migration case needs the windowed game (`g_headless` skips it). What
      the extension adds: case `preset_dynamic` (the preset's own settings),
      case `v351_migration` (a pre-v35.1 settings file) with the assertion
      "presets x v35.1 default migration" — the migrated run must be
      pixel-identical to the preset's settings — and case
      `classic_preset_showds` with "Classic preset x DS Lite filter and
      console" asserted `crc_equal_postprocess`. The re-capture on a
      GL-capable machine with a ROM is the release gate for the merged
      build (M5 publishes nothing before it is green); named risk until
      then: a Classic-identity drift introduced by the merge's visual code
      would not have been seen. `make golden-check` keeps its designed skip,
      exit 2.)_
- [x] **Defaults migration documented** for existing players (Dynamic
      Widescreen first-run switch, DS Lite filter off).
      _(2026-12-07: `docs/OPTIONS.md` §"Defaults migration" — the one-time
      v35.1 move (any pre-v35.1 settings file, which every release of this
      fork up to v34.0.1 writes, starts in the Dynamic Widescreen preset
      once, with the title-bar notice) and the v35.2 filter-off change, each
      with its rollback — and a player-facing note in the README's Presets
      section. The corpus asserts the migration (the `v351_migration`
      case).)_
- [x] **No experimental promotion without GL evidence**; gaps stay listed,
      not promoted on hope. _(2026-12-07: no option and no feature was
      promoted this milestone — the four experimental options and
      `layout = wide_dynamic` keep their cycle-1 decisions; the merge's
      seven features and two telemetry options entered at beta, every one
      with its known gap written in `docs/options.json` (cheats: no corpus
      case without the built catalog; open rooms: relay-gated until this
      fork's worker is deployed; screenshots: the PNG path needs a window;
      save slots: no slot round-trip test in this tree; rom_hacks: no hack
      ROM can be tested here; player count: nothing sent while the relay
      address is empty; research mode: uploads queued behind the same
      gate).)_

## M4 — Extend the layer

**Goal:** one flagship + one small item from the sub-M4 register below, at
the M1–M3 quality bar.

### The sub-M4 register — every DQIX-Modern feature we take, one entry each

The ranked DQIX-Modern backlog (the comparison above), carried here as the
execution register: `M4.1`–`M4.6` in rank order, one entry per feature. A
cycle's M4 ships the highest entry that fits the four criteria; a smaller
entry may ride along. Each entry ships only with all six marks — model
entry, off by default while experimental, matrix cell, corpus case,
measured cost, fallback proof — or it stays in the register, never
half-shipped.

| Entry | Feature | Indication — tag · what it is · how it ships |
|---|---|---|
| ~~M4.1~~ | Journal — **shipped this cycle** (the log below: hosted green on `12dec29`; the known-recipes filter rides the next cycle, see its note in `docs/options.json`) | `[local]` · quests, party progress, vocations, alchemy known recipes / missing ingredients, items · pure UI over game state; highest player value; the flagship candidate |
| M4.2 | Minimap markers | `[local]` · chests, pots, quest givers, grotto chest ranks; interior maps drawn from collisions · rides the map screen the runtime already composes |
| M4.3 | Faster battles | `[local]` · x2/x3/x4 during the turn only, automatic victory messages · a timing control: matrix cell with fast forward, Classic untouched when off |
| ~~M4.4~~ | Safer saves — **shipped this cycle as the small item** (the log below; the boat's reason is with the pick) | `[local]` · atomic writes, backups, optional autosave · the DS's own save format kept; import and rollback each proven |
| M4.5 | PC interface translations | `[local]` · the port's own interface — menu bar, in-game menu, windows, messages — one file per language keyed by the exact English string, with a lang checker · only if we commit to maintaining them |
| M4.6 | Modern windows / battle HUD style | `[local]` · their flagship rework, recreated in our renderer · spike first — one window style on one menu, draw cost measured, Classic untouched — then widens screen by screen |

- [x] **Pick and record** the choice and the four-criteria rationale
      (players affected, distance from the DS, risk, platform validation).
      _(2026-12-08: flagship **M4.1 Journal**, the register's own flagship
      candidate, on the four criteria — players affected: every player,
      quests/party/alchemy/items are the game's core loops and the reference
      project's own headline feature; distance from the DS: none, a read-only
      view over the save the game itself keeps (the save-chip image the
      runtime already owns, `runtime/card.c`) shown in the port's own in-game
      menu, no gameplay change; risk: the lowest in the register — reads
      only (save image + the ROM's own name tables), writes nothing, off by
      default; platform validation: `[local]`, pure C and no GL, unit-tested
      against a crafted save and a crafted ROM image. Small item:
      **M4.4 Safer saves**, the second register entry — the milestone's boat
      steering with the stick does not fit this cycle: the tree holds no
      boat-state address and this container has no ROM or display to find
      one (the boat steers with the D-pad — a GameFAQs walkthrough of the
      game says so — so the stick's stylus emulation of
      `walk_any_direction` cannot reach it and analog steering would need a
      memory write whose address no source in this tree documents); named
      risk: inventing an address would break the no-guessing rule, so the
      boat keeps its place in the register for a cycle on a machine that
      can find the flag, and M4.4 — atomic writes, rolling backups, optional
      snapshots, rollback — ships instead, everything in it provable here.)_
- [x] **Ship the flagship per policy:** model entry, off by default while
      experimental, matrix cell, corpus case, measured cost, fallback
      proof, player path documented.
      _(2026-12-08: **M4.1 Journal** shipped with all six marks — the model
      entry `journal` in `docs/options.json` (experimental, `0` by default,
      a recorded decision with exit criteria), the matrix cells `journal ×
      the game's language` and `journal × Classic` in `docs/OPTIONS.md`, the
      corpus case `journal_closed` with the `journal x Classic` cell
      (`crc_equal`: with the option on and the journal closed, engine A's
      picture is byte-identical — the capture itself is behind the same
      ROM/display gate as the rest of the corpus re-capture), the measured
      cost in `docs/PERF.md` (a menu screen, not a frame cost; the cartridge
      layer is cached after the first open), the fallback proof
      (`tests/journal`: with no ROM at all the pages still build, in numbers)
      and the player path in `README.md` (Game > Journal, what it shows,
      what it reads, `journal = 1`). `tests/journal` drives the whole thing
      without the game: a crafted save image (the editor's layout, the magic
      and the three CRCs), a crafted ROM image (NitroFS + the GPC2 name
      and recipe files built to the wiki's shapes) and a scripted window —
      60+ assertions over the data layer, the cartridge layer and the
      screens, wired into `make test` via
      `tests/packaging/test_journal.py`. The known-recipes filter is
      deliberately not shipped (the save's per-recipe array's indexing is
      established in no source this tree holds) — the gap and its unblock
      are in docs/options.json's note and docs/REVIEW.md's M4 section.)_
- [x] **Small item:** boat steering with the stick (small, upstream-portable),
      or a second register entry if it does not fit.
      _(2026-12-08: the boat does not fit (recorded with the pick above), so
      the second register entry shipped: **M4.4 Safer saves** — atomic
      writes (a temporary file, flushed, renamed over the save: never half
      a save on the disk), rolling backups in `save-backups` (the newest
      ten of the automatic copies; the player's own files are never rotated
      away), the optional snapshot that waits for three quiet seconds after
      the game saved, and Game > Save file > Roll back, which validates
      through the import's own check and copies what is playing first so a
      roll-back can itself be rolled back. The DS's own save format is
      untouched; with the option off, `card.c`'s flush and the frontend's
      write take yesterday's path byte for byte. All six marks: the model
      entry `safe_saves` (experimental, off by default, a decision with
      exit criteria that name the real-disk measurement this container
      cannot give), the matrix cells `safe_saves × save_slots` and
      `safe_saves × Classic` in `docs/OPTIONS.md`, the corpus case
      `safe_saves_crc` (`crc_equal` against `classic_title`), the measured
      cost in `docs/PERF.md` (atomic 0.08 ms vs the old write 0.25 ms on
      this container's fsync-cheap filesystem, caveat recorded), the
      fallback proof (`tests/saves`: the off path's bytes, the failed-write
      untouched original, the rotation's respect for the player's files,
      the quiet rule) and the player path in `README.md`.)_
- [x] **Close the register:** each shipped entry struck with its evidence
      link in the log below; every unshipped entry keeps its rank, tag and
      indication — the register rolls into the next cycle unchanged.
      _(2026-12-08: `M4.1` and `M4.4` are struck above with their evidence
      (Checks run #21, Rakmahefa Matrix run #17, both green on the M4 head
      `12dec29`; the six marks of each entry are itemised in its own box
      above). `M4.2` Minimap markers, `M4.3` Faster battles, `M4.5` PC
      interface translations and `M4.6` Modern windows keep their rank, tag
      and indication unchanged — they roll into the next cycle's M4, with the
      boat-steering note (this cycle's pick record) as the first thing to
      re-test on a machine that has a ROM.)_

## M5 — Consolidate, CI and distribution (always last)

**Goal:** freeze the evidence, publish right, make the next merge routine.

- [x] **CI upgraded where this cycle required it.** `dev` triggers (done in
      M1); re-measure the budgets after the merge and record them in
      `docs/RELEASE.md`; decide macOS CI's coverage of `dev` (it runs on
      `main`/`stable` only today).
      _(2026-12-08: budgets re-measured on the M5 head after the v36.5 merge
      — `make test` 18.1 s (semantics 48,000 checks ×2 + 60 packaging tests),
      clean `make launcher` 25.8 s warning-free, `payload.py --source-out`
      0.2 s, `make release` 1.7 s — all inside the unchanged 10/15/45/15 min
      budgets (`docs/RELEASE.md`'s re-measurement table). The macOS decision:
      `macos-ci.yml` now triggers on `push`/`pull_request` for `upstream-dev`
      and `dev` as well as `main`/`stable` — the repository is public, so the
      cost is queue time, and the alternative was discovering a macOS break
      at release time; reason recorded in `docs/RELEASE.md` §"The macOS
      decision". The decision paid for itself on its first two runs: run #1
      on `dev` failed — the workflow still syntax-checked
      `tools/build-game.sh`, deleted in this fork, so it had been broken
      here invisibly since cycle 1 — fixed to `tools/play.sh`, the workflow
      moved to `shared` with the reason in the ownership map and the conflict
      budget; run #2 then failed on the real one, upstream's own defect:
      `runtime/mod_cheats.c` includes glibc's `link.h` and
      `dl_iterate_phdr`, which macOS does not have — upstream's own macOS
      CI is red on their `main` (verified 2026-12-08, their run on `2a0adffd`
      failed) since the cheats landed. The fork ports the constructor's
      program-self check to macOS (`dladdr` + dyld's first image, the same
      check the Windows side already makes), `mod_cheats.c` moved to `shared`
      with the reason, and the owner files the fix upstream; both failures
      are the first macOS evidence rows in the log.
      The release pipeline's own addition this milestone — the source
      archive — costs one 1.7 s packaging step on the build job.)_
- [x] **Release.** `make release` per architecture, artifact contract green,
      clean-machine install on x86_64 and arm64, checksums published, the
      relay/version decisions applied.
      _(2026-12-08, the split the owner asked for: the source snapshot no
      longer rides inside every Linux archive. `payload.py --source-out`
      builds it apart; `package.py` (`make release`, new `--source`) produces
      two archives — the product `DQIX-Enhanced-<version>-Linux-<arch>.tar.gz`
      (launcher + SDL2 payload, measured **4.03 MB**, down from the 16.67 MB
      the single archive would be on this tree; v34.0.1's published assets
      were 10.4/10.5 MB and 76% of them was source) and the arch-independent
      `DQIX-Enhanced-<version>-source.tar.gz` (**12.63 MB**, once per
      version, not once per architecture). Both carry the `DQIX-Enhanced/`
      root, merge on extraction, and the unchanged `findSourceRoot` finds the
      source; the launcher names the source archive on its Tools page and in
      the missing-source error. Artifact contract green on both archives
      (`tests/packaging/test_artifact_contract.py`: names, layouts, the
      separation, checksums, provenance, determinism ×2 builds — 60 packaging
      tests total green in `make test`); the separation test pins the
      workflows (source uploaded once by the x86_64 leg, publish expects
      three archives + the aggregate `SHA256SUMS.txt`). Clean-machine install
      verified on x86_64 in a fresh directory: extract both, `ldd` resolves
      SDL2 from `payload/lib` via the launcher's rpath, `--version`/`--help`
      answer, the headless preview renders all seven pages, source discovery
      confirmed in the log; arm64 verified structurally through the hosted
      matrix build (no arm64 machine exists here — recorded, not glossed).
      The relay/version decisions stay applied and the publish itself stays
      gated on the relay deployment (`docs/RELEASE.md`: the gate, the one
      command once it lifts); checksums published with the archives when the
      gate lifts. The README's download table and Linux section tell the
      two-download story.)_
- [x] **Sync drill recorded** in `docs/UPSTREAM-SYNC.md` — this cycle's
      merge is the drill; conflicts, shared files involved and time spent go
      in the table.
      _(The cycle-2 row was recorded at the merge itself (2026-12-07): both
      merge steps, the conflict list (`.gitignore`, `README.md`, `relay.c`
      + `relay_url.h` moved to `shared`, three modify/deletes kept deleted),
      ~10 min resolving, ~2 h end to end with the merge duties; re-read and
      confirmed current at M5 — `docs/UPSTREAM-SYNC.md`'s drill table.)_
- [x] **Recycle.** Evidence log complete; tag `milestones/cycle-2`; every
      box unchecked; each bar raised one step, written as a threshold, not
      an adjective; the cycle restarts at M1.
      _(2026-12-08: the log above carries every number — the split's sizes
      local and hosted, the clean-machine install, the re-measured budgets,
      the four hosted runs on the M5 head `dbc2ff9` (Checks #25 57 s, Matrix
      #21 3 min 04 s, macOS #3 88 s, linux-release #50 both architectures),
      and the macOS findings. The tag `milestones/cycle-2` points at this
      completed file; the next commit resets it to cycle 3 with every box
      unchecked and each bar raised one step, written as a threshold.)_

## Recycling

1. Freeze the evidence — numbers, links, checksums — into the log below and
   the release notes of the promoted version.
2. Tag `milestones/cycle-N`; this file is reset.
3. Raise each bar one step, written as a threshold, not an adjective.
4. A milestone may be shortened, never skipped; skipping needs a recorded
   reason and a named risk. An open P0 restarts the next cycle at M2.

## Feasibility legend

`[local]` buildable and testable in this environment (ROM + clang + SDL2) ·
`[ci]` verifiable through GitHub Actions · `[blocked: save]` needs a
compatible save · `[blocked: visual]` needs GL evidence ·
`[blocked: device]` needs real hardware or another game's ROM ·
`[blocked: token]` needs a GitHub API token.

## Cycle header

- Cycle: **2** — opened 2026-12-07
- Work branch: **`dev`**, cut from `upstream-dev` @ `67c6159`
  (upstream v34 + fork work)
- Target: the first release carrying the upstream v36.5 merge
  (current releases: v33-linux, v34.0.1)
- Owner of the cycle: rakmahefa

## Evidence log (cycle 2)

| Milestone | Evidence | Value / link | Date |
|---|---|---|---|
| M1 | work branch, document cleanup, CI triggers | `dev` cut from `upstream-dev` @ `67c6159`; `ROADMAP.md` and `docs/superpowers/**` removed; ownership rules extended; the three workflows trigger on `dev` | 2026-12-07 |
| M1 | hosted checks on `dev` | Checks run #8 and Rakmahefa Matrix run #4 on `dev` @ `76961eb`: fast checks 18 s; verify (syntax, options, ownership, semantics) 26 s; build Linux x86_64 payload + launcher 77 s — all success | 2026-12-07 |
| M1 | green baseline, local | `make test` 3 s (semantics 26 cases at 2000, 37 packaging tests, 2 designed skips); `make launcher` fixed false green and green: 26.1 s clean / 3.70 s incremental / 0.01 s no-op, `--version` answers; `make golden-check` designed skip (exit 2, corpus ROM-gated) | 2026-12-07 |
| M1 | hosted checks green on the dev head | Checks run #13 and Rakmahefa Matrix run #9 on `dev` @ `4f0339c` (the current head): all 12 dev runs to date success | 2026-12-07 |
| M1 | merge-surface review | `docs/REVIEW.md` §"Merge-surface review — cycle 2 (M1)": figures verified exact (97 commits, 168 files, +15,843/−313); conflict surface computed by dry-run merge (2 shared content conflicts, 1 policy decision on `runtime/relay.c`, 3 expected modify/deletes); relay version-gating finding; bundling claim verified false | 2026-12-07 |
| M2 | upstream v36.5 merge (conflicts, shared files, time) | two-step merge: upstream `2a0adfd` → `upstream-dev` (`3bc7ab2`), then `upstream-dev` → `dev` (`7d3d0fa`), 172 files, +15,745/−311 over the M1 head; conflicts only in the declared set (`.gitignore`, `README.md`, `relay.c` both-sided moved to `shared`; second merge `README.md` + regenerated `OWNERSHIP.md`) and the 3 modify/deletes kept deleted; the drill record with the time is in `docs/UPSTREAM-SYNC.md` | 2026-12-07 |
| M2 | register progress | register re-triaged 2026-12-07: P0 = 0, every P1 owner `rakmahefa` + target date; daily-cap bundling claim verified false (stays P1, fan-out scheduled) | 2026-12-07 |
| M2 | register verified against the merged tree | no row fixed by the merge (the 97-commit surface review names no register defect); every row keeps its blocker; the two relay rows updated (no fan-out in v36.5; own-relay decision) | 2026-12-07 |
| M2 | relay and telemetry decisions recorded and applied | docs/RELEASE.md: own relay (release-gated deployment task for rakmahefa), player count on by default against the fork's own relay, research mode kept opt-in and documented; `DQIX_RELAY_URL` empty until deployed | 2026-12-07 |
| M2 | hosted checks green on the M2 merge head | Checks run #15 on `dev` @ `bd67246` 29 s and Checks run #16 on `upstream-dev` @ `3bc7ab2` 26 s; Rakmahefa Matrix run #12 on `dev` @ `bd67246` 1 min 48 s (Linux x86_64 payload + launcher on the merged tree) and run #11 on `upstream-dev` 2 min 01 s — all success (budgets: 10 min checks, 45 min build) | 2026-12-07 |
| M3 | options model + matrix + corpus after the merge | `docs/options.json`: 43 options + `features` (7 entries, each with maturity/default/interactions/rollback and a code anchor: menu ids, menu labels, code files) + `player_count`/`research_mode` as full entries; `tools/options_model.py` checks the features (menu labels, enum ids, code files, generated table) and `tests/packaging` fails until the nine merge items are modelled; interaction matrix +3 cells with code paths (cheats × session, presets × single_screen, chat × open rooms); corpus +3 cases and +2 matrix cells (the v35.1 default migration asserted `crc_equal`, the Classic preset filter `crc_equal_postprocess`); `make test` green (43 options / 7 features, semantics 2×48,000 checks, 41 packaging tests, 2 designed skips), `make launcher` green and warning-clean (incremental 4.2 s; clang 18 + SDL2 dev restored into a local prefix after the container recycled them away), `make golden-check` designed skip exit 2 (corpus capture blocked: no ROM/display here — the release-gate re-capture and every promotion gap are recorded in the M3 notes); hosted: Checks run #18 green on `dev` @ `f4c9769` (26 s) and Rakmahefa Matrix run #14 green on the same head (Linux x86_64 payload + launcher on the consolidated tree, 2 min 11 s) — 13 of 13 dev checks runs to date success | 2026-12-07 |
| M4 | flagship + small item, measured cost | **Journal** (M4.1, `runtime/journal.c`): quests/party/alchemy/items/bag/records out of the save-chip image and the player's cartridge, in the in-game menu's own screens; **Safer saves** (M4.4, `runtime/safe_save.c`): the atomic write, the rolling copies (newest ten), the three-quiet-seconds snapshot and Roll back. Both experimental and off by default (`journal`/`safe_saves`), each with its decision and exit criteria (`docs/options.json`, 45 options); matrix cells `journal × the game's language`, `journal × Classic`, `safe_saves × save_slots`, `safe_saves × Classic` (`docs/OPTIONS.md`); corpus cases `journal_closed` and `safe_saves_crc` with their `crc_equal` cells (capture behind the same ROM/display gate as the M3 re-capture); measured cost in `docs/PERF.md` (the journal: a menu screen, not a frame cost; the atomic write 0.08 ms vs the old path 0.25 ms on this container's fsync-cheap filesystem, caveat recorded); proofs without the game: `tests/journal` (a crafted save + a crafted ROM + a scripted window, 60+ assertions, in `make test` via `tests/packaging/test_journal.py`) and `tests/saves` (atomicity, rotation, the quiet rule, the off path's bytes, via `tests/packaging/test_saves.py`); local `make test` green (48,000 semantic checks × 2, 47 packaging tests) and `make launcher` green (27 s clean, `--version` answers); the M4 review records the GPC2 discrepancy (`transmog_items.c` vs `rom_text.py`) with its unblock; hosted: **Checks run #21 green on `dev` @ `12dec29` (40 s)** and **Rakmahefa Matrix run #17 green on the same head (2 min 22 s: verify + Linux x86_64 payload + launcher + release archive)** — 15 of 15 dev checks runs to date success | 2026-12-08 |
| M5 | the release split, measured and hosted | the two-archive release: local build on `3b7ae44` measured **product 4.03 MB** / **source 12.63 MB** (the snapshot is 76% of the 16.67 MB the single archive would have been; published v33/v34.0.1 assets read: 10.4–10.5 MB per arch); hosted on the M5 head `dbc2ff9`: linux-release run **#50** (dispatch on `dev`) — semantic 17 s, x86_64 build 91 s, arm64 build 87 s, artifacts **x86_64 3.91 MB, arm64 3.80 MB, source 12.64 MB**; the downloaded artifacts verify: checksums OK, the product archive has 0 `payload/source/` members, the source archive has 0 product members, the arm64 launcher is an aarch64 ELF with the `$ORIGIN/payload/lib` runpath and an aarch64 SDL2 beside it, and both archives merge into one `DQIX-Enhanced/` tree | 2026-12-08 |
| M5 | clean-machine install | x86_64 locally in a fresh directory: both archives extracted, `ldd` resolves SDL2 from `payload/lib` (bundled, not system), `--version`/`--help` answer, the headless preview renders all seven pages, the source is found (log clean) and the no-source run names the missing archive on the Tools page, in the build error and in the log; arm64 hosted, structural (ELF arch, runpath, merged tree, checksums) — no arm64 machine exists here, recorded as the limit | 2026-12-08 |
| M5 | CI budgets after the merge | local re-measurement on the M5 head: `make test` 18.1 s (semantics 48,000 checks ×2 + 60 packaging tests), `payload.py --source-out` 0.2 s, clean `make launcher` 25.8 s warning-free, `make release` both archives 1.7 s — budgets unchanged (10/15/45/15 min); hosted on `dbc2ff9`: Checks **#25** 57 s, Rakmahefa Matrix **#21** 3 min 04 s (artifact `dqix-linux-x86_64` 16.5 MB, the two archives inside), macOS CI **#3** 88 s, linux-release **#50** as above | 2026-12-08 |
| M5 | macOS CI on `dev` — the decision and what it found | decided and applied: `macos-ci.yml` runs on `upstream-dev`/`dev` (public repo → no minutes cost); run **#1** failed (the workflow still checked `tools/build-game.sh`, deleted in cycle 1 — invisible because the workflow never ran on a fork branch) → fixed to `tools/play.sh`, workflow declared `shared`; run **#2** failed on upstream's own defect: `runtime/mod_cheats.c` includes glibc's `link.h`/`dl_iterate_phdr`, and **upstream's macOS CI is red on their `main` since the cheats landed** (their run on `2a0adfd`, verified 2026-12-08) → ported to `dladdr` + dyld's first image (the same check the Windows side makes), `mod_cheats.c` declared `shared`, the owner files the fix upstream; run **#3** green 88 s — the fork's first green macOS run | 2026-12-08 |
| M5 | publish gate | the publish job skipped on run #50 by design (tag-only); the release stays gated on the fork's relay deployment (`docs/RELEASE.md` — the gate, the one command when it lifts: tag `vX.Y`); everything before the gate is green and recorded | 2026-12-08 |
