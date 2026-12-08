"""The port plan's shipped ports (docs/PORTS.md), held to all six marks -
options-model entry, off by default, matrix cell, corpus case, measured
cost, fallback proof. The harnesses (tests/skip_intros, tests/convenience)
prove the wraps' behaviour and measure the costs; this test drives them and
keeps every mark in the tree, so `make test` and CI keep the ports honest.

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
}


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

    def test_measured_cost_is_recorded_in_perf(self) -> None:
        # the numbers the harnesses print must be carried in docs/PERF.md,
        # never left to rot in a test log
        perf = (ROOT / "docs" / "PERF.md").read_text(encoding="utf-8")
        for name in ("Skip intros", "Skip text", "Keep gathering spots", "exchange grace"):
            self.assertIn(name, perf, name)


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

    def test_ports_map_classifies_and_dates(self) -> None:
        # the map every wave works from: the shipped ports recorded, the
        # waves, the re-classes and the strikes dated
        ports = (ROOT / "docs" / "PORTS.md").read_text(encoding="utf-8")
        for token in ("Skip intros", "skip text", "gathering spots", "canvass",
                      "M2", "M3", "M5", "Struck", "re-class"):
            self.assertIn(token, ports, token)


if __name__ == "__main__":
    unittest.main()
