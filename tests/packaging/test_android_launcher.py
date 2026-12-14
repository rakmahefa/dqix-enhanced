"""The Android launcher's own surface (the port plan's M8): the product
becomes the launcher — the player picks their ROM and the workspace
folder in the app, the payload prepares the game folder itself, and the
source rides in the APK. This test holds the pieces together: the
manifest's two activities, the JNI seam (the Java declaration and the C
symbol must spell each other exactly), the source asset's build glue,
and the Android zip's contract in tools/make-release.py (what the
RecompLauncher zips carry on Android).

The extractor's own proof is test_rom_extract.py (the byte-identical
equivalence with the build's Python); the interpreter's timing proof is
test_interp_timing.py. This one is the packaging surface: the APK's
shape, not its behaviour.
"""
from __future__ import annotations

import re
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "android/app/src/main/AndroidManifest.xml"
LAUNCHER = ROOT / "android/app/src/main/java/com/rakmahefa/dqix/LauncherActivity.java"
JNI = ROOT / "runtime/android_launcher.c"
EXTRACTOR = ROOT / "runtime/rom_extract.c"


class AndroidLauncherSurfaceTests(unittest.TestCase):
    def test_the_launcher_is_the_apps_first_screen(self) -> None:
        manifest = MANIFEST.read_text(encoding="utf-8")
        # the launcher carries the icon (the MAIN/LAUNCHER intent)
        self.assertIn("com.rakmahefa.dqix.LauncherActivity", manifest)
        launcher_block = manifest.split("com.rakmahefa.dqix.LauncherActivity", 1)[1]
        launcher_block = launcher_block.split("</activity>", 1)[0]
        self.assertIn("android.intent.action.MAIN", launcher_block)
        self.assertIn("android.intent.category.LAUNCHER", launcher_block)
        # the game activity is still there, exported, with the SDL entry
        # meta-data — and launched by the launcher, not the home screen
        game_block = manifest.split("com.rakmahefa.dqix.DQIXActivity", 1)[1]
        game_block = game_block.split("</activity>", 1)[0]
        self.assertIn("SDL_MAIN_ENTRY_FUNCTION", game_block)
        self.assertIn('android:exported="true"', game_block)
        self.assertNotIn("android.intent.action.MAIN", game_block)

    def test_the_launcher_declares_the_native_prepare(self) -> None:
        java = LAUNCHER.read_text(encoding="utf-8")
        self.assertIn("native String prepareWorkspace", java)
        self.assertIn('System.loadLibrary("dqix")', java)
        self.assertIn("Intent.ACTION_OPEN_DOCUMENT", java)          # the ROM picker
        self.assertIn("getExternalFilesDirs", java)                # the workspace choice
        self.assertIn("source.zip", java)                          # the source export
        self.assertIn("DQIXActivity.class", java)                  # the play button

    def test_the_jni_seam_spells_itself_both_ways(self) -> None:
        java = LAUNCHER.read_text(encoding="utf-8")
        self.assertRegex(java, r"native String prepareWorkspace\(")
        jni = JNI.read_text(encoding="utf-8")
        self.assertIn("Java_com_rakmahefa_dqix_LauncherActivity_prepareWorkspace", jni)
        self.assertIn("rom_extract(", jni)
        # Android only: the desktop's prepare is BUILD.sh and its Python
        self.assertIn("#ifdef __ANDROID__", jni)
        self.assertIn("rom_extract.h", jni)

    def test_the_empty_folder_message_names_the_launcher(self) -> None:
        exe_main = (ROOT / "runtime/exe_main.c").read_text(encoding="utf-8")
        self.assertIn("the app's launcher", exe_main)

    def test_the_release_workflow_carries_the_android_zip(self) -> None:
        workflow = (ROOT / ".github/workflows/recomplauncher-zips.yml").read_text(encoding="utf-8")
        self.assertIn("--apk", workflow)
        self.assertIn("Android-arm64.zip", workflow)
        # the APK is built at the tag, not shipped from a cache
        self.assertIn("assembleRelease", workflow)
        self.assertIn("android-source", workflow)

    def test_the_hd_fonts_ride_in_the_apk_and_land_in_the_workspace(self) -> None:
        # The menu's text is the labels (fonts/labels.bin) and the letters
        # (fonts/main.ttf, fonts/small.ttf): without them the menu draws
        # and its text does not (text_hd.c drops the labels it has no
        # picture of). The fonts are tracked and hold nothing of the
        # game's bytes, so the APK carries them (the Makefile's
        # android-fonts, asserted by both Android workflows) and the
        # game's start copies them into the workspace (DQIXActivity) —
        # the desktop's game folder carries fonts/ the same way (the
        # Makefile's assemble), so the launcher's prepare and a USB push
        # never have to.
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        self.assertIn("android-fonts:", makefile)
        self.assertIn("assets/fonts", makefile)
        activity = (ROOT / "android/app/src/main/java/com/rakmahefa/dqix/DQIXActivity.java").read_text(encoding="utf-8")
        self.assertIn('getAssets().list("fonts")', activity)
        self.assertIn('new File(root, "fonts")', activity)
        for wf in ("android-ci.yml", "recomplauncher-zips.yml"):
                text = (ROOT / ".github/workflows" / wf).read_text(encoding="utf-8")
                self.assertIn("android-fonts", text)
                self.assertIn("assets/fonts/labels.bin", text)


