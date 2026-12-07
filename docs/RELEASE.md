# Release artifacts and CI

M5 starts from a stated problem: the `{launcher binary + payload}` system exists
in the tree, but what players actually download has drifted away from it. This
page is the audit that opens the milestone, the contract the checks enforce, and
the budget each CI job runs against.

## The artifact contract

The product is **`dqix-launcher` plus its payload**, nothing else:

- one archive per architecture, named
  `DQIX-Enhanced-<version>-Linux-<arch>.tar.gz` (`arch` = `x86_64` or `arm64`);
- inside it: `dqix-launcher` (executable), `payload/` (tracked source snapshot,
  SDL2 headers and runtime, license notices), `LICENSE`, `INSTALL-LINUX.txt`
  and `SOURCE-COMMIT.txt` (source commit and payload version);
- a checksum next to it: `SHA256SUMS-Linux-<arch>.txt` per architecture, and
  an aggregate `SHA256SUMS.txt` on the release;
- no ROM, no save, no generated game code, no build output;
- same commit ⇒ same archive (sorted entries, fixed owner and timestamps).

`tools/launcher/package.py` builds it (`make release`), the `publish` job
attaches it, and `tests/packaging/test_artifact_contract.py` checks the naming,
the layout, the checksum and the reproducibility on fake inputs.

## Audit: every asset the workflows can publish

| Asset | Made by | Workflow / job | Contract |
|---|---|---|---|
| `DQIX-Enhanced-<version>-Linux-x86_64.tar.gz` | `make release` → `tools/launcher/package.py` | `linux-release.yml`, build (x86_64) | **is the product** |
| `DQIX-Enhanced-<version>-Linux-arm64.tar.gz` | same | `linux-release.yml`, build (arm64) | **is the product** |
| `SHA256SUMS-Linux-<arch>.txt` | `package.py` | build | checksum, per arch |
| `SHA256SUMS.txt` | `sha256sum` | publish | aggregate checksum |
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

Local numbers are from this development container (Ubuntu 24.04, clang 18),
wall clock, 2026-11-28:

| Job | Workflow | Trigger | Local measurement | Budget |
|---|---|---|---|---|
| Fast required checks | `checks.yml` | every push and pull request | options model 0.06 s, ownership 0.05 s, semantics subset (500 cases / 27,000 checks) 3.1 s, packaging 36 tests 0.6 s | 10 min |
| Recompiler semantic tests | `linux-release.yml` | pull request, tag, manual | semantics 2000 cases / 48,000 checks | 15 min |
| Build Linux x86_64 / arm64 | `linux-release.yml` | pull request, tag, manual | payload + launcher + screenshots + release archive + packaging tests | 45 min |
| Publish GitHub Release | `linux-release.yml` | tag `v*` | checksums, two assets | 15 min |
| macOS recompiler + runtime | `macos-ci.yml` | `main`/`stable`, manual | not measured (does not run on this branch) | none enforced |

Every job now has `timeout-minutes`, so a hung check fails instead of burning
the queue. Hosted durations: run
[46141445417](https://github.com/rakmahefa/dqix-enhanced/actions/runs/46141445417)
on `99ebc25` completed the fast required checks in **43 s** (47 s including the
queue), against a 10 min budget. The build matrix no longer runs on a push, so
its hosted duration is recorded on the next pull request or tag run; the M1
evidence (#36, #38) measured ~2 min for the previous single-purpose workflow.

Flakiness policy: a check that fails without a code change is quarantined with
an issue and removed from the required set; it is not silently retried. No
retry loops are configured in either workflow.

## What M5 still has to do

- Read the last published release's asset list with an API token, and record
  the delta against this audit.
- Publish the launcher + payload from a tag through one documented command, and
  verify the published archive on a clean machine for x86_64 and arm64.
- State stable/nightly channels and rollback for the launcher artifact.
- Run the upstream sync drill and record conflicts and time (`docs/UPSTREAM-SYNC.md`).
- Keep `docs/OWNERSHIP.md` and the conflict set green in `make test`.

## Checking it

```
make test          # options model, semantics, packaging + ownership + contract
make release       # the archive, twice if you want to compare the two SHA256s
```
