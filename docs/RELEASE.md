# Release artifacts and CI

M5 starts from a stated problem: the `{launcher binary + payload}` system exists
in the tree, but what players actually download has drifted away from it. This
page is the audit that opens the milestone, the contract the checks enforce, and
the budget each CI job runs against. Cycle 2's M5 split the release in two
(below) and re-measured every budget after the v36.5 merge.

## The artifact contract

The product is **`dqix-launcher` plus its SDL2 payload**, and the build
materials are a second download. Since cycle 2's M5 the release is two
archives, not one:

- **the product archive**, one per architecture, named
  `DQIX-Enhanced-<version>-Linux-<arch>.tar.gz` (`arch` = `x86_64` or
  `arm64`): `dqix-launcher` (executable), `payload/` (SDL2 headers and
  runtime, license notices), `LICENSE`, `README.md`, `INSTALL-LINUX.txt` and
  `SOURCE-COMMIT.txt` (source commit and payload version) — no source;
- **the source archive**, once per version, named
  `DQIX-Enhanced-<version>-source.tar.gz`: the tracked source snapshot with
  the pinned ImGui submodule under `source/`, plus the same
  `SOURCE-COMMIT.txt` — no launcher, no SDL2;
- both carry the same root directory `DQIX-Enhanced/`, so extracting the two
  archives into the same folder merges them into the layout the launcher
  already searches (`source/` beside itself — `findSourceRoot`, unchanged
  since the split; the launcher names the missing source archive in its
  Tools page and error when it is absent);
- a checksum next to each: `SHA256SUMS-Linux-<arch>.txt` and
  `SHA256SUMS-source.txt`, and an aggregate `SHA256SUMS.txt` on the release;
- no ROM, no save, no generated game code, no build output;
- same commit ⇒ same archive (sorted entries, fixed owner and timestamps) —
  asserted for both archives.

`tools/launcher/payload.py --source-out` assembles the two halves, 
`tools/launcher/package.py` builds both archives (`make release`), the
`publish` job attaches all three, and
`tests/packaging/test_artifact_contract.py` checks the naming, the layout,
the separation (no source in the product, no product in the source), the
checksums and the reproducibility of both on fake inputs.

### Why the split (the measured reason)

The source snapshot is what grew: v34.0.1's Linux archives were 10.5/10.4 MB
per architecture, and on the cycle-2 tree the snapshot alone is 12.63 MB
gzipped of a 16.7 MB archive — 76% of every per-architecture download,
published twice per release, and it grows with every upstream merge while
being identical on every architecture. Measured on the M5 head (commit
`3b7ae44`):

| What | Size gzipped |
|---|---|
| product archive per architecture (launcher + SDL2 payload) | 4.03 MB |
| source archive, once per version | 12.63 MB |
| the old single archive, for comparison | 16.67 MB per arch, ×2 = 33.3 MB on the release page |
| the split release page total | 16.7 MB (one source shared) |

A player re-downloading a new version now moves 4 MB instead of 16.7 MB; a
player who keeps the source archive downloads only the product. The v33-linux
and v34.0.1 releases (10.4–10.5 MB per arch, read from the published asset
list on 2026-12-08) show the growth the split removes.

## Audit: every asset the workflows can publish

| Asset | Made by | Workflow / job | Contract |
|---|---|---|---|
| `DQIX-Enhanced-<version>-Linux-x86_64.tar.gz` | `make release` → `tools/launcher/package.py` | `linux-release.yml`, build (x86_64) | **is the product** |
| `DQIX-Enhanced-<version>-Linux-arm64.tar.gz` | same | `linux-release.yml`, build (arm64) | **is the product** |
| `DQIX-Enhanced-<version>-source.tar.gz` | same | `linux-release.yml`, build (x86_64 leg only uploads it; built on both) | **the build materials** — with the product, the player has everything |
| `SHA256SUMS-Linux-<arch>.txt` | `package.py` | build | checksum, per arch |
| `SHA256SUMS-source.txt` | `package.py` | build (x86_64 leg) | checksum, source archive |
| `SHA256SUMS.txt` | `sha256sum` | publish | aggregate checksum over all three |
| `DQIX-Enhanced-<version>-Windows-x64.zip`, `-Linux-x64.zip` | `tools/make-release.py` | `recomplauncher-zips.yml`, on a published stable release | secondary channel, **not checksummed** |
| `DQIX-PC-<version>.zip`, `-extras.zip` | `tools/make-release.py` | no workflow; made locally | secondary channel, not attached to a release |

