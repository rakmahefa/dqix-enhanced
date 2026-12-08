"""Validate the Linux payload and source snapshot created by tools/launcher/payload.py.

Since M5 the two are separate outputs: build/payload carries SDL2 only, and
the source snapshot (--source-out) is the build-materials half of the release
in its own archive. Point DQIX_PAYLOAD_DIR and DQIX_SOURCE_DIR at what
payload.py produced.
"""

from __future__ import annotations

import json
import os
import shlex
from pathlib import Path
import subprocess
import unittest


class ReleasePayloadTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        configured = os.environ.get("DQIX_PAYLOAD_DIR", "build/payload")
        cls.payload = Path(configured).resolve()
        cls.manifest_path = cls.payload / "payload.json"
        if not cls.manifest_path.is_file():
            raise unittest.SkipTest("payload not built; set DQIX_PAYLOAD_DIR to test it")
        cls.manifest = json.loads(cls.manifest_path.read_text(encoding="utf-8"))

    def test_payload_does_not_bundle_python(self) -> None:
        self.assertNotIn("python", self.manifest.get("paths", {}))
        self.assertNotIn("Python", self.manifest.get("versions", {}))
        self.assertNotIn("PyYAML", self.manifest.get("versions", {}))
        self.assertFalse((self.payload / "tools").exists())
        requirements = self.manifest.get("system_requirements", [])
        self.assertIn("Python 3", requirements)
        self.assertIn("PyYAML for Python 3", requirements)

    def test_payload_has_sdl2_headers_and_runtime(self) -> None:
        include_dir = self.payload / "include/SDL2"
        self.assertTrue((include_dir / "SDL.h").is_file())
        self.assertTrue((self.payload / "lib/libSDL2-2.0.so.0").is_file())
        self.assertTrue((self.payload / "lib/libSDL2.so").exists())

        # Compile the same SDL header entry point used by runtime/frontend_sdl.c.
        # This catches Debian's non-portable _real_SDL_config.h indirection.
        compiler = shlex.split(os.environ.get("CC", "cc"))
        result = subprocess.run(
            compiler + ["-fsyntax-only", "-x", "c", "-I", str(include_dir), "-"],
            input="#include <SDL.h>\nint main(void) { return SDL_INIT_VIDEO == 0; }\n",
            capture_output=True,
            text=True,
        )
        self.assertEqual(
            result.returncode,
            0,
            "bundled SDL2 headers are not self-contained:\n" + result.stderr,
        )

        # Also syntax-check the exact translation unit that failed for users.
        root = Path(__file__).resolve().parents[2]
        frontend = root / "runtime/frontend_sdl.c"
        frontend_result = subprocess.run(
            compiler + [
                "-fsyntax-only", "-fPIC",
                "-Wno-unused-parameter", "-DRECOMP_TRACE",
                "-I", str(include_dir), "-Iruntime", str(frontend),
            ],
            cwd=root,
            capture_output=True,
            text=True,
        )
        self.assertEqual(
            frontend_result.returncode,
            0,
            "runtime/frontend_sdl.c does not compile against the bundled SDL2 headers:\n"
            + frontend_result.stderr,
        )

    def test_payload_is_sdl2_only_since_the_m5_split(self) -> None:
        # The source snapshot ships in its own archive; the payload must not
        # carry it any more (it only ever made the product archive bigger).
        self.assertFalse((self.payload / "source").exists(),
                         "the source snapshot belongs to --source-out, not the payload")
        # The manifest still tells the launcher where the source will sit in a
        # merged install: beside the payload directory, not inside it.
        self.assertEqual(self.manifest.get("paths", {}).get("source"), "../source")

    def test_payload_contains_no_rom_saves_or_generated_game_tree(self) -> None:
        offenders = self.scan_for_forbidden(self.payload)
        self.assertEqual(offenders, [], f"ROM/save/generated game files found in payload: {offenders}")

    @staticmethod
    def scan_for_forbidden(root: Path) -> list[str]:
        forbidden_rom_saves = {".nds", ".sav"}
        offenders = []
        for path in root.rglob("*"):
            if not path.is_file():
                continue
            relative = path.relative_to(root)
            if path.suffix.lower() in forbidden_rom_saves:
                offenders.append(relative.as_posix())
                continue
            if relative.parts and relative.parts[0] == "source" and len(relative.parts) > 1:
                if relative.parts[1] in {"build", "game", "rom", "extract", "obj", "gen", "gen7"}:
                    offenders.append(relative.as_posix())
                    continue
            if path.name.lower() in {
                "dqix", "dqix.exe", "dqixcore.so", "dqixcore.dll",
                "dqix.nds", "dqix.sav",
            }:
                offenders.append(relative.as_posix())
        return offenders


class SourceSnapshotTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        configured = os.environ.get("DQIX_SOURCE_DIR", "build/source")
        cls.source = Path(configured).resolve()
        if not (cls.source / "Makefile").is_file():
            raise unittest.SkipTest("source snapshot not built; set DQIX_SOURCE_DIR to test it")

    def test_source_snapshot_has_makefile_launcher_and_imgui(self) -> None:
        self.assertTrue((self.source / "Makefile").is_file())
        self.assertTrue((self.source / "recomp/build.py").is_file())
        self.assertTrue((self.source / "runtime/version.h").is_file())
        self.assertTrue((self.source / "third_party/imgui/imgui.h").is_file())
        self.assertTrue((self.source / "tools/launcher/launcher.cpp").is_file())
        self.assertTrue((self.source / "LICENSE").is_file())
        # The launcher must never grow a tools/python dependency: Python is the
        # host distribution's, not something this release ships.
        launcher_source = self.source / "tools/launcher/launcher.cpp"
        self.assertNotIn("tools/python", launcher_source.read_text(encoding="utf-8"))

    def test_source_snapshot_carries_no_generated_game_tree(self) -> None:
        for name in ("build", "game", "rom", "extract", "obj", "gen", "gen7"):
            self.assertFalse((self.source / name).exists(), f"generated tree {name}/ must not ship")
        offenders = ReleasePayloadTests.scan_for_forbidden(self.source)
        self.assertEqual(offenders, [], f"ROM/save/generated game files found in the source snapshot: {offenders}")


if __name__ == "__main__":
    unittest.main()