class AndroidDeviceLogTests(unittest.TestCase):
    """The phone's own console and its export (the M8 follow-through).

    The owner's first Play crashed with nothing to read: Android drops
    the native stdout and stderr into /dev/null (SDL2 routes nothing
    to logcat), so the runtime's own diagnostics — every rt_log line,
    every rt_fatal — never existed on the device. The answer is the
    same shape the Windows no-console path set: the run writes its own
    log file, the crash writes its line before the tombstone, and the
    launcher exports the whole trail wherever the player wants it.
    """

    DEVICE_LOG_C = ROOT / "runtime/android_log.c"
    DEVICE_LOG_H = ROOT / "runtime/android_log.h"

    def test_the_platform_file_guards_itself(self) -> None:
        c = self.DEVICE_LOG_C.read_text(encoding="utf-8")
        h = self.DEVICE_LOG_H.read_text(encoding="utf-8")
        # Android only: the desktop has a console, so the header maps
        # the calls to no-ops there (runtime/android_launcher.c's shape)
        self.assertIn("#ifdef __ANDROID__", c)
        self.assertIn("#endif /* __ANDROID__ */", c)
        self.assertIn("static inline void device_log_start", h)
        for fn in ("device_log_start", "device_log_line", "device_log_exit"):
            self.assertIn(f"void {fn}(", c)

    def test_the_log_file_and_the_kept_crash(self) -> None:
        c = self.DEVICE_LOG_C.read_text(encoding="utf-8")
        # the run's own file, the Windows path's own name
        self.assertIn("last-run.log", c)
        # a run that did not end cleanly is the crash's own log, kept:
        # the crash survives the re-run that follows it
        self.assertIn("last-run-crash.log", c)
        # the crash hooks write before the system's tombstone; SIGPIPE
        # (the network going away under a backgrounded game) never kills
        self.assertIn("SIGSEGV", c)
        self.assertIn("SIGPIPE", c)
        # everything the runtime prints lands in the file: the standard
        # streams are /dev/null on Android anyway
        self.assertIn("dup2(g_log_fd, 1)", c)
        self.assertIn("dup2(g_log_fd, 2)", c)

    def test_the_runtime_mirrors_its_lines(self) -> None:
        cpu_bios = (ROOT / "runtime/cpu_bios.c").read_text(encoding="utf-8")
        self.assertIn("device_log_line(line)", cpu_bios)            # rt_log
        self.assertIn("device_log_line(fatal)", cpu_bios)           # rt_fatal
        exe_main = (ROOT / "runtime/exe_main.c").read_text(encoding="utf-8")
        self.assertIn('device_log_start(".")', exe_main)            # after chdir: the workspace's own file
        self.assertIn("device_log_exit(r)", exe_main)               # the clean end that marks the log

    def test_the_game_plays_the_workspace_the_launcher_chose(self) -> None:
        # the hand-off: DQIXActivity passes the chosen workspace as the
        # one SDL argument, and the game plays that folder wherever it is
        game = (ROOT / "android/app/src/main/java/com/rakmahefa/dqix/DQIXActivity.java").read_text(encoding="utf-8")
        self.assertIn("EXTRA_WORKSPACE", game)
        self.assertIn("getSharedPreferences", game)                  # the cold-start fallback
        launcher = LAUNCHER.read_text(encoding="utf-8")
        self.assertIn("intent.putExtra(DQIXActivity.EXTRA_WORKSPACE", launcher)
        exe_main = (ROOT / "runtime/exe_main.c").read_text(encoding="utf-8")
        self.assertIn("(argc == 2) ? argv[1] : NULL", exe_main)     # received, chdir'd
        self.assertIn("chdir(ws)", exe_main)

    def test_the_launcher_exports_the_log(self) -> None:
        java = LAUNCHER.read_text(encoding="utf-8")
        self.assertIn("Export the log", java)
        self.assertIn("Intent.ACTION_CREATE_DOCUMENT", java)        # the folder the player wants
        self.assertIn("launcher.log", java)                          # the launcher's own trail
        self.assertIn("last-run.log", java)                         # the game's last run
        self.assertIn("last-run-crash.log", java)                   # the kept crash
        self.assertIn("reports", java)                              # the newest F10/crash report
        self.assertIn("UncaughtExceptionHandler", java)              # a launcher crash is a log line

    def test_the_phone_gets_its_perf_line(self) -> None:
        sdl = (ROOT / "runtime/frontend_sdl.c").read_text(encoding="utf-8")
        self.assertIn("perf: ", sdl)                                # fps, the frame's own milliseconds
        self.assertIn("g_interp_steps", sdl)                        # the interpreter's pace
        self.assertIn("#ifdef __ANDROID__", sdl)                    # the desktop keeps its quiet console

    def test_the_source_assets_build_glue(self) -> None:
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        self.assertIn("android-source:", makefile)
        self.assertIn("android/app/src/main/assets/source.zip", makefile)
        gitignore = (ROOT / ".gitignore").read_text(encoding="utf-8")
        self.assertIn("android/app/src/main/assets/source.zip", gitignore)

    def test_the_android_job_builds_the_asset_into_the_apk(self) -> None:
        workflow = (ROOT / ".github/workflows/android-ci.yml").read_text(encoding="utf-8")
        self.assertIn("make android-source", workflow)
        self.assertIn("assets/source.zip", workflow)


