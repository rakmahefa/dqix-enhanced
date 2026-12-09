"""Production dispatch's native Nitro SDK thread HLE fallback.

The harness links dispatch.c and threads_hle.c using the Android template's
empty ARM9/ARM7 tables. It covers USA/EU addresses, CPU routing, direct calls
and the explicit interpreted-entry escape hatch.
"""
from __future__ import annotations

import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HARNESS = ROOT / "tests" / "threads_hle" / "run.sh"


class ThreadHLEDispatchTests(unittest.TestCase):
    def test_production_dispatch_harness(self) -> None:
        if not any(shutil.which(cc) for cc in ("cc", "gcc", "clang")):
            self.skipTest("no C compiler")
        result = subprocess.run(
            ["sh", str(HARNESS)],
            capture_output=True,
            text=True,
            timeout=60,
            cwd=ROOT,
        )
        self.assertEqual(result.returncode, 0, f"{result.stdout}\n{result.stderr}")
        self.assertIn("all USA/EU, ARM9/ARM7 and fallback checks passed", result.stdout)
        self.assertIn("explicit-interpreter override: passed", result.stdout)
        self.assertNotIn("warning:", result.stderr)

    def test_dispatch_fallback_stays_after_generated_table(self) -> None:
        source = (ROOT / "runtime" / "dispatch.c").read_text(encoding="utf-8")
        self.assertLess(
            source.index("if (!f->size) return NULL"),
            source.index("return threads_hle_find(k, key)"),
        )

    def test_all_six_runtime_hle_symbols_are_registered(self) -> None:
        source = (ROOT / "runtime" / "threads_hle.c").read_text(encoding="utf-8")
        for symbol in (
            "hle_OS_SaveContext", "hle_OS_LoadContext",
            "hle_OS_IrqHandler_ThreadSwitch", "fn_a7w_037fca58",
            "fn_a7w_037fca8c", "fn_a7w_037fb528",
        ):
            with self.subTest(symbol=symbol):
                self.assertIn(symbol, source)


if __name__ == "__main__":
    unittest.main()
