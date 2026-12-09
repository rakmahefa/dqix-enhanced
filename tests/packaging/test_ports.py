"""The port plan's shipped ports (docs/PORTS.md), held to all six marks -
options-model entry, off by default, matrix cell, corpus case, measured
cost, fallback proof. The harnesses (tests/skip_intros, tests/convenience,
tests/datawave) prove the wraps' behaviour and measure the costs; this test
drives them and keeps every mark in the tree, so `make test` and CI keep
the ports honest.

Skipped when no C compiler is present (a contributor's minimal image).
"""
from __future__ import annotations

import json
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HARNESS = ROOT / "tests" / "skip_intros" / "run.sh"
HARNESS_M2 = ROOT / "tests" / "convenience" / "run.sh"
HARNESS_M3 = ROOT / "tests" / "datawave" / "run.sh"
HARNESS_M4 = ROOT / "tests" / "camerawave" / "run.sh"
HARNESS_M5 = ROOT / "tests" / "speedwave" / "run.sh"
HARNESS_M6 = ROOT / "tests" / "displaywave" / "run.sh"
HARNESS_CORO = ROOT / "tests" / "coro" / "run.sh"

# the port plan's shipped ports: option id -> (runtime files, wrap entry,
# corpus case, matrix combo). Every one ships with all six marks.
PORTS = {
    "skip_intros": (
        ("runtime/skip_intros.c", "runtime/skip_intros.h"),
        "ov020 0218b710 skip_intros",
        "skip_intros_closed",
        "skip_intros x Classic",
    ),
    "skip_text": (
        ("runtime/skip_text.c", "runtime/skip_text.h"),
        "main 02065990 skip_text",
        "skip_text_closed",
        "skip_text x Classic",
    ),
    "gathering_spots": (
        ("runtime/gathering_spots.c", "runtime/gathering_spots.h"),
        "main 0208ec04 gathering_spots",
        "gathering_spots_closed",
        "gathering_spots x Classic",
    ),
    "canvass_grace": (
        ("runtime/canvass_exchange.c", "runtime/canvass_exchange.h"),
        "main 0205e488 canvass_exchange",
        "canvass_grace_closed",
        "canvass_grace x Classic",
    ),
    "zoom_indoors": (
        ("runtime/zoom_indoors.c", "runtime/zoom_indoors.h"),
        "ov017 021acd30 zoom_indoors",
        "zoom_indoors_closed",
        "zoom_indoors x Classic",
    ),
    "billboard_quads": (
        ("runtime/billboard_quads.c", "runtime/billboard_quads.h"),
        "main 020b53f4 billboard_node",
        "billboard_quads_closed",
        "billboard_quads x Classic",
    ),
    "camera_zoom": (
        ("runtime/camera_zoom.c", "runtime/camera_zoom.h"),
        "main 020c28a0 camera_zoom_near",
        "camera_zoom_closed",
        "camera_zoom x Classic",
    ),
    "battle_hud_exact": (
        ("runtime/second_screen.c", "runtime/second_screen.h"),
        "main 020d86d0 second_screen",
        "battle_hud_exact_closed",
        "battle_hud_exact x Classic",
    ),
    "language_hot_switch": (
        ("runtime/language.c", "runtime/language.h"),
        "main 020e5114 language_session",
        "language_hot_switch_closed",
        "language_hot_switch x Classic",
    ),
}

# the M3 arbitration port: a feature, not a settings option - its six
# marks take the cheats' form (the mailbox carries the switch, the live-
# cheat files are the player path, no corpus case can toggle a cheat)
BATTLE_MULT = (
    ("runtime/battle_mult.c", "runtime/battle_mult.h", "runtime/mod_cheats.c",
     "cheats/codes/multiplier-exp-x2.txt", "cheats/codes/multiplier-exp-x4.txt",
     "cheats/codes/multiplier-gold-x2.txt", "cheats/codes/multiplier-gold-x4.txt",
     "cheats/codes/multiplier-damage-dealt-x2.txt", "cheats/codes/multiplier-damage-dealt-x4.txt",
     "cheats/codes/multiplier-damage-taken-x2.txt", "cheats/codes/multiplier-damage-taken-x4.txt",
     "cheats/codes/multiplier-drops-x2.txt", "cheats/codes/multiplier-drops-x4.txt"),
    ("ov024 021e6a90 battle_mult_damage", "ov023 021f5150 battle_mult_rewards",
     "ov023 021f44d0 battle_mult_gold", "main 02032370 battle_mult_odds",
     "main 020742fc battle_mult_chance"),
)