## Delta: what does not match the contract

1. **The Windows headline download is a source zip.** `README.md` told Windows
   players to take *Source code (zip)* from another repository's release page
   (`sackchief/dqix-enhanced`), while the Linux section pointed at this
   repository. That is exactly the drift the milestone names: a source archive
   presented as the product, and two different release pages for one project.
   Windows has no launcher artifact yet, so the fix is to name it honestly as
   the build-from-source channel (the README now does) and keep the launcher +
   payload as the Linux product.
2. **RecompLauncher zips are a second artifact class.** They are named with the
   same `DQIX-Enhanced-` prefix as the Linux archive, are not checksummed, and
   were not documented as a separate channel. They stay, but as a declared
   secondary channel; the contract test and the naming rule only cover the
   launcher archive.
3. **The archive was not reproducible.** `package.py` added entries in
   filesystem order and kept each file's mtime, and the gzip header carried the
   current time. Fixed: entries are sorted, `uid`/`gid`/`mtime` are fixed, the
   gzip header has no name and `mtime = 0`. A test builds the same archive twice
   and compares the SHA256.
4. **The full matrix ran on every push, and nothing else did.** A push to
   `upstream-dev` started the two-architecture build (and, on `feat/**`, another
   one) while the fast checks lived only inside it. Split: `checks.yml` runs
   the fast, required checks on every push and pull request; the build matrix
   runs on pull requests, tags and manually.
5. **macOS is not tested on the branch we release from.** `macos-ci.yml` runs
   on `main`/`stable` only, so `upstream-dev` can break the macOS build
   unnoticed. Recorded, not changed: making it run on `upstream-dev` doubles
   macOS minutes and is a budget decision for the owner.
6. **CI was red on every push since M3, and the local runs said green.**
   `tools/options_model.py` required a `settings.ini` that the game writes on
   first run and `.gitignore` excludes, so it passed on a developer machine and
   failed in a fresh checkout; the build workflow's packaging step and the new
   checks workflow both died there. Fixed: the local file is checked only when
   it exists (the keys the game writes are already enforced against
   `settings_save`), and `test_options_model` now runs the check without a
   `settings.ini` so this cannot come back. The fast checks also installed
   PyYAML but not Pillow, so `test_screenshot_converter` failed to import;
   `python3-pil` is installed with the rest of the test dependencies.
7. **No live asset list in this audit.** The list above is what the workflows
   can publish. Reading the last real release's assets needs a GitHub API token,
   which this environment does not have; that part of the audit stays open.
   _(Resolved in cycle 2's M5, 2026-12-08: the API is reachable and the last
   releases were read — v33-linux 10,453,181 B (x86_64) / 10,342,256 B (arm64),
   v34.0.1 10,486,125 B / 10,378,297 B plus the two RecompLauncher zips
   (4.48 MB each, 1–2 downloads) and SHA256SUMS.txt — matching the asset
   table above, and the growth number that motivated the M5 split.)

## The relay, telemetry and research decisions (cycle 2 M2, the v36.5 merge)

The upstream v36.5 merge forces two decisions before any release
(`MILESTONES.md`, cycle 2 M2). Decided and applied to the build at the merge:

1. **This fork ships its own relay, not upstream's.** Upstream's worker
   version-gates sessions against *upstream's own* `runtime/version.h`
   (their `stable` and `main`, re-read every 5 minutes, `MIN_PROTO = 2`,
   a 48-hour grace): a fork build's version string is on their list only
   until their next release, and this fork's players must not spend
   upstream's 100,000-requests/day allowance (the register's open P1).
   `tools/relay/` (worker.js, wrangler.toml, deploy-relay.bat) is in-tree
   and self-service: the owner deploys this fork's own worker and the
   address lands in `runtime/relay_url.h`. **Release gate:** the fork's
   relay is deployed and `DQIX_RELAY_URL` carries its address before the
   next release is published; until then the address is empty, join-by-code
   answers "no relay", and friends play by the host's direct address or a
   virtual LAN. `runtime/relay.c` and `runtime/relay_url.h` are declared
   `shared` (docs/OWNERSHIP.md) because both carry deliberate fork edits.
