"""The interpreter's timing harness (tests/interp): the interpreter's own
cycles and budget hand-overs, the thing the all-interpreted Android game
cannot run without. Compiled and run by the harness's own run.sh; this
test drives it, so `make test` and CI hold the fix on every push.

Skipped when no C compiler is present (a contributor's minimal image).
"""
from __future__ import annotations

import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HARNESS = ROOT / "tests" / "interp" / "run.sh"


class InterpTimingTests(unittest.TestCase):
    def test_harness_runs_green(self) -> None:
        if not shutil.which("cc") and not shutil.which("gcc"):
            self.skipTest("no C compiler")
        self.assertTrue(HARNESS.is_file(), "tests/interp/run.sh")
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
            f"interp timing harness failed:\n{result.stdout}\n{result.stderr}",
        )
        self.assertIn("all OK", result.stdout)
        # the harness compiles the runtime module itself: warnings matter
        self.assertNotIn("warning:", result.stderr)

    def test_the_interp_files_exist(self) -> None:
        for path in ("tests/interp/harness.c", "tests/interp/run.sh"):
            self.assertTrue((ROOT / path).is_file(), path)
        # the interpreter itself carries the timing: the counters and
        # the budget check ride in the module, not the harness
        interp = (ROOT / "runtime" / "interp.c").read_text(encoding="utf-8")
        self.assertIn("interp_cyc", interp)
        self.assertIn("recomp_budget_expired", interp)


if __name__ == "__main__":
    unittest.main()
