"""The Journal's proof harness: the crafted save, the crafted ROM and the
scripted window (tests/journal). Compiled and run by the harness's own
run.sh; this test drives that, so `make test` and CI prove the Journal's
data layer, its cartridge layer and its screens on every push.

Skipped when no C compiler is present (a contributor's minimal image).
"""
from __future__ import annotations

import shutil
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HARNESS = ROOT / "tests" / "journal" / "run.sh"


class JournalHarnessTests(unittest.TestCase):
    def test_harness_runs_green(self) -> None:
        if not shutil.which("cc") and not shutil.which("gcc"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS.is_file(), "tests/journal/run.sh")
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
            f"journal harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all OK", result.stdout)
        # the harness compiles the runtime module itself: warnings matter
        self.assertNotIn("warning:", result.stderr)

    def test_runtime_files_exist(self) -> None:
        for path in ("runtime/journal.c", "runtime/journal.h"):
            self.assertTrue((ROOT / path).is_file(), path)


if __name__ == "__main__":
    unittest.main()