class AndroidZipContractTests(unittest.TestCase):
    """tools/make-release.py --apk: the Android product archive."""

    @classmethod
    def setUpClass(cls) -> None:
        cls.tmp = tempfile.TemporaryDirectory(prefix="dqix-android-zip-")
        out = Path(cls.tmp.name)
        # a stand-in APK (M7's own artifact-contract test set the
        # precedent: the zip's shape is the contract, the bytes are
        # the build's)
        apk = out / "app-release.apk"
        apk.write_bytes(b"PK\x03\x04 the template APK stand-in\n")
        result = subprocess.run(
            [sys.executable, "tools/make-release.py", str(out / "zips"), "--apk", str(apk)],
            cwd=ROOT, check=True, capture_output=True, text=True, timeout=300,
        )
        cls.stdout = result.stdout
        version = re.search(
            r'DQIX_VERSION "([^"]+)"',
            (ROOT / "runtime/version.h").read_text(encoding="utf-8"),
        ).group(1)
        cls.zip_path = out / "zips" / "stable" / f"DQIX-Enhanced-{version}-Android-arm64.zip"
        if "nightly" in version:
            raise unittest.SkipTest("a nightly version carries no stable zips")

    @classmethod
    def tearDownClass(cls) -> None:
        cls.tmp.cleanup()

    def test_the_zip_exists_and_names_itself(self) -> None:
        self.assertTrue(self.zip_path.is_file(), self.zip_path)

    def test_the_zip_carries_the_product_not_the_tree(self) -> None:
        with zipfile.ZipFile(self.zip_path) as z:
            names = z.namelist()
        version = self.zip_path.name.split("-")[2]
        self.assertEqual(
            sorted(names),
            sorted([
                f"DQIX-Enhanced-{version}-Android-arm64.apk",
                "ANDROID.txt",
                "recomplauncher.json",
            ]),
        )

    def test_no_rom_and_no_game_code_in_the_zip(self) -> None:
        with zipfile.ZipFile(self.zip_path) as z:
            for name in z.namelist():
                self.assertFalse(name.endswith((".nds", ".sav")), name)
            note = z.read("ANDROID.txt").decode("ascii")
        # the install note names the launcher flow: pick the ROM, pick
        # the workspace, prepare, play
        for needle in ("Install the APK", "Choose the ROM", "workspace folder",
                      "Prepare the game folder", "Export the source"):
            self.assertIn(needle, note)

    def test_the_recomplauncher_manifest_is_the_same_one(self) -> None:
        with zipfile.ZipFile(self.zip_path) as z:
            self.assertEqual(
                z.read("recomplauncher.json"),
                (ROOT / "recomplauncher.json").read_bytes(),
            )


if __name__ == "__main__":
    unittest.main()
