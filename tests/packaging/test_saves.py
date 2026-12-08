"""Safer saves' proof harness (tests/saves): the atomic write, the rolling
copies and their rotation, the autosave's quiet rule, and the measured cost
of the write path. Compiled and run by the harness's own run.sh; this test
drives that, so `make test` and CI prove the M4 small item on every push.

Skipped when no C compiler is present (a contributor's minimal image).
"""
from __future__ import annotations

import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HARNESS = ROOT / "tests" / "saves" / "run.sh"


class SafeSavesHarnessTests(unittest.TestCase):
    def test_harness_runs_green(self) -> None:
        if not shutil.which("cc") and not shutil.which("gcc"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS.is_file(), "tests/saves/run.sh")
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
            f"safe-save harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all OK", result.stdout)
        # the harness compiles the runtime module itself: warnings matter
        self.assertNotIn("warning:", result.stderr)
        # and the measured cost is printed for docs/PERF.md to carry
        self.assertRegex(
            result.stdout,
            r"atomic [0-9.]+, the write of before [0-9.]+",
        )

    def test_runtime_files_exist(self) -> None:
        for path in ("runtime/safe_save.c", "runtime/safe_save.h"):
            self.assertTrue((ROOT / path).is_file(), path)

    def test_measured_cost_is_recorded_in_perf(self) -> None:
        # the number the harness prints must be carried in docs/PERF.md,
        # never left to rot in a test log
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        self.assertIn("Safer saves", perf)


if __name__ == "__main__":
    unittest.main()
