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

    def test_the_release_workflow_carries_the_android_zip(self) -> None:
        workflow = (ROOT / ".github/workflows/recomplauncher-zips.yml").read_text(encoding="utf-8")
        self.assertIn("--apk", workflow)
        self.assertIn("Android-arm64.zip", workflow)
        # the APK is built at the tag, not shipped from a cache
        self.assertIn("assembleRelease", workflow)
        self.assertIn("android-source", workflow)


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
