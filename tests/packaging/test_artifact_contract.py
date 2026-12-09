"""Check the release artifact contract and that the archives are reproducible.

tools/launcher/package.py is what a player downloads, so its names, layout,
checksums and determinism are part of the M5 contract, not details. Since M5
the release is two archives: the product (launcher + SDL2 payload, per
architecture) and the source snapshot (architecture-independent, once per
version). Both are checked here on fake inputs.
"""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tarfile
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
PACKAGE = ROOT / "tools/launcher/package.py"
LINUX_NAME = re.compile(r"^DQIX-Enhanced-.+-Linux-(x86_64|arm64)\.tar\.gz$")
SOURCE_NAME = re.compile(r"^DQIX-Enhanced-.+-source\.tar\.gz$")
VERSION = "v0.0-contract"


def sha256(path: Path) -> str:
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            value.update(block)
    return value.hexdigest()


class ArtifactContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.temp = tempfile.TemporaryDirectory(prefix="dqix-contract-")
        base = Path(cls.temp.name)
        # The SDL2 payload — the source snapshot is NOT part of it since M5.
        cls.payload = base / "payload"
        for relative in (
            "include/SDL2/SDL.h",
            "lib/libSDL2-2.0.so.0",
        ):
            target = cls.payload / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text("contract\n", encoding="utf-8")
        (cls.payload / "payload.json").write_text(
            json.dumps({"version": VERSION, "source_commit": "0" * 12}) + "\n",
            encoding="utf-8",
        )
        cls.source = base / "source"
        for relative in (
            "Makefile",
            "recomp/build.py",
            "runtime/version.h",
            "third_party/imgui/imgui.h",
        ):
            target = cls.source / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text("contract\n", encoding="utf-8")
        cls.launcher = base / "dqix-launcher"
        cls.launcher.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
        cls.launcher.chmod(0o755)
        # the Android APK template stand-in (the port plan's M7): a fake
        # file is enough - the contract is the archive around it
        cls.apk = base / "template.apk"
        cls.apk.write_bytes(b"PK\x03\x04 contract\n")
        cls.outputs = []
        for index in (1, 2):
            out = base / f"out{index}"
            result = subprocess.run(
                [
                    sys.executable, str(PACKAGE),
                    "--repo", str(ROOT),
                    "--launcher", str(cls.launcher),
                    "--payload", str(cls.payload),
                    "--source", str(cls.source),
                    "--android-apk", str(cls.apk),
                    "--out", str(out),
                    "--version", VERSION,
                ],
                cwd=ROOT, check=False, capture_output=True, text=True,
            )
            if result.returncode != 0:
                raise AssertionError(f"package.py failed:\n{result.stdout}\n{result.stderr}")
            cls.outputs.append(out)
        cls.archive = next(cls.outputs[0].glob("DQIX-Enhanced-*-Linux-*.tar.gz"))
        cls.source_archive = cls.outputs[0] / f"DQIX-Enhanced-{VERSION}-source.tar.gz"
        cls.android_archive = cls.outputs[0] / f"DQIX-Enhanced-{VERSION}-Android-arm64.tar.gz"

    @classmethod
    def tearDownClass(cls) -> None:
        cls.temp.cleanup()

    def test_archive_names_match_the_contract(self) -> None:
        self.assertRegex(self.archive.name, LINUX_NAME)
        self.assertIn(f"DQIX-Enhanced-{VERSION}-Linux-", self.archive.name)
        self.assertRegex(self.source_archive.name, SOURCE_NAME)

    def test_checksum_files_name_the_archives(self) -> None:
        arch = "arm64" if platform.machine().lower() in {"aarch64", "arm64"} else "x86_64"
        sums = self.outputs[0] / f"SHA256SUMS-Linux-{arch}.txt"
        self.assertTrue(sums.is_file(), f"missing {sums.name}")
        self.assertEqual(sums.read_text(encoding="ascii"), f"{sha256(self.archive)}  {self.archive.name}\n")
        source_sums = self.outputs[0] / "SHA256SUMS-source.txt"
        self.assertTrue(source_sums.is_file(), f"missing {source_sums.name}")
        self.assertEqual(
            source_sums.read_text(encoding="ascii"),
            f"{sha256(self.source_archive)}  {self.source_archive.name}\n",
        )

    def test_linux_archive_contains_an_executable_launcher_and_the_sdl2_payload(self) -> None:
        with tarfile.open(self.archive, "r:gz") as tar:
            members = {member.name: member for member in tar.getmembers()}
        launcher = members.get("DQIX-Enhanced/dqix-launcher")
        self.assertIsNotNone(launcher, "launcher missing from the archive")
        assert launcher is not None
        self.assertTrue(launcher.mode & 0o111, "launcher is not executable in the archive")
        self.assertIn("DQIX-Enhanced/payload/payload.json", members)
        self.assertIn("DQIX-Enhanced/payload/include/SDL2/SDL.h", members)
        self.assertIn("DQIX-Enhanced/payload/lib/libSDL2-2.0.so.0", members)
        self.assertIn("DQIX-Enhanced/LICENSE", members)
        self.assertIn("DQIX-Enhanced/README.md", members)
        self.assertIn("DQIX-Enhanced/INSTALL-LINUX.txt", members)
        self.assertIn("DQIX-Enhanced/SOURCE-COMMIT.txt", members)

    def test_android_archive_grows_the_platform_not_the_contract(self) -> None:
        # the port plan's M7: the APK template ships in its own
        # per-platform archive - the same two-download shape, one platform
        # more - and carries no ROM (the non-negotiable, as everywhere)
        self.assertTrue(self.android_archive.is_file(), self.android_archive)
        with tarfile.open(self.android_archive) as tar:
            names = tar.getnames()
        for member in ("DQIX-Enhanced/dqix-enhanced.apk",
                       "DQIX-Enhanced/NOTICE",
                       "DQIX-Enhanced/INSTALL-ANDROID.txt"):
            self.assertIn(member, names, member)
        for member in names:
            self.assertNotIn(".nds", member, member)
            self.assertNotIn(".sav", member, member)
        # the flow is explained, and it says the game code is the
        # player's own build (this fork never distributes any)
        text = subprocess.run(
            [sys.executable, "-c",
             "import tarfile,sys; print(tarfile.open(sys.argv[1]).extractfile('DQIX-Enhanced/INSTALL-ANDROID.txt').read().decode())",
             str(self.android_archive)],
            capture_output=True, text=True, check=True,
        ).stdout
        self.assertIn("YOUR OWN ROM", text)
        self.assertIn("make android", text)
        # the checksum file names the archive, like the others
        sums = self.outputs[0] / "SHA256SUMS-Android-arm64.txt"
        self.assertTrue(sums.is_file(), sums)

    def test_linux_archive_no_longer_carries_the_source_snapshot(self) -> None:
        with tarfile.open(self.archive, "r:gz") as tar:
            names = [member.name for member in tar.getmembers()]
        offenders = [name for name in names if name.startswith("DQIX-Enhanced/payload/source/")]
        self.assertEqual(offenders, [], "the source snapshot must ship in its own archive, not in the product")

    def test_source_archive_carries_the_build_materials_and_nothing_else(self) -> None:
        with tarfile.open(self.source_archive, "r:gz") as tar:
            members = {member.name: member for member in tar.getmembers()}
        for required in (
            "DQIX-Enhanced/source/Makefile",
            "DQIX-Enhanced/source/recomp/build.py",
            "DQIX-Enhanced/source/runtime/version.h",
            "DQIX-Enhanced/source/third_party/imgui/imgui.h",
            "DQIX-Enhanced/SOURCE-COMMIT.txt",
        ):
            self.assertIn(required, members, f"{required} missing from the source archive")
        self.assertNotIn("DQIX-Enhanced/dqix-launcher", members, "the source archive is not the product")
        offenders = [name for name in members if name.startswith("DQIX-Enhanced/payload/")]
        self.assertEqual(offenders, [], "the SDL2 payload does not belong in the source archive")

    def test_archives_carry_no_rom_saves_or_generated_game(self) -> None:
        for archive in (self.archive, self.source_archive):
            with tarfile.open(archive, "r:gz") as tar:
                names = [member.name for member in tar.getmembers()]
            forbidden = [
                name for name in names
                if name.lower().endswith((".nds", ".sav", ".o", ".pyc"))
                or "/data/code/" in name
                or name.endswith("/game/dqix")
            ]
            self.assertEqual(forbidden, [], f"{archive.name} contains generated game data: {forbidden}")

    def test_install_file_tells_the_two_downloads_apart(self) -> None:
        with tarfile.open(self.archive, "r:gz") as tar:
            extracted = tar.extractfile("DQIX-Enhanced/INSTALL-LINUX.txt")
            assert extracted is not None
            text = extracted.read().decode("utf-8")
        self.assertIn("two downloads", text)
        self.assertIn("source.tar.gz", text)
        self.assertIn("same folder", text)

    def test_provenance_file_records_commit_and_version(self) -> None:
        for archive in (self.archive, self.source_archive):
            with tarfile.open(archive, "r:gz") as tar:
                extracted = tar.extractfile("DQIX-Enhanced/SOURCE-COMMIT.txt")
                assert extracted is not None
                text = extracted.read().decode("utf-8")
            self.assertIn("Source commit: " + "0" * 12, text, archive.name)
            self.assertIn("Payload version: " + VERSION, text, archive.name)

    def test_same_input_produces_the_same_archives(self) -> None:
        other = next(self.outputs[1].glob("DQIX-Enhanced-*-Linux-*.tar.gz"))
        self.assertEqual(sha256(self.archive), sha256(other), "release archive is not reproducible")
        other_source = self.outputs[1] / f"DQIX-Enhanced-{VERSION}-source.tar.gz"
        self.assertEqual(sha256(self.source_archive), sha256(other_source), "source archive is not reproducible")

    def test_members_are_sorted_and_owned_by_nobody_in_particular(self) -> None:
        for archive in (self.archive, self.source_archive):
            with tarfile.open(archive, "r:gz") as tar:
                members = tar.getmembers()
            names = [member.name for member in members]
            self.assertEqual(names, sorted(names), f"members are not in a stable order: {archive.name}")
            for member in members:
                self.assertEqual((member.uid, member.gid), (0, 0), member.name)
                self.assertEqual((member.uname, member.gname), ("", ""), member.name)
                self.assertEqual(member.mtime, 0, member.name)


if __name__ == "__main__":
    unittest.main()
