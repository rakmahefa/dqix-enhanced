# Changelog

Notable changes in this fork. The full history is in git.

## 2026-12-25

### Added

- **ICM layer**: `AGENTS.md` as the root entry and routing catalog,
  `CLAUDE.md` as its one-line pointer, a root `CONTEXT.md` describing the
  build and validation pipeline, and a `CONTEXT.md` contract in `docs/`,
  `recomp/`, `runtime/`, `tools/`, `tests/` and `android/`. Every new path
  has its rule in `tools/ownership.py`; `docs/OWNERSHIP.md` was regenerated.
- **ICM walk-test check**: `tools/check_context.py` verifies the entry file
  stays under 60 lines, every `CONTEXT.md` carries Inputs/Process/Outputs/
  Check, and relative links resolve; `make test` and the CI `checks` job run it.
- **`README.md` development section** now routes through `AGENTS.md`,
  `CONTEXT.md` and `docs/CONTEXT.md` instead of repeating the document list.

### Changed

- **One CI pipeline**: the six workflows (`checks`, `rakmahefa_matrix`,
  `android-ci`, `linux-release`, `macos-ci`, `recomplauncher-zips`) were
  consolidated into `.github/workflows/ci.yml`: `checks` on every push and
  pull request, the Linux x86_64/arm64 and Android arm64 matrices, and the
  `release` job on every `v*` tag. macOS is no longer tested in CI.
- **Upstream sync retired**: development starts from `main` or a feature
  branch cut from it. The ownership map remains as the provenance record and
  guards against reintroducing removed paths.
- **Windows auto-updater removed** as inoperative. `runtime/update.c`,
  `runtime/update.h` and `tools/update/**` are gone, along with the
  `update_check`/`update_skip` settings keys, the Help menu entries and the
  update dialogs. Updating is now downloading a new release (or `git pull`)
  and rebuilding with `BUILD.bat`/`BUILD.sh`; saves and settings are kept.
  `README.md` and `tools/setup-wizard.ps1` say so, under "Troubleshooting".
- **Fork repository and `main`-only relay**: bug reports and
  `recomplauncher.json` point at `rakmahefa/dqix-enhanced`;
  `tools/relay/worker.js` reads the version from `main` only (no `stable`
  branch).
- **`BUILD.sh` repaired** after the old shell orchestrator and AppImage
  toolchains were removed: it checks the system toolchain and calls
  `make -f Makefile build` directly instead of the deleted
  `tools/build-game.sh` and `packaging/linux/environment*.yml`.
- **Obsolete build helpers and dead CI cache removed**: `build-pc.bat`,
  `build-windows.sh`, `recomp.bat` and `tools/where.sh` (hard-coded upstream
  paths) are gone; the root `Makefile`, `BUILD.bat` and `tools/play.sh` are
  the supported entry points. `.github/workflows/ci.yml` no longer restores
  the never-written `build/payload-cache`.
- **Stale references cleaned**: comments and docs in `tools/cheats/livepatch.py`,
  `tools/rpath_origin.py`, `runtime/mod_livepatch_none.c`, `wfc/README.txt`,
  `tools/CONTEXT.md` and `docs/REVIEW.md` no longer point at removed build
  scripts or the removed upstream roadmap.

### Removed

- **Duplicate launcher fonts**: `tools/launcher/assets/fonts/Nunito-SemiBold.ttf`
  and `LICENSE-nunito.txt` duplicated `fonts/small.ttf` and
  `fonts/LICENSE-nunito.txt`. The launcher now embeds the game's single copy;
  its build and asset notes name that shared face.

- Upstream documentation that no longer matched the fork:
  `docs/STATE.md`, `docs/TECHNICAL.md`, `docs/CHEATS.md`, `docs/MODS.md`,
  `docs/HD-TEXT.md`, `docs/RESEARCH.md`, `docs/UPSTREAM-SYNC.md` and
  `release-notes/**`.
- Obsolete fork working documents: `MILESTONES.md` and `session_handoff.md`.
- References to the removed documents were cleaned up in `README.md`,
  `docs/OPTIONS.md`, `docs/options.json`, `docs/PORTS.md`, `docs/REVIEW.md`,
  `docs/RELEASE.md`, `docs/PERF.md`, `runtime/version.h` and
  `android/app/build.gradle.kts`; `docs/OWNERSHIP.md` was regenerated.

### Fixed

