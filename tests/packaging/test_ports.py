"""The port plan's first port (docs/PORTS.md, M1): skip intros, held to all
six marks - options-model entry, off by default, matrix cell, corpus case,
measured cost, fallback proof. The harness (tests/skip_intros) proves the
wrap's behaviour and measures the cost; this test drives it and keeps
every mark in the tree, so `make test` and CI keep the port honest.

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

    def test_measured_cost_is_recorded_in_perf(self) -> None:
        # the number the harness prints must be carried in docs/PERF.md,
        # never left to rot in a test log
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        self.assertIn("Skip intros", perf)


class PortMarksTests(unittest.TestCase):
    """The six marks of a shipped port, asserted against the tree."""

    def test_runtime_files_exist(self) -> None:
        for path in ("runtime/skip_intros.c", "runtime/skip_intros.h"):
            self.assertTrue((ROOT / path).is_file(), path)

    def test_wrap_entry_is_declared_in_the_fork_block(self) -> None:
        # mark: the hook site - one wrap entry, inside wrap.txt's delimited
        # fork block (the file is shared since M1: upstream's entries stay
        # untouched, so the markers must both be there)
        wrap = (ROOT / "wrap.txt").read_text(encoding="utf-8")
        self.assertIn("# --- fork: the port plan's hooks", wrap)
        self.assertIn("# --- end fork", wrap)
        fork_block = wrap.split("# --- fork: the port plan's hooks", 1)[1].split("# --- end fork", 1)[0]
        self.assertIn("ov020 0218b710 skip_intros", fork_block)

    def test_model_entry_off_by_default(self) -> None:
        # marks: options-model entry + off by default + the experimental
        # decision that carries the unblock (no ROM here)
        model = json.loads((ROOT / "docs" / "options.json").read_text(encoding="utf-8"))
        by_id = {o["id"]: o for o in model["options"]}
        self.assertIn("skip_intros", by_id)
        option = by_id["skip_intros"]
        self.assertEqual(option["default"], "0")
        self.assertEqual(option["maturity"], "experimental")
        self.assertTrue(option["affects_picture"])  # the boot's picture changes
        decisions = {d["option"]: d for d in model["experimental_decisions"]}
        self.assertIn("skip_intros", decisions)
        self.assertTrue(decisions["skip_intros"]["exit_criteria"])

    def test_the_player_path_is_wired(self) -> None:
        # marks: the menu item (off by default, the Journal's rule) and the
        # settings key read, written and kept for replays
        menu = (ROOT / "runtime" / "menu_items.c").read_text(encoding="utf-8")
        self.assertIn("&Skip intros", menu)
        header = (ROOT / "runtime" / "menu.h").read_text(encoding="utf-8")
        self.assertIn("MI_SKIP_INTROS", header)
        frontend = (ROOT / "runtime" / "frontend_sdl.c").read_text(encoding="utf-8")
        for needle in (
            'strcmp(key, "skip_intros")',
            '"skip_intros = %d\\n"',
            "menu_enable(MI_SKIP_INTROS",
            "case MI_SKIP_INTROS:",
            '"skip_intros" };',
        ):
            self.assertIn(needle, frontend, needle)

    def test_corpus_case_and_matrix_cell(self) -> None:
        # marks: the corpus case (on and past the boot, byte-identical: the
        # fallback proof as a capture) and the matrix cell against Classic
        corpus = json.loads((ROOT / "tests" / "golden" / "corpus.json").read_text(encoding="utf-8"))
        ids = {c["id"] for c in corpus["cases"]}
        self.assertIn("skip_intros_closed", ids)
        case = next(c for c in corpus["cases"] if c["id"] == "skip_intros_closed")
        self.assertEqual(case["settings"].get("skip_intros"), 1)
        combos = {cell["combo"] for cell in corpus["matrix"]}
        self.assertIn("skip_intros x Classic", combos)
        self.assertEqual(corpus["option_to_key"].get("skip_intros"), "skip_intros")

    def test_review_row_carries_the_unblock(self) -> None:
        # the fail-closed rule: unverified addresses ship experimental with
        # their unblock written down, never silently
        review = (ROOT / "docs" / "REVIEW.md").read_text(encoding="utf-8")
        self.assertIn("skip intros", review)
        self.assertIn("ROM", review)

    def test_ports_map_exists_and_classifies(self) -> None:
        # the map every wave works from: the shipped port recorded, the
        # waves and the strikes dated
        ports = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")
        self.assertIn("Skip intros", ports)
        self.assertIn("M2", ports)
        self.assertIn("Struck", ports)


if __name__ == "__main__":
    unittest.main()