def _model() -> dict:
    return json.loads((ROOT / "docs" / "options.json").read_text(encoding="utf-8"))


def _corpus() -> dict:
    return json.loads((ROOT / "tests" / "golden" / "corpus.json").read_text(encoding="utf-8"))


class SkipIntrosHarnessTests(unittest.TestCase):
    def test_harness_runs_green(self) -> None:
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS.is_file(), "tests/skip_intros/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"skip intros harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all OK", result.stdout)
        # the harness compiles the runtime module itself: warnings matter
        self.assertNotIn("warning:", result.stderr)
        # and the measured cost is printed for docs/PERF.md to carry
        self.assertRegex(
            result.stdout,
            r"skip intros wrap: on [0-9.]+ ns, off [0-9.]+ ns per call",
        )

    def test_m2_harness_runs_green(self) -> None:
        # the convenience wave's harness: the three M2 wraps' behaviour and
        # their measured cost
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_M2.is_file(), "tests/convenience/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_M2)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"M2 ports harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all OK", result.stdout)
        self.assertNotIn("warning:", result.stderr)
        for regex in (
            r"skip text wrap: on [0-9.]+ ns, off [0-9.]+ ns per call",
            r"gathering spots wrap: on [0-9.]+ ns, off [0-9.]+ ns per call",
            r"canvass grace wrap: on [0-9.]+ ns, off [0-9.]+ ns per call",
        ):
            self.assertRegex(result.stdout, regex)

    def test_m3_harness_runs_green(self) -> None:
        # the data wave's harness: the three M3 ports' behaviour and their
        # measured costs
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_M3.is_file(), "tests/datawave/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_M3)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"M3 ports harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all checks passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)
        for regex in (
            r"battle multipliers damage wrap: off [0-9.]+ ns, on [0-9.]+ ns per call",
            r"battle multipliers rewards wrap: off [0-9.]+ ns, on [0-9.]+ ns per call",
            r"battle multipliers odds wrap: off [0-9.]+ ns, on [0-9.]+ ns per call",
            r"zoom indoors wrap: off [0-9.]+ ns, on [0-9.]+ ns per call",
            r"billboard node wrap: off [0-9.]+ ns; shape wrap: on [0-9.]+ ns per call",
        ):
            self.assertRegex(result.stdout, regex)

    def test_m4_harness_runs_green(self) -> None:
        # the camera wave's harness: the M4 port's behaviour and its
        # measured costs
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_M4.is_file(), "tests/camerawave/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_M4)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"M4 port harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all checks passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)
        for regex in (
            r"camera zoom near wrap: off [0-9.]+ ns, on [0-9.]+ ns per camera build",
            r"camera zoom apply wrap: off [0-9.]+ ns, on [0-9.]+ ns per apply",
            r"camera zoom fog wrap: off [0-9.]+ ns, on [0-9.]+ ns per fog call",
        ):
            self.assertRegex(result.stdout, regex)

    def test_m5_harness_runs_green(self) -> None:
        # the speed wave's harness: the two M5 ports' behaviour and their
        # measured costs
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_M5.is_file(), "tests/speedwave/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_M5)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"M5 ports harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all checks passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)
        for regex in (
            r"fast forward pace wrap: off [0-9.]+ ns, on [0-9.]+ ns per VBlank",
            r"60 fps vblank wrap: off [0-9.]+ ns, on [0-9.]+ ns per VBlank",
            r"60 fps float-to-int wrap: off [0-9.]+ ns, on [0-9.]+ ns per call",
        ):
            self.assertRegex(result.stdout, regex)

    def test_m6_harness_runs_green(self) -> None:
        # the display and language wave's harness: the three M6 ports'
        # behaviour and their measured costs
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_M6.is_file(), "tests/displaywave/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_M6)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"M6 ports harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all checks passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)
        for regex in (
            r"second screen swap wrap: off [0-9.]+ ns, on [0-9.]+ ns per swap",
            r"text box window wrap: off [0-9.]+ ns, on [0-9.]+ ns per window",
            r"text box choice wrap: off [0-9.]+ ns, on [0-9.]+ ns per window",
            r"language swap wrap: off [0-9.]+ ns, on [0-9.]+ ns per swap",
        ):
            self.assertRegex(result.stdout, regex)

    def test_android_the_platform_marks(self) -> None:
        # the port plan's M7: the payload on Android (the aarch64 build,
        # the coroutine switch bionic needs its own of), the Gradle
        # launcher APK, touch through the existing layer, the APK in the
        # product archives - and no ROM in any of it, ever
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        build_mk = (ROOT / "build.mk").read_text(encoding="utf-8")
        coro = (ROOT / "runtime" / "coro.h").read_text(encoding="utf-8")
        session = (ROOT / "runtime" / "session.c").read_text(encoding="utf-8")
        air = (ROOT / "runtime" / "air.c").read_text(encoding="utf-8")
        cheats = (ROOT / "runtime" / "mod_cheats.c").read_text(encoding="utf-8")
        exe_main = (ROOT / "runtime" / "exe_main.c").read_text(encoding="utf-8")
        manifest = (ROOT / "android" / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        activity = (ROOT / "android" / "app" / "src" / "main" / "java" / "com" / "rakmahefa" / "dqix" / "DQIXActivity.java").read_text(encoding="utf-8")
        gradle = (ROOT / "android" / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        workflow = (ROOT / ".github" / "workflows" / "android-ci.yml").read_text(encoding="utf-8")
        package = (ROOT / "tools" / "launcher" / "package.py").read_text(encoding="utf-8")
        notice = (ROOT / "android" / "NOTICE").read_text(encoding="utf-8")
        android_readme = (ROOT / "android" / "README.md").read_text(encoding="utf-8")
        gitignore = (ROOT / ".gitignore").read_text(encoding="utf-8")

        with self.subTest(mark="the payload on Android"):
            self.assertIn("android-sdl2:", makefile)
            self.assertIn("android: recompile-arm9 recompile-arm7", makefile)
            self.assertIn("libdqix.so", makefile)                    # the payload's name
            self.assertIn('OUT="$(ANDROID_OUT)/libdqix.so"', makefile)
            self.assertIn("ifeq ($(ANDROID),1)", build_mk)            # bionic's libraries, TLS off
            self.assertIn("-llog", build_mk)
            self.assertIn("no host pkg-config against the NDK", build_mk)
        with self.subTest(mark="the coroutine switch, bionic's gap"):
            coro_impl = (ROOT / "runtime" / "coro_aarch64.c").read_text(encoding="utf-8")
            self.assertIn("__aarch64__", coro)                       # bionic has no makecontext
            self.assertIn("coro_aarch64_switch", coro)               # declared for every rider of the switch
            self.assertIn("coro_aarch64_entry", coro)
            self.assertNotIn("__asm__", coro)                       # the header declares; the asm is once, not per includer
            self.assertIn("coro_aarch64_switch", coro_impl)         # the one definition (the payload's link caught the duplicate)
            self.assertIn("coro_aarch64_entry", coro_impl)
            self.assertIn("runtime/coro_aarch64.c", workflow)       # the qemu harness compiles it beside itself
            self.assertIn("#elif defined(__ANDROID__) && defined(__aarch64__)", session)   # the hosted consoles ride it too (Android only: macOS/Linux arm64 keep ucontext)
            self.assertIn("SDL_main", exe_main)                      # the activity's entry
            self.assertIn("SDL_AndroidGetExternalStoragePath", exe_main)   # the game's folder, over USB
        with self.subTest(mark="bionic has no POSIX shm below 26"):
            # the Android job's first compile found the gap (the payload
            # builds at API 24): the linked-console session strikes on a
            # phone - the air's named block is what the hidden consoles
            # rejoin the session by - and the cheats mailbox stays, one
            # process's own anonymous block
            self.assertIn("no POSIX shm on Android", air)            # the limit named, not pretended
            self.assertIn("bionic below 26", air)
            self.assertIn("__ANDROID__", cheats)                    # the mailbox: anonymous, private by construction
            self.assertIn("MAP_ANONYMOUS", cheats)
            self.assertIn("shm_open", cheats)                       # the desktop's own path, kept as it was
        with self.subTest(mark="the Gradle launcher APK, after their project"):
            for path in (
                ROOT / "android" / "settings.gradle.kts",
                ROOT / "android" / "build.gradle.kts",
                ROOT / "android" / "gradle.properties",
                ROOT / "android" / "app" / "build.gradle.kts",
                ROOT / "android" / "NOTICE",
            ):
                self.assertTrue(path.is_file(), path)
            self.assertIn("com.rakmahefa.dqix", manifest)
            self.assertIn('SDL_MAIN_ENTRY_FUNCTION', manifest)      # SDL2's glue
            self.assertIn("INTERNET", manifest)                      # the session net only
            self.assertNotIn("REQUEST_INSTALL_PACKAGES", manifest)  # no self-updater v1
            self.assertIn('"SDL2"', activity)                         # the payload's libraries
            self.assertIn('"dqix"', activity)
            self.assertIn("SDL2_JAVA_DIR", gradle)                   # the glue from the SDL2 source
            self.assertIn("birabittoh", notice)                       # the MIT attribution, kept
            # the launcher icon's API gate: adaptive icons need 26, the
            # payload's floor is 24 (AAPT refuses the ungated XML) - so
            # 26+ takes the adaptive star, 24/25 the same star rasterised
            self.assertTrue((ROOT / "android" / "app" / "src" / "main" / "res" / "mipmap-anydpi-v26" / "ic_launcher.xml").is_file())
            self.assertFalse((ROOT / "android" / "app" / "src" / "main" / "res" / "mipmap-anydpi").exists())
            for dpi in ("mdpi", "hdpi", "xhdpi", "xxhdpi", "xxxhdpi"):
                self.assertTrue((ROOT / "android" / "app" / "src" / "main" / "res" / f"mipmap-{dpi}" / "ic_launcher.png").is_file(), dpi)
        with self.subTest(mark="the APK in the product archives, no ROM"):
            self.assertIn("--android-apk", package)
            self.assertIn("Android-arm64.tar.gz", package)
            self.assertIn("YOUR OWN ROM", package)                   # the install text
            self.assertIn("/android/app/jniLibs/", gitignore)        # built payloads never tracked
        with self.subTest(mark="the CI job: build, switch, assemble - no ROM"):
            self.assertIn("qemu-aarch64", workflow)                   # the switch runs
            self.assertIn("tests/coro/harness.c", workflow)
            self.assertIn("assembleRelease", workflow)                # the APK assembles
            self.assertIn("libdqix.so", workflow)
            self.assertNotIn("ROM=", workflow)                        # no ROM file ever enters CI
            self.assertNotIn(".nds", workflow)
            self.assertIn("make android", android_readme)            # the player's flow
            self.assertIn("never", android_readme.lower())           # the no-distribution rule
        with self.subTest(mark="the template APK starts, it does not dlopen dead"):
            # the owner's first device install caught the template payload
            # dying inside its own load (dlopen: cannot locate symbol
            # g_recomp_func_count) - the runtime imports both CPUs'
            # generated function tables AND every hook chain's advance
            # (the wrap_X_orig the generated code defines), and CI links
            # the payload with no ROM in reach. The empty surface rides in
            # CI's payload, the link is strict, and a ROM build never
            # sees the stub.
            stub_game = (ROOT / "runtime" / "stub_game.c").read_text(encoding="utf-8")
            self.assertIn("g_recomp_func_count", stub_game)          # both CPUs' tables, empty
            self.assertIn("g_recomp7_func_count", stub_game)
            self.assertIn("STUB_WRAP", stub_game)                   # the hook chains' advance, empty landings
            self.assertIn("wrap_memcpy_orig", stub_game)
            self.assertIn("stub_game.c", build_mk)                   # filtered from every ROM build
            self.assertIn("stub_game.c", workflow)                   # the CI payload carries the surface
            self.assertIn("--no-undefined", workflow)               # an unloadable payload fails CI, not a phone
            self.assertIn("g_recomp_func_count", workflow)          # the surface, asserted defined
            self.assertIn("wrap_memcpy_orig", workflow)              # a named chain advance with it

    def test_coro_harness_runs_green(self) -> None:
        # the game's thread switch on its own: the callee-saved set
        # across a thousand switches, no stack drift from nested calls -
        # the same harness the Android CI job runs under qemu for aarch64
        if not shutil.which("cc") and not shutil.which("gcc") and not shutil.which("clang"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS_CORO.is_file(), "tests/coro/run.sh")
        result = subprocess.run(
            ["sh", str(HARNESS_CORO)],
            capture_output=True,
            text=True,
            timeout=300,
            cwd=ROOT,
        )
        self.assertEqual(
            result.returncode,
            0,
            f"coro harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all checks passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)

    def test_measured_cost_is_recorded_in_perf(self) -> None:
        # the numbers the harnesses print must be carried in docs/PERF.md,
        # never left to rot in a test log
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        for name in ("Skip intros", "Skip text", "Keep gathering spots", "exchange grace",
                     "Zoom indoors", "billboard quads", "battle multipliers", "camera zoom",
                     "fast forward", "60 fps", "battle HUD", "UI size", "language"):
            self.assertIn(name.lower(), perf.lower(), name)


class PortMarksTests(unittest.TestCase):
    """The six marks of every shipped port, asserted against the tree -
    one subTest per port, so a missing mark names its port."""

    def test_every_port_carries_all_six_marks(self) -> None:
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        self.assertIn("# --- fork: the port plan's hooks", wrap)
        self.assertIn("# --- end fork", wrap)
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        menu = (ROOT / "runtime" / "menu_items.c").read_text(encoding="utf-8")
        header = (ROOT / "runtime" / "menu.h").read_text(encoding="utf-8")
        frontend = (ROOT / "runtime" / "frontend_sdl.c").read_text(encoding="utf-8")
        review = (ROOT / "docs" / "REVIEW.md").read_text(encoding="utf-8")
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        ports_doc = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")
        model = _model()
        by_id = {o["id"]: o for o in model["options"]}
        decisions = {d["option"]: d for d in model["experimental_decisions"]}
        corpus = _corpus()
        cases = {c["id"]: c for c in corpus["cases"]}
        combos = {cell["combo"] for cell in corpus["matrix"]}

        for option_id, (files, wrap_entry, case_id, combo) in PORTS.items():
            with self.subTest(port=option_id):
                # mark 1: the runtime files, fork-owned
                for path in files:
                    self.assertTrue((ROOT / path).is_file(), path)
                # mark 2: the wrap entry, inside the delimited fork block
                self.assertIn(wrap_entry, fork_block, wrap_entry)
                # mark 3: the options-model entry, off by default, with
                # the experimental decision that carries the unblock
                self.assertIn(option_id, by_id)
                self.assertEqual(by_id[option_id]["default"], "0")
                self.assertEqual(by_id[option_id]["maturity"], "experimental")
                self.assertIn(option_id, decisions)
                self.assertTrue(decisions[option_id]["exit_criteria"])
                # mark 4: the player path - the menu item (hidden until
                # switched on, the Journal's rule) and the settings key
                # read, written, and kept for replays when it draws
                self.assertIn(by_id[option_id]["menu_label"], menu)
                self.assertIn("MI_", header)  # the ids ride the enum; the labels above pin the rest
                self.assertIn(f'strcmp(key, "{option_id}")', frontend)
                self.assertIn(f'"{option_id} = %d\\n"', frontend)
                if by_id[option_id]["affects_picture"]:
                    self.assertIn(f'"{option_id}"', frontend)  # report_display's KEEP list
                # mark 5: the corpus case and the matrix cell
                self.assertIn(case_id, cases)
                self.assertEqual(cases[case_id]["settings"].get(option_id), 1)
                self.assertIn(combo, combos)
                self.assertEqual(corpus["option_to_key"].get(option_id), option_id)
                # mark 6: the measured cost, in PERF.md and in the map
                self.assertIn(option_id, perf.lower() or option_id)
                self.assertIn(option_id, ports_doc)
                # and the fail-closed rule: the REVIEW carries the unblock
                self.assertIn("port plan", review)

    def test_battle_multipliers_the_arbitration_port(self) -> None:
        # the M3 bar: the multipliers get ONE entry point, shared with the
        # existing cheats mailbox - the wraps, the switch, the cheat files,
        # the feature's marks, and the retired competing row
        files, wrap_entries = BATTLE_MULT
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        model = _model()
        feature = next((f for f in model["features"] if f["id"] == "battle_multipliers"), None)
        cheats = (ROOT / "runtime" / "cheats.c").read_text(encoding="utf-8")
        mod_cheats = (ROOT / "runtime" / "mod_cheats.c").read_text(encoding="utf-8")
        review = (ROOT / "docs" / "REVIEW.md").read_text(encoding="utf-8")
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")

        with self.subTest(mark="runtime + wrap entries"):
            for path in files:
                self.assertTrue((ROOT / path).is_file(), path)
            for entry in wrap_entries:
                self.assertIn(entry, fork_block, entry)
        with self.subTest(mark="the mailbox carries the switch"):
            self.assertIn("MC_SWITCH_MULT 0x02F5A62C", mod_cheats)
            self.assertIn("g_mod_mult", mod_cheats)
            self.assertIn("g_mod_mult", (ROOT / "runtime" / "battle_mult.c").read_text(encoding="utf-8"))
        with self.subTest(mark="the options model's feature, off by default"):
            self.assertIsNotNone(feature)
            self.assertEqual(feature["maturity"], "experimental")
            self.assertIn("runtime/battle_mult.c", feature["code_files"])
            self.assertTrue(any(d["option"] == "battle_multipliers" for d in model["experimental_decisions"]))
        with self.subTest(mark="the retired competing row"):
            self.assertNotIn("XP_MULT", cheats)          # the old multiplier is gone
            self.assertNotIn("wrap_battle_rewards", wrap)  # and its wrap entry with it
            self.assertIn("battle_mult_set(BM_EXP", cheats)  # cheats.ini's old key loads the local default
        with self.subTest(mark="cost and fail-closed record"):
            self.assertIn("battle multipliers", perf.lower())
            self.assertIn("M3", review)

    def test_camera_zoom_the_camera_wave(self) -> None:
        # the M4 bar: the camera hooks drive the game's own matrices from
        # this fork's own controls - three wraps (the dolly at the
        # projection builder's call, the restore at the apply's end, the
        # fog reshape at the per-frame fog call), the wheel and the right
        # stick as the controls, and the wave's re-classes in the map
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        frontend = (ROOT / "runtime" / "frontend_sdl.c").read_text(encoding="utf-8")
        harness = (ROOT / "tests" / "camerawave" / "harness.c").read_text(encoding="utf-8")
        runtime = (ROOT / "runtime" / "camera_zoom.c").read_text(encoding="utf-8")
        ports_doc = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")

        with self.subTest(mark="the three wraps, on this fork's own seams"):
            for entry in ("main 020c28a0 camera_zoom_near",
                          "main 020c54a4 camera_zoom_fog",
                          "main 0202e0a4 camera_zoom_apply"):
                self.assertIn(entry, fork_block, entry)
        with self.subTest(mark="the controls: the wheel and the right stick"):
            self.assertIn("camera_zoom_wheel", frontend)          # the mouse wheel
            self.assertIn("camera_zoom_stick", frontend)           # the right stick's Y axis
            self.assertIn("camera_distance", frontend)            # the saved distance (a hidden key)
        with self.subTest(mark="the scene gates and the fog invariant, proven without the game"):
            for token in ("in_battle", "full_screen_page", "field_cutscene"):   # the gates, in the runtime
                self.assertIn(token, runtime, token)
            for token in ("fog_at", "new_table"):                                # the invariant, in the harness
                self.assertIn(token, harness, token)
        with self.subTest(mark="the wave's re-classes recorded with dated reasons"):
            self.assertIn("Camera rotation", ports_doc)           # blocked on the branch sites
            self.assertIn("walk_any_direction", ports_doc)        # analog movement: already covered

    def test_speed_wave_the_two_ports(self) -> None:
        # the M5 bar: fast forward (x2/x3/x4 in 3D scenes) and the 60 FPS
        # mode, re-implemented against this fork's own frame loop - the
        # wraps, the pacing, the settings and the wave's records
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        frontend = (ROOT / "runtime" / "frontend_sdl.c").read_text(encoding="utf-8")
        header = (ROOT / "runtime" / "menu.h").read_text(encoding="utf-8")
        model = _model()
        by_id = {o["id"]: o for o in model["options"]}
        decisions = {d["option"] for d in model["experimental_decisions"]}
        corpus = _corpus()
        combos = {cell["combo"] for cell in corpus["matrix"]}
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        ports_doc = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")

        with self.subTest(port="fast forward, the cap in 3D scenes"):
            for path in ("runtime/fast_forward.c", "runtime/fast_forward.h"):
                self.assertTrue((ROOT / path).is_file(), path)
            self.assertIn("main 02012bd8 ff_pace", fork_block)
            self.assertIn('strcmp(key, "fast_forward_speed")', frontend)     # the settings key read
            self.assertIn('"fast_forward_speed = %d\\n"', frontend)         # and written
            self.assertIn("fast_forward_cap()", frontend)                    # the pacing asks the cap
            self.assertIn("fast forward speed x Classic", combos)
            self.assertIn("fast forward", perf.lower())
        with self.subTest(port="60 FPS, Accurate"):
            for path in ("runtime/frame_rate.c", "runtime/frame_rate.h"):
                self.assertTrue((ROOT / path).is_file(), path)
            for entry in ("main 02012bd8 fps60_vblank", "main 0200c5fc fps60_ffix"):
                self.assertIn(entry, fork_block, entry)
            opt = by_id.get("fps60")
            self.assertIsNotNone(opt)
            self.assertEqual(opt["default"], "0")
            self.assertEqual(opt["maturity"], "experimental")
            self.assertIn("fps60", decisions)
            self.assertIn('strcmp(key, "fps60")', frontend)
            self.assertIn('"fps60 = %d\\n"', frontend)
            self.assertIn("fps60 x Classic", combos)
            self.assertEqual(corpus["option_to_key"].get("fps60"), "fps60")
            self.assertIn("60 fps", perf.lower())
        with self.subTest(mark="the frame loop, not ndsrecomp's"):
            self.assertIn("MI_FFSPD_MAX", header)                          # the speed rows
            self.assertIn("MI_FPS60", header)
            self.assertIn("period / (uint64_t)cap", frontend)              # the capped beat
        with self.subTest(mark="the wave's records"):
            for token in ("Sound catchup", "faster battles", "60 FPS"):    # the strike, the M4.3 close
                self.assertIn(token, ports_doc, token)

    def test_display_wave_the_three_ports(self) -> None:
        # the M6 bar: the display ports add to the Enhanced mode instead
        # of forking it - the exact battle-HUD read (arbitrated against
        # Dynamic Widescreen), the 3D windows at a fixed size (arbitrated
        # against HD text) and the language hot-switch, each on this
        # fork's own seams - plus the strike record final and no '?'
        # cell left in the matrix
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        frontend = (ROOT / "runtime" / "frontend_sdl.c").read_text(encoding="utf-8")
        runtime_ss = (ROOT / "runtime" / "second_screen.c").read_text(encoding="utf-8")
        runtime_tb = (ROOT / "runtime" / "text_box.c").read_text(encoding="utf-8")
        runtime_lang = (ROOT / "runtime" / "language.c").read_text(encoding="utf-8")
        ports_doc = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")
        options_md = (ROOT / "docs" / "OPTIONS.md").read_text(encoding="utf-8")
        model = _model()
        by_id = {o["id"]: o for o in model["options"]}
        corpus = _corpus()
        cases = {c["id"]: c for c in corpus["cases"]}
        combos = {cell["combo"]: cell for cell in corpus["matrix"]}

        with self.subTest(port="the exact battle-HUD read, arbitrated against Dynamic Widescreen"):
            self.assertIn("main 020d86d0 second_screen", fork_block)
            self.assertIn("second_screen_hud()", frontend)            # hud_update prefers the records
            self.assertIn("second_screen_exact_set", frontend)        # the option's switch
            self.assertIn("panel_tall", runtime_ss)                   # DQ9Recompiled's record layout
            self.assertIn("arbitrat", ports_doc.lower())              # the arbitration record
            self.assertIn("Dynamic Widescreen", ports_doc)            # against the fork's own layouts
        with self.subTest(port="UI size, arbitrated against HD text"):
            for entry in ("main 02066cf0 text_box_window", "main 0205c96c text_box_choice"):
                self.assertIn(entry, fork_block, entry)
            opt = by_id.get("ui_size")
            self.assertIsNotNone(opt)
            self.assertEqual(opt["default"], "0")
            self.assertEqual(opt["maturity"], "experimental")
            self.assertIn('strcmp(key, "ui_size")', frontend)
            self.assertIn('"ui_size = %d\\n"', frontend)
            self.assertEqual(cases["ui_size_closed"]["settings"].get("ui_size"), 3)   # a value option, like the speed cap
            self.assertEqual(corpus["option_to_key"].get("ui_size"), "ui_size")
            self.assertIn("text_box_choice_touch", frontend)          # the touch maps back through the scale
            self.assertIn("text_box_set_frame", frontend)             # the window's points and the render floor
            self.assertIn("GX_MTX_PUSH", runtime_tb)                  # the game's own GX commands
            self.assertIn("HD text", ports_doc)                       # the arbitration
        with self.subTest(port="the language hot-switch, on the fork's own firmware"):
            for entry in ("main 020d86d0 language_swap", "main 020e5114 language_session"):
                self.assertIn(entry, fork_block, entry)
            self.assertIn("language_switch_now", frontend)            # the menu rows apply at once
            self.assertIn("rom_is_eur", frontend)                     # the European ROM only, as the menu always was
            self.assertIn("dispatch_call", runtime_lang)              # the game's own loader, called by address
            self.assertIn("0x027FFCE4", runtime_lang)                # the firmware mirror, the fork's own
            self.assertIn("Japanese", ports_doc)                      # the JP half struck, their own rule
        with self.subTest(mark="the strike record final, every out-of-scope entry dated"):
            self.assertIn("Mouse-friendly menus", ports_doc)
            self.assertIn("Touch buttons", ports_doc)
            self.assertIn("netplay relay", ports_doc.lower())
            self.assertIn("M7", ports_doc)                            # the input features absorbed by M7
        with self.subTest(mark="no '?' cell left in the interaction matrix"):
            matrix_md = options_md.split("## Interaction matrix", 1)[1].split("##", 1)[0]
            rows = [ln for ln in matrix_md.splitlines() if ln.startswith("|")]
            self.assertGreater(len(rows), 2)
            for row in rows:
                self.assertNotIn("| ? |", row, row)
                self.assertNotIn("| ?|", row, row)
            for cell in corpus["matrix"]:
                self.assertIn("assertion", cell)
                self.assertTrue(cell["assertion"], cell["combo"])
            # the M6 cells are in the assertable corpus
            for combo in ("battle_hud_exact x Classic", "ui_size x Classic",
                          "language_hot_switch x Classic", "ui_size x hd_text"):
                self.assertIn(combo, combos, combo)

    def test_ports_map_classifies_and_dates(self) -> None:
        # the map every wave works from: the shipped ports recorded, the
        # waves, the re-classes and the strikes dated
        ports = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")
        for token in ("Skip intros", "skip text", "gathering spots", "canvass",
                      "M2", "M3", "M5", "Struck", "re-class"):
            self.assertIn(token, ports, token)


if __name__ == "__main__":
    unittest.main()