- **Lot A — memory and data robustness**:
  - `runtime/rom_extract.c`: BLZ output zeroed, compressed overlay length
    bounded to its ROM file, extracted files written via temporary + fsync +
    atomic rename (Windows uses `MoveFileExA` replace).
  - `runtime/session.c`: 32 MiB message cap with overflow-safe parsing,
    checked allocations and queue errors, peers closed cleanly on malformed
    or oversized frames, host refuses a fifth player safely, `M_PONG` accepts
    the host side (`index == 0`), and shared network/UI state is atomic.
  - `runtime/card.c`: out-of-memory boot backup handled, flush propagates
    write/close failures before clearing the dirty flag, erase bounded to
    the logical save size.
  - `runtime/snapshot.c`: snapshots fsync before rename; an undo snapshot
    that fails or times out cancels the load instead of proceeding without
    its safety copy.
  - `runtime/gl_render.c`: framebuffer read helpers reject bad sizes and
    failed allocations; screenshot/dump callers handle NULL.
  - Android `LauncherActivity`: ROM copies land in a temporary and rename
    only when complete (the previous ROM is kept on failure), `prepared()`
    checks both ARM cores and the overlay table, prepare catches all runtime
    failures, and source-asset extraction refuses Zip Slip paths and writes
    atomically.
- **Lot B — robustness, limits and UI hardening**:
  - `runtime/frontend_sdl.c`: settings, widescreen rules and reports are
    written through temporary files + fsync + atomic rename (`write_file_atomic`),
    screenshots and F12 capture the second window as well as overlays, `_99`
    name collisions use a 1,000,000-step suffix search, skin and rule files
    are bounded and validated, touch/hover coordinates use drawable DPI, and
    `layout_window_keep` preserves the window zoom.
  - `runtime/chat.c`: safe growth/allocation, bounded tab width and text
    fitting.
  - `runtime/menu_ingame.c`, `runtime/menu_win32.c`, `runtime/menu_macos.m`:
    menu rows/columns and submenu stacks grow without fixed 40/8-item
    overflow; `runtime/controls.c`, `runtime/saveslots.c`, `runtime/battle_log.c`:
    atomic saves, boot path sync and collision-safe log/file names.
  - `runtime/gl_render.c`, `runtime/text_hd_glyphs.c/.h`: HD font cache reset
    on compose/LCD/mask changes so stale font state cannot leak across
    renderer resets.
  - Android `DQIXActivity`: HD fonts are streamed with SHA-256 comparison,
    copied via temporary + rename, and asset names are path-checked.
  - `tools/launcher/launcher.cpp`: minimum window size, HiDPI style/font
    scaling, cleaned-up `--preview` workspace/state, resettable workspace
    field, and keyboard-navigable InvisibleButton controls with a visible
    focus ring and no global Enter shortcut.
  - `tools/options_model.py`: reads the split `settings_write` helper when
    checking option keys.
- **Lot C — races, leaks and defensive bounds**:
  - `runtime/text_hd.c`: shadow lookup uses a per-frame per-engine hash
    index instead of a quadratic scan, with a linear fallback.
  - `runtime/gl_render.c`: `pack_scan` rejects truncated paths and texture
    dump failures no longer mark the texture as dumped (allocation checked).
  - `runtime/mod_hud.c/.h`, `runtime/frontend_sdl.c`: keyboard/controller
    navigation for the battle overlay, focus feedback, and a lower bound on
    enemy sprite width.
  - `runtime/mod_cheatcore.h`, `runtime/mod_cheatmenu.c`: host-follow and
    host-on flags use atomics, `S_CHOICE` releases its member list,
    state save is atomic with error checks, catalog/state allocations are
    checked, and the missing-catalog message names the platform's build
    script.
  - `runtime/air.c`: input index and shared-memory pointer validation,
    atomic `gone` transitions and owner-only `shm_unlink` cleanup.

### Documentation

- `CONTEXT.md` and `tools/CONTEXT.md` now name `rom/dq9.nds` (the renamed
  default local ROM); the golden harness default already matched.
- `README.md` was reorganized into a shorter, player-first guide covering
  downloads, features, controls, online play, privacy, troubleshooting, and
  development, with the single release channel and Android download.
- Detailed decompilation credits and third-party notices moved to
  `docs/CREDITS.md`.
- `docs/images/` was reduced to a single screenshot:
  `docs/images/enhanced-6.jpg`.
- `docs/REVIEW.md` and `docs/PERF.md` record the Lot A–C audit findings,
  fixed items and the limits of what could be verified locally.
