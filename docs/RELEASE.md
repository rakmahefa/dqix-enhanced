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
`release` job attaches all three (plus the RecompLauncher zips on any `v*`
tag), and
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
| `DQIX-Enhanced-<version>-Linux-x86_64.tar.gz` | `make release` → `tools/launcher/package.py` | `ci.yml`, `matrix-linux` (x86_64) | **is the product** |
| `DQIX-Enhanced-<version>-Linux-arm64.tar.gz` | same | `ci.yml`, `matrix-linux` (arm64) | **is the product** |
| `DQIX-Enhanced-<version>-source.tar.gz` | same | `ci.yml`, `matrix-linux` (x86_64 leg only uploads it; built on both) | **the build materials** — with the product, the player has everything |
| `SHA256SUMS-Linux-<arch>.txt` | `package.py` | `matrix-linux` | checksum, per arch |
| `SHA256SUMS-source.txt` | `package.py` | `matrix-linux` (x86_64 leg) | checksum, source archive |
| `SHA256SUMS.txt` | `sha256sum` | `release` | aggregate checksum over all three |
| `DQIX-Enhanced-<version>-Windows-x64.zip`, `-Linux-x64.zip` | `tools/make-release.py` | `ci.yml`, `release`, on every `v*` tag (no nightly/prerelease filter) | secondary channel, **not checksummed** |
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
4. **The full matrix ran on every push, and nothing else did.** The former
   sync branch started the two-architecture build (and, on `feat/**`, another
   one) while the fast checks lived only inside it. The fork now has one
   workflow, `ci.yml`: `checks` runs on every push and pull request, both
   matrices (`matrix-linux`, `matrix-android`) run on every push, pull request
   and tag, and `release` runs on every `v*` tag. The six former workflows
   (`checks.yml`, `rakmahefa_matrix.yml`, `android-ci.yml`, `linux-release.yml`,
   `macos-ci.yml`, `recomplauncher-zips.yml`) were consolidated into it.
5. **macOS is not tested in this fork's CI.** The former upstream
   `macos-ci.yml` was removed with the single-workflow consolidation; macOS
   compatibility fixes already carried by the shared source stay, but no
   hosted macOS job is part of `ci.yml`.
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

The upstream v36.5 merge forces three decisions before any release
(cycle 2 M2). Decided and applied to the build at the merge:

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

Since the workflow consolidation, one workflow (`.github/workflows/ci.yml`)
carries the whole fork pipeline. Every push to `main` (and every pull request
to `main`) runs `checks`, `matrix-linux` and `matrix-android`; the `release`
job runs on every `v*` tag with no nightly/prerelease/stable filter. Local
numbers are from this development container (Ubuntu 24.04, clang 18 +
SDL2 2.32.4 from a local prefix), wall clock. Cycle 1 measured on 2026-11-28;
the cycle-2 M5 re-measurement after the v36.5 merge is in the second table.

| Job | Workflow | Trigger | Local measurement (cycle 1, 2026-11-28) | Budget |
|---|---|---|---|---|
| `checks` | `ci.yml` | every push, pull request, manual | options model 0.06 s, ownership 0.05 s, semantics full (2000 cases / 48,000 checks), packaging/contract/policy suite | 15 min |
| `matrix-linux` | `ci.yml` | every push, pull request, tag, manual | payload + launcher + screenshots + release archive + packaging tests, x86_64 and arm64 | 45 min |
| `matrix-android` | `ci.yml` | every push, pull request, tag, manual | SDL2 for arm64, aarch64 runtime, coro switch under qemu, strict payload link, source/fonts assets, APK | 40 min |
| `release` | `ci.yml` | every `v*` tag | Linux + source archives, aggregate checksums, RecompLauncher zips (Windows/Linux/Android) | 30 min |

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
well inside them, and the hosted numbers recorded in the milestone evidence
log (in git history; Checks run #21 40 s, Matrix run #17 2 min 22 s on the M4
head; this milestone's runs land in the same log) confirm the merge did not
move anything near a budget. The one structural change: the full matrix build
also produces the source archive now, and its x86_64 leg uploads it —
measured overhead on the build job is the 1.7 s packaging step, not a
workflow change.

Every job has `timeout-minutes`, so a hung check fails instead of burning
the queue. Hosted durations: run
[46141445417](https://github.com/rakmahefa/dqix-enhanced/actions/runs/46141445417)
on `99ebc25` completed the fast required checks in **43 s** (47 s including the
queue), against a 10 min budget.

### The macOS decision (cycle 2 M5)

Historically, `macos-ci.yml` ran on `main`/`stable` only, so a macOS break
surfaced at release time rather than on the branch that caused it. This
workflow was later removed when the fork consolidated its CI into `ci.yml`;
the macOS compatibility fixes in the shared source remain, but there is no
hosted macOS job in the unified pipeline.

Flakiness policy: a check that fails without a code change is quarantined with
an issue and removed from the required set; it is not silently retried. No
retry loops are configured.

## Channels and rollback (the launcher artifact)

- **Stable** is the only player channel: the `v*` tag releases, built by
  `ci.yml`'s `release` job, three archives + the aggregate checksum (plus the
  RecompLauncher zips produced on every tag). The artifact contract above is
  what a stable release must satisfy.
- **No nightly channel**: the `matrix-linux` job's `dqix-linux-*` artifacts
  (14-day retention) are the closest thing — unreviewed builds of a branch
  head, named by commit, for whoever wants to test a fix early. They are not
  published as releases and carry no promise.
- **Rollback** is the previous tag: every version's three archives stay on
  the releases page, each self-contained for its architecture (launcher +
  SDL2) with the source archive of the same version, so falling back is
  downloading the previous pair. The workspace and saves are untouched by
  version changes; there is no in-place upgrade to reverse.

## What M5 did (cycle 2) and what remains gated

Done, with the evidence in the cycle-2 log (in git history):

- The release split in two archives (the contract above), the reason
  measured and recorded; the artifact-contract, payload and separation tests
  pin it, and the single `ci.yml` workflow builds and publishes three assets
  plus the RecompLauncher zips.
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
- Budgets re-measured after the merge (above).
- The former upstream-sync procedure and macOS CI were retired; development
  continues from `main` or a feature branch cut from it.

Remaining, gated and owned:

- **The publish itself** is gated on the relay decision (the section above):
  the fork's worker is deployed and `DQIX_RELAY_URL` carries its address
  before a `v*` tag is pushed. When it is, publishing is one command:
  `git tag vX.Y && git push origin vX.Y` — `ci.yml` builds both
  architectures, produces the three archives and the RecompLauncher zips,
  and attaches them with the aggregate `SHA256SUMS.txt`.
- `docs/OWNERSHIP.md` and the conflict set stay green in `make test` —
  continuous, re-checked by CI on every push.

## Checking it

```
make test          # options model, semantics, packaging + ownership + contract
make release       # both archives, twice if you want to compare the two SHA256s
```
