# Milestones — cycle 3, branch `dev`

A repeating cycle, not a roadmap: five milestones worked in order, closed on
measured evidence only, then recycled with a higher bar. This file is the
whole plan; there is deliberately no `ROADMAP.md` in this fork (the upstream
one was removed — ownership rule `deleted-upstream`). Cycle 2's completed
plan lives under the tag `milestones/cycle-2`.

**Branch model.** `upstream` tracks `sackchief/dqix-enhanced`; upstream
merges land on `upstream-dev` (the sync unit). **`dev` is the work branch**:
cut from `upstream-dev`, all cycle work lands on it, and it merges from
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

## The cycle

| # | Milestone | Question it answers | This cycle's bar (raised one step from cycle 2) |
|---|---|---|---|
| M1 | Stabilise, compare, decide | Is `dev` trustworthy, and in what order do we integrate? | `dev` green **on the first push of each change** (a red check costs a fix-up push: at most one per milestone); CI green on `dev` **and** `upstream-dev`; the comparison table re-ranked with dated branch heads |
| M2 | Absorb upstream, fix | Are we current with the base project, and are the known defects gone? | The next upstream merge absorbed with **0 conflicts outside the declared shared set** and the drill **under 90 minutes** wall clock; register re-triaged, **P0 = 0** verified against the merged tree |
| M3 | Consolidate the enhancement layer | Is every shipped enhancement complete, coherent, reversible? | Every shipped feature (merged or fork) in the options model (45 options + 7 features), the matrix and the corpus (25 cases) with **no `?` cell left**; the golden re-capture green on a GL machine with a ROM — Classic identity **asserted, not skipped** (the standing gate since cycle 2's M3) |
| M4 | Extend the layer | What new capability do players get? | One flagship + one small item shipped with all six marks, **and** every carried cycle-2 backlog entry (below) either shipped or blocked with a dated reason |
| M5 | Consolidate, CI and distribution | Is what we publish right, and is the next merge routine? | Every evidence number linked to a hosted run; budgets re-measured after any merge; the release **published** — or the relay-deployment gate carrying an owner task with a date; the cycle recycled within one day of M4 closing |

## Where we stand (assessed 2026-12-08, cycle 2 close)

This fork (`dev` @ `0ff3909` = upstream v36.5 merged + cycle-2 work; no
release since v34.0.1 — the publish is gated on this fork's own relay,
`docs/RELEASE.md`). Upstream (`sackchief/dqix-enhanced`, `main` @
`2a0adfd`, v36.5): their macOS CI is red on `main` (the cheats mailbox's
glibc `link.h`, fixed here and to be filed upstream by the owner); nothing
newer than v36.5 was merged at cycle-2 close.

### The fork's own layer, carried into this cycle

| Capability | Evidence |
|---|---|
| Two-archive release: product (3.8–3.9 MB/arch) + source (12.6 MB/version), deterministic, checksummed | `tools/launcher/package.py`, `make release`, `tests/packaging/test_artifact_contract.py`, cycle-2 run #50 |
| Own CI on three platforms: Linux checks (57 s), Linux x86_64 matrix (3 min), macOS (88 s) — all on `dev` and `upstream-dev` | `.github/workflows/checks.yml`, `rakmahefa_matrix.yml`, `macos-ci.yml` |
| Options model + interaction matrix + golden corpus (45 options, 7 features, 25 cases) | `docs/options.json`, `docs/OPTIONS.md`, `tests/golden/` |
| Ownership map and conflict budget enforced by tests (13 shared paths) | `tools/ownership.py`, `docs/OWNERSHIP.md`, `tests/packaging/test_upstream_policy.py` |
| Journal + Safer saves (cycle 2's M4), off by default, with proofs without the game | `runtime/journal.c`, `runtime/safe_save.c`, `tests/journal/`, `tests/saves/` |
| Measured performance baseline, relay benchmark, atomic-save cost | `docs/PERF.md`, `tests/relay_bench/` |

### Carried backlog (cycle 2's M4 register, not yet taken)

- `M4.2` `[local]` **Minimap markers** — chests, pots, quest givers, grotto
  chest ranks; interior maps drawn from collisions.
- `M4.3` `[local]` **Faster battles** (x2/x3/x4 during the turn only),
  automatic victory messages.
- `M4.5` `[local]` **Modern windows / battle HUD style** — spike first: one
  window style on one menu, cost measured, Classic untouched.
- **Boat steering with the stick** — upstream's own open row; the cycle-2
  pick record (D-pad steering confirmed, no in-tree boat state address, no
  ROM here) is the first thing to re-test on a machine that has a ROM.

## M1 — Stabilise, compare, decide

**Goal:** `dev` green and covered; the comparison ranked into an integration
order; no drift hiding on a branch that never runs CI.

- [ ] **Standing gates re-checked.** `make test` green (45 options, 7
      features, semantics 2×48,000 checks, 60+ packaging tests); `make
      launcher` green and warning-free; the golden corpus's designed skips
      still only the ROM/display-gated ones, listed, not assumed.
- [ ] **First-push green.** Every change lands green on its first push;
      each red push costs one fix-up push and is named in the log (target:
      at most one per milestone).
- [ ] **The comparison re-ranked.** Branch heads dated, upstream's macOS
      state re-checked (the `link.h` fix they need), anything new upstream
      since `2a0adfd` read and ranked into the cycle's order.
- [ ] **Register refresh.** The known-defect register re-triaged; P0 = 0
      verified; every P1 with an owner and a date.

## M2 — Absorb upstream, fix the register

**Goal:** current with the base project; the known defects closed or
blocked with a reason; the merge drill under 90 minutes.

- [ ] **The merge** (whatever is upstream by then) with every merge-table
      duty done in the merge commit; 0 conflicts outside the shared set
      (13 paths); the three deleted paths stay deleted.
- [ ] **The drill timed and recorded** in `docs/UPSTREAM-SYNC.md` —
      conflicts, shared files, wall clock; over 90 minutes is a finding,
      not a footnote.
- [ ] **Register verified against the merged tree**; every row closed with
      the commit that fixed it or carrying its blocker.
- [ ] **Upstream's macOS defect filed** (the `mod_cheats.c` `link.h` break
      their own CI with; fixed here since cycle 2's M5) — the owner files
      it and the log links the issue.

## M3 — Consolidate the enlarged layer

**Goal:** nothing shipped is unmodelled, unmatrixed or unassertable.

- [ ] **No `?` left in the matrix**; every options-model entry's known gap
      either fixed or closed with a reason.
- [ ] **The golden re-capture on a GL machine with a ROM** — the standing
      gate since cycle 2's M3: Classic pixel-identity and the migrated
      corpus asserted, not skipped. This is the cycle that unblocks it or
      names what still blocks it.
- [ ] **The Journal and Safer saves gaps closed** (the GPC2 header
      discrepancy verified against a real ROM; the alchemy known-recipe
      filter) or re-dated with their unblock.

## M4 — Extend the layer

**Goal:** one flagship + one small item shipped with all six marks (model
entry, off by default, matrix cell, corpus case, measured cost, fallback
proof), and the carried backlog either shipped or dated.

- [ ] **Pick and record** — the flagship and the small item chosen from the
      carried backlog or the ecosystem, with the not-taken entries' reasons
      (the boat record above is re-tested first on a ROM machine).
- [ ] **Ship with all six marks**, acceptance-tested without the game where
      possible, ROM-gated captures named where not.

## M5 — Consolidate, CI and distribution (always last)

**Goal:** publish right, on evidence; make the next merge routine.

- [ ] **The release published** — or the relay gate carrying a dated owner
      task: the fork's worker deployed, `DQIX_RELAY_URL` set, then
      `git tag vX.Y` (one command; the pipeline does the rest, three
      assets + checksums).
- [ ] **Every evidence number linked to a hosted run** — no local-only
      number closes an item alone.
- [ ] **Budgets re-measured** after any merge this cycle; macOS CI's
      first-push-green record stated.
- [ ] **Recycle:** evidence log complete; tag `milestones/cycle-3`; every
      box unchecked; each bar raised one step, written as a threshold.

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

- Cycle: **3** — opened 2026-12-08 (cycle 2 closed under the tag
  `milestones/cycle-2`)
- Work branch: **`dev`** @ `0ff3909`
- Target: the first release carrying the upstream v36.5 merge, the cycle-2
  layer (Journal, Safer saves) and the split release — gated on the fork's
  relay deployment since cycle 2's M2
- Owner of the cycle: rakmahefa

## Evidence log (cycle 3)

| Milestone | Evidence | Value / link | Date |
|---|---|---|---|
