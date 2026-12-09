#!/usr/bin/env python3
"""Declare who owns each path, and check the tree against that declaration.

M5's ownership map: every tracked path belongs to exactly one category.

  upstream        consumed from the base project; edits must be additive,
                  marked and listed here (or moved to `shared`)
  shared          a base-project file this fork edits on purpose; the only
                  files allowed to conflict during an upstream sync
  fork            this fork's own files; upstream has no equivalent
  deleted-upstream  deliberately removed; must never come back

The rules are ordered: the first pattern that matches a path wins, so the
most specific rule is written first. `python3 tools/ownership.py` checks that
every tracked path is covered and that a deleted path is absent;
`python3 tools/ownership.py --write` regenerates docs/OWNERSHIP.md.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOC = ROOT / "docs/OWNERSHIP.md"

CATEGORIES = ("upstream", "shared", "fork", "deleted-upstream")

# (pattern, category, note). First match wins: keep specific rules above the
# per-directory catch-alls.
RULES: list[tuple[str, str, str]] = [
    # deliberately deleted upstream (M1 cleanup): must never return
    ("tools/build-game.sh", "deleted-upstream", "former shell build script, replaced by the root Makefile"),
    ("packaging/linux/**", "deleted-upstream", "former AppImage packaging"),
    ("docs/LINUX-APPIMAGE.md", "deleted-upstream", "former AppImage documentation"),
    (".github/workflows/*appimage*", "deleted-upstream", "former AppImage workflow"),
    ("ROADMAP.md", "deleted-upstream", "upstream roadmap removed: this fork plans by milestones (MILESTONES.md), so it must not come back"),

    # this fork's own files
    ("MILESTONES.md", "fork", "the port plan and evidence log"),
    ("session_handoff.md", "fork", "launcher UI/UX session handoff: the Continue-button diagnosis, what is done, what remains"),
    ("docs/PORTS.md", "fork", "the DQ9Recompiled feature map: what gets ported, in which wave, what is struck with a dated reason (the port plan's M1)"),
    ("runtime/skip_intros.c", "fork", "skip intros (the port plan's M1): the wrap around the game's own boot sequence, steering it onto the soft-reset path past the logos and the opening movie"),
    ("runtime/skip_intros.h", "fork", "skip intros' API (the port plan's M1)"),
    ("tests/skip_intros/**", "fork", "skip intros' proof harness: what the wrap writes and when, off versus on, and the measured cost (the port plan's M1)"),
    ("runtime/skip_text.c", "fork", "skip text (M2): the wrap around the message manager's print step, advancing the character accumulator while B is held"),
    ("runtime/skip_text.h", "fork", "skip text's API (M2)"),
    ("runtime/gathering_spots.c", "fork", "keep gathering spots (M2): the wrap around the emptying call after a Continue, skipped when on (the callee's sole caller is the proof)"),
    ("runtime/gathering_spots.h", "fork", "keep gathering spots' API (M2)"),
    ("runtime/canvass_exchange.c", "fork", "tag-mode exchange grace (M2): the wrap around the all-sent checker, holding the answer six calls at the two canvass sites"),
    ("runtime/canvass_exchange.h", "fork", "the exchange grace's API (M2)"),
    ("tests/convenience/**", "fork", "the M2 ports' proof harness: skip text, gathering spots and the exchange grace - behaviour and measured cost"),
    ("runtime/battle_mult.c", "fork", "battle multipliers (M3): the five wraps - damage (the executor's call), rewards, the gold share, and the RNG and percentage roller gated on the drop rolls - arbitrated onto the cheats mailbox"),
    ("runtime/battle_mult.h", "fork", "the battle multipliers' API (M3)"),
    ("runtime/zoom_indoors.c", "fork", "zoom indoors (M3): the wrap around the flight starter, clearing the ceiling flag at the under-a-roof call - the outdoor branch's own call"),
    ("runtime/zoom_indoors.h", "fork", "zoom indoors' API (M3)"),
    ("runtime/billboard_quads.c", "fork", "billboard quads (M3): the wraps around the BBY node and shape commands, straightening the one slanted quad a billboard shape draws"),
    ("runtime/billboard_quads.h", "fork", "billboard quads' API (M3)"),
    ("tests/datawave/**", "fork", "the M3 ports' proof harness: the battle multipliers, zoom indoors and billboard quads - behaviour and measured cost"),
    ("runtime/camera_zoom.c", "fork", "camera zoom (M4): the wraps around the projection builder's call (the dolly and the near plane), the scene camera's apply (the restore) and the per-frame fog call (the resample), with the scene gates and the wheel/stick distance"),
    ("runtime/camera_zoom.h", "fork", "camera zoom's API (M4)"),
    ("tests/camerawave/**", "fork", "the M4 port's proof harness: the dolly, the near plane, the fog resample invariant, the scene gates and the measured cost"),
    ("runtime/fast_forward.c", "fork", "fast forward speed (M5): the cap (x2/x3/x4 in 3D scenes, default no limit) and the VBlank wrap that samples the scene on the guest's own thread"),
    ("runtime/fast_forward.h", "fork", "fast forward speed's API (M5)"),
    ("runtime/frame_rate.c", "fork", "60 FPS (M5): the wraps on the VBlank handler (the count the main loop waits on) and the float-to-int (the battle's slow motion) - the guest's own wait lifted, no overclock needed"),
    ("runtime/frame_rate.h", "fork", "60 FPS's API (M5)"),
    ("tests/speedwave/**", "fork", "the M5 ports' proof harness: the scene the cap holds in, the speed settings, the slow-motion gate and the measured cost"),
    ("runtime/second_screen.c", "fork", "the 2nd-screen overlay port, the exact half (M6): the wrap on G3_SwapBuffers reading the battle's own panel records once per presented frame, published for the widescreen battle HUD"),
    ("runtime/second_screen.h", "fork", "the exact battle-HUD read's API (M6)"),
    ("runtime/text_box.c", "fork", "UI size (M6): the wraps on the 3D message and choice windows - the push, the centre-anchored scale and the pop, the game's own GX commands - and the choice touch state the frontend maps back through"),
    ("runtime/text_box.h", "fork", "UI size's API (M6)"),
    ("runtime/language.c", "fork", "the language hot-switch (M6): the firmware mirror's language bits, and the session text tables reloaded through the game's own loader, called by address from the G3_SwapBuffers wrap at a pass boundary"),
    ("runtime/language.h", "fork", "the language hot-switch's API (M6)"),
    ("tests/displaywave/**", "fork", "the M6 ports' proof harness: the panel records, the fixed-size windows and their GX writes, the hot-switch's reload dance, and the measured costs"),
    ("runtime/coro.h", "upstream", "the coroutine primitive the game's threads ride on; M7 adds the aarch64 switch branch (bionic has no makecontext) - additive, marked, declarations only: the asm lives once in runtime/coro_aarch64.c, since asm at header scope was one definition per includer and the Android payload's link caught the duplicate"),
    ("runtime/coro_aarch64.c", "fork", "the aarch64 switch's one definition (M7): the naked switcher and the entry trampoline, emitted only on Android arm64 - the desktop paths take fiber or ucontext and this file compiles to nothing on them"),
    ("runtime/session.c", "upstream", "the session net; M7 adds aarch64 coroutine branches beside the fiber and ucontext ones - additive, marked, bionic has no makecontext"),
    ("runtime/exe_main.c", "upstream", "the entry; M7 adds the Android entry (SDL_main, the app folder, the no-ROM message box), M8 re-aims the message at the launcher (the app's own first screen) - additive, marked"),
    ("android/**", "fork", "the Gradle launcher APK project (M7), after DQ9Recompiled's android (MIT, attribution in android/NOTICE): the manifest, the SDL2 activity wrapper, the packaging - no ROM ever in it"),
    ("tests/coro/**", "fork", "the coroutine switch's proof harness (M7): the callee-saved set across a thousand switches, and switching inside nested calls - built for aarch64 and run under qemu by the Android CI job"),
    ("runtime/interp.c", "upstream", "the ARMv5TE interpreter; M8 adds its timing (the per-instruction cycle estimate into the same counters the generated code feeds, and the budget hand-over between instructions) - additive, marked, the generated code's own accounting was always the spec"),
    ("runtime/rom_extract.c", "fork", "the build's own ROM extractor in C (M8): the port of tools/extract_rom.py, byte for byte (the equivalence test), with the header check of tools/check-rom.py - the Android launcher's on-device prepare, no PC, no Python"),
    ("runtime/rom_extract.h", "fork", "the C extractor's API (M8)"),
    ("runtime/android_launcher.c", "fork", "the Android launcher's JNI surface (M8): LauncherActivity's prepareWorkspace into the payload's own extractor - emitted only on Android, nothing on the desktop (the desktop's prepare is BUILD.sh and its Python)"),
    ("runtime/android_log.c", "fork", "the phone's own console (the M8 follow-through): Android drops the native stdout and stderr into /dev/null, so the run writes its own last-run.log - the crash line before the tombstone, the kept last-run-crash.log, the logcat mirror, SIGPIPE ignored - the file the launcher's \"Export the log\" sends wherever the player wants it"),
    ("runtime/android_log.h", "fork", "the device log's header (the M8 follow-through): the three calls on Android, static no-ops on the desktop (the platform file's own shape, android_launcher.c's)"),
    ("runtime/glsl_es.c", "fork", "GLSL 330 -> ES 300 (the M8 follow-through's GL pass): the first device Play crashed asking Android for a desktop GL context - the request is frontend_sdl.c's ES 3.2, and this translates the renderer's own shader sources at load (the version line, the default precision, noperspective gone), one pure function held by tests/packaging/test_gles_pass.py and compiled by glslangValidator in CI"),
    ("runtime/glsl_es.h", "fork", "the ES pass's API (the M8 follow-through's GL pass)"),
    ("tests/gles_pass/**", "fork", "the ES pass's driver (the M8 follow-through's GL pass): stdin to the real glsl_es300, stdout the translation - the suite feeds it every one of gl_render.c's own shaders"),
    ("tests/rom_extract/**", "fork", "the C extractor's equivalence proof (M8): a synthetic ROM (the public NDS format, built by the test itself - never a real one, the first non-negotiable) through the C and the Python extractors, the trees compared byte for byte"),
    ("tests/interp/**", "fork", "the interpreter's timing proof (M8): the loop's exact cost, the failed conditional's counted cycle, both CPUs' counters and horizons - the all-interpreted Android game cannot pass time without it"),
    ("runtime/threads_hle.c", "fork", "native dispatch registry for Nitro SDK OSContext save/load and IRQ thread switches on both CPUs; supplies the Android template's missing generated HLE entries with USA/EU address selection"),
    ("runtime/threads_hle.h", "fork", "the native Nitro SDK thread HLE lookup API"),
    ("tests/threads_hle/**", "fork", "production-dispatch proof for the Android template: empty tables, all six ARM9/ARM7 HLE addresses in USA/EU, direct calls, and a size-zero interpreted-entry override"),
    (".github/workflows/bot-android-ci.yml", "fork", "isolated bot branch CI: Android arm64 with QEMU HLE/interpreter checks and APK, plus Linux x86_64 tests and launcher; selected only for bot-android"),
    (".github/workflows/android-ci.yml", "fork", "the Android CI job (M7): SDL2 for arm64, the runtime compiled for aarch64, the coro switch under qemu, the payload link and the APK assemble - no ROM, as everywhere here; M8: the source asset rides into the APK (make android-source), the launcher's own shape"),
    ("runtime/stub_game.c", "fork", "the APK template's empty game surface (M7): the tables and hook-chain advances the runtime imports from the generated code, defined empty - the Android job's payload links it, so the template starts and explains itself on a device instead of dying inside its own load (the owner's first install caught that); build.mk filters it from every ROM build"),
    ("cheats/codes/multiplier-*.txt", "fork", "the battle multipliers' live cheats (M3): the mailbox switch writes, one entry point - the arbitration record is docs/PORTS.md's"),
    ("runtime/journal.c", "fork", "the Journal: quests, party, alchemy and items read out of the save and the cartridge (M4.1)"),
    ("runtime/journal.h", "fork", "the Journal's API (M4.1)"),
    ("runtime/safe_save.c", "fork", "safer saves: the atomic write, the rolling copies, the autosave's quiet rule (M4.4)"),
    ("runtime/safe_save.h", "fork", "safer saves' API (M4.4)"),
    ("tests/journal/**", "fork", "the Journal's proof harness: a crafted save, a crafted ROM, a scripted window (M4.1)"),
    ("tests/saves/**", "fork", "safer saves' proof harness: atomicity, rotation, quiet rule, measured cost (M4.4)"),
    ("docs/MAP.md", "fork", "map of the recompiled game (M4)"),
    ("docs/map-index.json", "fork", "generated machine-readable map (M4)"),
    ("docs/OPTIONS.md", "fork", "generated options table (M3)"),
    ("docs/options.json", "fork", "single declaration of every enhancement (M3)"),
    ("docs/PERF.md", "fork", "measured performance plan (M1)"),
    ("docs/REVIEW.md", "fork", "core code review (M1)"),
    ("docs/OWNERSHIP.md", "fork", "generated by tools/ownership.py (M5)"),
    ("docs/RELEASE.md", "fork", "release artifact audit and CI budgets (M5)"),
    ("docs/UPSTREAM-SYNC.md", "fork", "sync procedure for this branch"),
    ("tests/packaging/**", "fork", "packaging, contract and policy checks"),
    ("tests/golden/**", "fork", "golden corpus harness (M3)"),
    ("tests/relay_bench/**", "fork", "relay message-rate benchmark (M2)"),
    ("tests/relay_tls/**", "fork", "relay TLS harness"),
    ("tools/map_index.py", "fork", "map index generator (M4)"),
    ("tools/options_model.py", "fork", "options model check and generator (M3)"),
    ("tools/ownership.py", "fork", "ownership map check and generator (M5)"),
    (".github/workflows/checks.yml", "fork", "fast required checks on every push (M5)"),
    (".github/workflows/rakmahefa_matrix.yml", "fork", "this fork's own CI: Linux x86_64 with the portable payload (M5)"),

    # base-project files edited on purpose: the allowed conflict set
    ("Makefile", "shared", "root targets; this fork adds test/options/map/golden/release, M7: android-sdl2 (SDL2 for arm64) and android (the payload as the shared library the SDL2 activity calls), and M8: android-source (the source asset the APK carries)"),
    ("README.md", "shared", "player documentation; this fork adds options and download notes"),
    (".gitignore", "shared", "this fork ignores the golden corpus and build output, and M8: the APK's source asset (make android-source's output, never tracked)"),
    (".github/workflows/linux-release.yml", "shared", "launcher + payload release; this fork splits build from checks"),
    ("tools/launcher/package.py", "shared", "release archive; this fork makes it deterministic"),
    ("runtime/frontend_sdl.c", "shared", "settings and display reporting; additive KEEP list; M4: the journal/safe_saves settings keys, the Journal and Roll back commands, the autosave tick; M6: the battle_hud_exact/ui_size/language_hot_switch settings keys and menu rows, hud_update's exact-read branch, the choice-touch mapping at the feed site, the UI size frame publish"),
    ("runtime/menu_items.c", "shared", "in-game menu; additive smooth-shading item; M4: the Journal, Roll back and Safer saves items; M6: the Language switch-at-once, Battle HUD records and UI size rows"),
    ("runtime/menu.h", "shared", "menu-item ids; M4: the additive MI_JOURNAL, MI_SAVE_ROLLBACK, MI_SAVE_SAFE; M6: the additive MI_LANG_HOT, MI_BATTLE_HUD_EXACT, MI_UISIZE_SCALE"),
    ("runtime/card.c", "shared", "cartridge and save chip; M4: backup_flush's additive atomic branch when safer saves is on (the old write path is kept, option off = unchanged)"),
    ("runtime/mod_cheats.c", "shared",
     "the cheats mailbox: this fork ports its program-self check to macOS (dladdr + dyld image 0); upstream's own macOS CI is red on its main since the cheats landed (M5)"),
    ("runtime/relay.c", "shared", "relay client; this fork's edits are small and measured: the tests/relay_bench COALESCE_MS sweep knob and the ws_recv 16 MiB cap with realloc checks (REVIEW.md cycle 1) — moved to shared at the v36.5 merge (REVIEW.md cycle 2)"),
    ("runtime/relay_url.h", "shared", "the relay address; upstream sets theirs, this fork sets its own stance here (docs/RELEASE.md, cycle 2 M2): empty until this fork's own relay is deployed"),
    ("wrap.txt", "shared", "the wrap list; the port plan's hooks land in a delimited fork block at its top (docs/PORTS.md, M1) - upstream's own entries stay untouched, and the conflict surface is the block's markers only"),

    # base project, consumed as-is unless a rule above says otherwise
    ("cheats/**", "upstream", "cheat and Action Replay code data, applied at runtime by the cheats engine"),
    ("backdrops/**", "upstream", "menu, chargen and equip backdrop artwork"),
    ("runtime/**", "upstream", "game runtime (SDL frontend, GPU, sessions, Wi-Fi)"),
    ("recomp/**", "upstream", "ARM9/ARM7 recompiler"),
    ("config/**", "upstream", "public-domain decompilation symbol maps (USA)"),
    ("third_party/**", "upstream", "pinned libslirp and Dear ImGui"),
    ("fonts/**", "upstream", "bundled fonts and licenses"),
    ("skins/**", "upstream", "DS Lite console artwork"),
    ("wfc/**", "upstream", "downloaded-quest notes"),
    ("extras/**", "upstream", "optional extras notes"),
    ("release-notes/**", "upstream", "published release notes"),
    ("docs/TECHNICAL.md", "upstream", "the former README"),
    ("docs/CHEATS.md", "upstream", "cheats documentation"),
    ("docs/RESEARCH.md", "upstream", "research mode documentation"),
    ("docs/STATE.md", "upstream", "project history and nightly log"),
    ("docs/HD-TEXT.md", "upstream", "HD text design"),
    ("docs/MODS.md", "upstream", "mods documentation"),
    ("docs/images/**", "upstream", "README screenshots"),
    ("tests/semantics/run.py", "shared", "the semantic suite's harnesses; M8 adds the interp shim's g_cyc7 (the ARM7's counter, which interpreted instructions feed) and the head's budget stub resetting g_cyc (what arm9_sync itself does) - additive, marked"),
    ("tests/semantics/**", "upstream", "ARM/Thumb semantic tests"),
    ("tests/gpu3d/**", "upstream", "3D pipeline test"),
    ("tests/verify_decode.py", "upstream", "decoder check"),
    ("tools/make-release.py", "shared", "the release zips; this fork adds the Android product archive to the same set (--apk, M8): the launcher APK built at the tag, the install note and recomplauncher.json beside it"),
    ("tools/**", "upstream", "build, ROM and player-facing tools"),
    (".github/workflows/macos-ci.yml", "shared", "macOS recompiler and runtime build; this fork runs it on upstream-dev/dev (M5) and checks tools/play.sh after the build-game.sh deletion"),
    (".github/workflows/recomplauncher-zips.yml", "shared", "RecompLauncher zips for stable releases; M8 adds the Android one to the same upload (--apk): the launcher APK built at the tag, the payload and the source integrated in it - the two-download contract, one download on Android"),
    (".github/ISSUE_TEMPLATE/**", "upstream", "bug report template"),
    ("rom/README.txt", "upstream", "where the player's ROM goes"),
    ("START HERE.txt", "upstream", "player entry point"),
    ("Install Dragon Quest IX.bat", "upstream", "Windows setup wizard"),
    ("BUILD.bat", "upstream", "Windows one-click build"),
    ("BUILD.sh", "upstream", "Linux build script"),
    ("build-pc.bat", "upstream", "Windows runtime build"),
    ("build-windows.sh", "upstream", "Windows cross-build"),
    ("build.mk", "upstream", "object rules for the runtime and generated code; M7 adds the ANDROID=1 guards (bionic: -llog, TLS off - no host pkg-config against the NDK) - additive, marked"),
    ("recomp.bat", "upstream", "Windows recompiler entry"),
    ("recomplauncher.json", "upstream", "RecompLauncher build recipe"),
    ("LICENSE", "upstream", "GPL-3.0-or-later"),
    (".gitmodules", "upstream", "pinned ImGui submodule"),
    (".gitattributes", "upstream", "line-ending policy"),
    ("*.txt", "upstream", "top-level recompiler lists (hle, interpret, patches, tags, wrap)"),
]


def match(path: str, pattern: str) -> bool:
    """Match a repo path against a pattern where `**` spans directories."""
    return _match(path.split("/"), pattern.split("/"))


def _match(parts: list[str], pattern: list[str]) -> bool:
    if not pattern:
        return not parts
    head, rest = pattern[0], pattern[1:]
    if head == "**":
        for index in range(len(parts) + 1):
            if _match(parts[index:], rest):
                return True
        return False
    if not parts:
        return False
    if not _segment_match(parts[0], head):
        return False
    return _match(parts[1:], rest)


def _segment_match(value: str, pattern: str) -> bool:
    if pattern == "*":
        return True
    if "*" not in pattern:
        return value == pattern
    prefix, suffix = pattern.split("*", 1)
    if not value.startswith(prefix) or not value.endswith(suffix):
        return False
    return len(value) >= len(prefix) + len(suffix)


def tracked_paths() -> list[str]:
    result = subprocess.run(
        ["git", "ls-files", "-z"], cwd=ROOT, check=True, capture_output=True, text=True
    )
    return sorted(item for item in result.stdout.split("\0") if item)


def classify(path: str) -> tuple[str, str] | None:
    for pattern, category, note in RULES:
        if match(path, pattern):
            return category, pattern
    return None


def check(paths: list[str]) -> list[str]:
    problems: list[str] = []
    seen_patterns = [pattern for pattern, _, _ in RULES]
    duplicates = [pattern for pattern, count in Counter(seen_patterns).items() if count > 1]
    if duplicates:
        problems.append(f"duplicate rules: {sorted(duplicates)}")
    for pattern, category, _ in RULES:
        if category not in CATEGORIES:
            problems.append(f"unknown category {category!r} for {pattern!r}")
    for path in paths:
        if classify(path) is None:
            problems.append(f"no ownership rule covers {path}")
    for path in paths:
        if classify(path) and classify(path)[0] == "deleted-upstream":  # type: ignore[index]
            problems.append(f"deliberately deleted upstream path is back: {path}")
    if not (ROOT / "docs/OWNERSHIP.md").is_file():
        problems.append("docs/OWNERSHIP.md is missing; run tools/ownership.py --write")
    return problems


def render(paths: list[str]) -> str:
    counts = Counter(classify(path)[0] for path in paths if classify(path))  # type: ignore[index]
    lines = [
        "# Ownership map",
        "",
        "This is the M5 answer to \"is this ours?\". Every tracked path belongs to",
        "exactly one category, declared in `tools/ownership.py` and checked by",
        "`tests/packaging/test_upstream_policy.py`. Generated by",
        "`python3 tools/ownership.py --write`; edit the rules, not this file.",
        "",
        "| Category | Meaning | Paths |",
        "|---|---|---|",
        f"| `upstream` | consumed from the base project; edits must be additive, marked and listed here | {counts.get('upstream', 0)} |",
        f"| `shared` | base-project file this fork edits on purpose — the only files allowed to conflict in a sync | {counts.get('shared', 0)} |",
        f"| `fork` | this fork's own file; upstream has no equivalent | {counts.get('fork', 0)} |",
        f"| `deleted-upstream` | deliberately removed and must stay removed | {counts.get('deleted-upstream', 0)} tracked (none, by design; see below) |",
        f"| **total** | | **{sum(counts.values())}** |",
        "",
        "## Rules",
        "",
        "Rules are ordered; the first pattern that matches a path decides. A path",
        "with no match fails the check, as does a deleted path that returns.",
        "",
        "| Pattern | Category | Why |",
        "|---|---|---|",
    ]
    for pattern, category, note in RULES:
        lines.append(f"| `{pattern}` | `{category}` | {note} |")
    lines += [
        "",
        "## Deliberately deleted upstream",
        "",
        "These paths are recorded so the policy check can fail if they return:",
        "",
    ]
    lines += [
        f"- `{pattern}` — {note}"
        for pattern, category, note in RULES
        if category == "deleted-upstream"
    ]
    lines += [
        "",
        "## The conflict set",
        "",
        "Only `shared` paths may conflict during an upstream sync. A conflict in",
        "an `upstream` path is a design bug: move the change into a fork file, a",
        "wrapper target or a hook, or move the path to `shared` with its reason.",
        "The `deleted-upstream` rules keep the M1 cleanup from being undone.",
        "",
        "## Using the map",
        "",
        "- A bug report or a port cites the path's category before touching it.",
        "- A new fork file gets a rule in the same change, or the check fails.",
        "- `docs/UPSTREAM-SYNC.md` follows this map during the merge drill.",
        "",
    ]
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="regenerate docs/OWNERSHIP.md")
    args = parser.parse_args()

    paths = tracked_paths()
    if args.write:
        DOC.write_text(render(paths), encoding="utf-8")
        print(f"ownership: wrote {DOC.relative_to(ROOT)} ({len(paths)} tracked paths)")

    problems = check(paths)
    if problems:
        for problem in problems:
            print(f"ownership: {problem}", file=sys.stderr)
        return 1
    counts = Counter(classify(path)[0] for path in paths if classify(path))  # type: ignore[index]
    print(
        "ownership: ok — "
        + ", ".join(f"{counts[category]} {category}" for category in CATEGORIES)
        + f", {len(paths)} tracked paths"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