2. **The daily player count stays on by default, against this fork's own
   relay.** The contract is upstream's, unchanged: version, system, game
   region, a research-mode flag and the relay-assigned day/id pair —
   nothing else, opt-out in *Help > Count me in the daily player count*
   (`player_count = 0`). While `DQIX_RELAY_URL` is empty, `relay_count`
   sends nothing at all, and the README's badge stays out until this
   fork's relay exists to point it at.
3. **Research mode is kept, opt-in, and documented.** Upstream's contract
   is sound: asked once, off by default, refuses to record with cheats,
   multiplayer or short sessions, sends inputs, scrubbed saves and
   coverage only. The merged README carries the opt-in contract (silence
   is not an option — the milestone's own rule); recordings that cannot
   be sent yet wait in the `research` folder and are sent the next time
   the game starts, so an empty relay address queues rather than loses
   them. All of it goes to this fork's own relay once deployed, never
   upstream's.

## CI jobs and budgets

Local numbers are from this development container (Ubuntu 24.04, clang 18 +
SDL2 2.32.4 from a local prefix), wall clock. Cycle 1 measured on 2026-11-28;
the cycle-2 M5 re-measurement after the v36.5 merge is in the second table.

| Job | Workflow | Trigger | Local measurement (cycle 1, 2026-11-28) | Budget |
|---|---|---|---|---|
| Fast required checks | `checks.yml` | every push and pull request | options model 0.06 s, ownership 0.05 s, semantics subset (500 cases / 27,000 checks) 3.1 s, packaging 36 tests 0.6 s | 10 min |
| Recompiler semantic tests | `linux-release.yml` | pull request, tag, manual | semantics 2000 cases / 48,000 checks | 15 min |
| Build Linux x86_64 / arm64 | `linux-release.yml` | pull request, tag, manual | payload + launcher + screenshots + release archive + packaging tests | 45 min |
| Publish GitHub Release | `linux-release.yml` | tag `v*` | checksums, two assets | 15 min |
| macOS recompiler + runtime | `macos-ci.yml` | `main`/`stable`, manual | not measured (did not run on this branch) | none enforced |

**Cycle-2 M5 re-measurement (2026-12-08, after the v36.5 merge, on the M5
head `3b7ae44` + the split):**

| Step | Local measurement |
|---|---|
| options model + ownership | 0.2 s |
| semantics full (2000 cases / 48,000 checks ×2 modes) | 13.6 s (inside `make test`'s 18.1 s) |
| packaging suite (60 tests: contract ×2 archives, payload + source, screenshots, policy) | 4.4 s |
| payload + source snapshot (`payload.py --source-out`) | 0.2 s |
| clean launcher build (`make launcher`, warning-clean) | 25.8 s |
| `make release` (both archives, deterministic) | 1.7 s |
| launcher preview screenshots (headless) + PNG conversion | 1.8 s |

The budgets (10 / 15 / 45 / 15 min) stay: the re-measured local numbers are
well inside them, and the hosted numbers recorded in `MILESTONES.md`'s
evidence log (Checks run #21 40 s, Matrix run #17 2 min 22 s on the M4 head;
this milestone's runs land in the same log) confirm the merge did not move
anything near a budget. The one structural change: the full matrix build
also produces the source archive now, and its x86_64 leg uploads it —
measured overhead on the build job is the 1.7 s packaging step, not a
workflow change.

Every job has `timeout-minutes`, so a hung check fails instead of burning
the queue. Hosted durations: run
[46141445417](https://github.com/rakmahefa/dqix-enhanced/actions/runs/46141445417)
on `99ebc25` completed the fast required checks in **43 s** (47 s including the
queue), against a 10 min budget.

### The macOS decision (cycle 2 M5)

`macos-ci.yml` ran on `main`/`stable` only, so a macOS break surfaced at
release time rather than on the branch that caused it. Decided and applied:
macOS CI now runs wherever the Linux checks run — `push` and `pull_request`
on `upstream-dev` and `dev` as well. The repository is public, so hosted
minutes cost nothing; the price is queue time on every push, which the
re-measured local budget numbers above say is minutes, and the alternative
was learning about a macOS break when the release branch builds.

The decision paid for itself on its first two runs. Run #1 on `dev`
(2026-12-08) failed at its syntax check — the workflow still checked
`tools/build-game.sh`, which this fork deleted in cycle 1, so the step had
been broken on every fork tree and invisible because the workflow never ran
on a fork branch; fixed to `tools/play.sh` (the same check the other
workflows run). Run #2 then failed on a real upstream defect:
`runtime/mod_cheats.c` includes glibc's `link.h` / `dl_iterate_phdr`, which
macOS does not have — upstream's own macOS CI is red on their `main`
(verified 2026-12-08 on their `2a0adfd` run) since the cheats landed in
v36.5, invisible to a workflow that never ran on a fork branch. The fork
ports the mailbox constructor's program-self check to macOS (`dladdr` +
dyld's first image — the same check the Windows side already makes);
`mod_cheats.c` is declared `shared` with the reason, and the owner files the
fix upstream. Both workflows are `shared` in the ownership map, so the next
upstream merge resolves them deliberately.

Flakiness policy: a check that fails without a code change is quarantined with
an issue and removed from the required set; it is not silently retried. No
retry loops are configured in either workflow.

## Channels and rollback (the launcher artifact)

- **Stable** is the only player channel: the `v*` tag releases, built by
  `linux-release.yml`'s publish job, three assets + the aggregate checksum.
  The artifact contract above is what a stable release must satisfy.
- **No nightly channel**: the matrix workflow's `dqix-linux-*` artifacts
  (14-day retention) are the closest thing — unreviewed builds of a branch
  head, named by commit, for whoever wants to test a fix early. They are not
  published as releases and carry no promise.
- **Rollback** is the previous tag: every version's three archives stay on
  the releases page, each self-contained for its architecture (launcher +
  SDL2) with the source archive of the same version, so falling back is
  downloading the previous pair. The workspace and saves are untouched by
  version changes; there is no in-place upgrade to reverse.

## What M5 did (cycle 2) and what remains gated

Done, with the evidence in `MILESTONES.md`'s cycle-2 log:

- The release split in two archives (the contract above), the reason
  measured and recorded; the artifact-contract, payload and separation tests
  pin it, and the workflows build and publish three assets.
- The last published releases' asset list read from the API and recorded
  (delta item 7 above).
- The clean-machine install verified on x86_64: both archives extracted
  into one folder, `ldd` resolves SDL2 from `payload/lib` through the
  launcher's rpath, `--version`/`--help` answer, the headless preview
  renders every page, the source is found, and without the source archive
  the launcher names it on the Tools page and in the error. arm64 is
  verified structurally through the hosted matrix build (aarch64 ELF,
  payload rpath, archive contract); no arm64 machine exists here to run it.
- Channels and rollback stated (above).
- The sync drill recorded (`docs/UPSTREAM-SYNC.md`, cycle-2 row).
- Budgets re-measured after the merge (above); macOS CI extended to
  `upstream-dev`/`dev`.

Remaining, gated and owned:

- **The publish itself** is gated on the relay decision (the section above):
  the fork's worker is deployed and `DQIX_RELAY_URL` carries its address
  before a `v*` tag is pushed. When it is, publishing is one command:
  `git tag vX.Y && git push origin vX.Y` — `linux-release.yml` builds both
  architectures, produces the three archives, and attaches them with the
  aggregate `SHA256SUMS.txt`.
- `docs/OWNERSHIP.md` and the conflict set stay green in `make test` —
  continuous, re-checked by CI on every push.

## Checking it

```
make test          # options model, semantics, packaging + ownership + contract
make release       # both archives, twice if you want to compare the two SHA256s
```
