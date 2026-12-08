"""Validate the M3 golden corpus manifest and its generator."""
from __future__ import annotations

import json
import os
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GOLDEN = ROOT / "tests" / "golden"
MANIFEST = GOLDEN / "corpus.json"


class GoldenCorpusTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))

    def test_manifest_has_required_fields(self) -> None:
        self.assertIn("version", self.manifest)
        self.assertIn("cases", self.manifest)
        self.assertIn("matrix", self.manifest)
        self.assertGreaterEqual(len(self.manifest["cases"]), 10)

    def test_case_ids_unique(self) -> None:
        ids = [c["id"] for c in self.manifest["cases"]]
        self.assertEqual(len(ids), len(set(ids)))

    def test_every_case_has_settings_and_frames(self) -> None:
        for case in self.manifest["cases"]:
            self.assertIn("settings", case, case["id"])
            self.assertIn("frames", case, case["id"])
            self.assertGreater(case["frames"], 0)

    def test_classic_reference_cases_present(self) -> None:
        ids = {c["id"] for c in self.manifest["cases"]}
        self.assertIn("classic_title", ids)
        self.assertIn("classic_enhanced_opts", ids)
        self.assertIn("classic_wide", ids)

    def test_preset_and_default_migration_cases_present(self) -> None:
        # cycle 2, M3: the merge's presets enter the corpus by the settings
        # they set, and the v35.1/v35.2 default migration is asserted on them
        ids = {c["id"] for c in self.manifest["cases"]}
        for case_id in ("preset_dynamic", "v351_migration", "classic_preset_showds"):
            self.assertIn(case_id, ids, case_id)
        combos = {cell["combo"] for cell in self.manifest["matrix"]}
        self.assertIn("presets x v35.1 default migration", combos)
        self.assertIn("Classic preset x DS Lite filter and console", combos)

    def test_m4_option_cases_present(self) -> None:
        # cycle 2, M4: the Journal and safer saves enter the corpus with the
        # strongest assertion an option can carry — with it on and unused, the
        # Classic picture is byte-identical (the fallback proof)
        ids = {c["id"] for c in self.manifest["cases"]}
        for case_id in ("journal_closed", "safe_saves_crc"):
            self.assertIn(case_id, ids, case_id)
        combos = {cell["combo"] for cell in self.manifest["matrix"]}
        for combo in ("journal x Classic", "safe_saves x Classic"):
            self.assertIn(combo, combos, combo)
        # both are experimental options of the model, off by default
        model = json.loads((ROOT / "docs" / "options.json").read_text(encoding="utf-8"))
        by_id = {o["id"]: o for o in model["options"]}
        for opt in ("journal", "safe_saves"):
            self.assertEqual(by_id[opt]["default"], "0", opt)
            self.assertEqual(by_id[opt]["maturity"], "experimental", opt)

    def test_port_plan_case_present(self) -> None:
        # the port plan's M1 (skip intros, docs/PORTS.md) enters the corpus
        # the same way the M4 options did: on and past the boot,
        # byte-identical (the fallback proof), with its matrix cell against
        # Classic
        ids = {c["id"] for c in self.manifest["cases"]}
        self.assertIn("skip_intros_closed", ids)
        combos = {cell["combo"] for cell in self.manifest["matrix"]}
        self.assertIn("skip_intros x Classic", combos)
        model = json.loads((ROOT / "docs" / "options.json").read_text(encoding="utf-8"))
        by_id = {o["id"]: o for o in model["options"]}
        self.assertEqual(by_id["skip_intros"]["default"], "0")
        self.assertEqual(by_id["skip_intros"]["maturity"], "experimental")

    def test_feature_scope_documented(self) -> None:
        # the merge's features without a settings key: what the corpus can and
        # cannot cover is written down, not left implicit
        self.assertIn("feature_scope", self.manifest)
        for feature in ("presets", "cheats", "chat"):
            self.assertIn(feature, self.manifest["feature_scope"])

    def test_layouts_covered(self) -> None:
        layouts = {c["settings"].get("layout") for c in self.manifest["cases"] if "layout" in c["settings"]}
        for expected in {"stacked", "side_by_side", "corner", "wide", "wide_dynamic", "two_windows"}:
            self.assertIn(expected, layouts, f"missing layout {expected}")

    def test_battle_and_menu_cases_present(self) -> None:
        tags = {tag for c in self.manifest["cases"] for tag in c.get("tags", [])}
        self.assertIn("battle", tags)
        self.assertIn("menu", tags)

    def test_matrix_cells_reference_existing_cases(self) -> None:
        ids = {c["id"] for c in self.manifest["cases"]}
        declared = set(self.manifest["assertions"])
        for cell in self.manifest["matrix"]:
            self.assertIn(cell["case_a"], ids, cell["combo"])
            self.assertIn(cell["case_b"], ids, cell["combo"])
            # every assertion kind must be documented in the manifest, so a
            # typo or an undeclared kind fails here instead of passing silently
            self.assertIn(cell["assertion"], declared, cell["combo"])
            self.assertTrue(cell.get("note"), cell["combo"])

    def test_crc_scope_documented(self) -> None:
        self.assertIn("crc_scope", self.manifest)
        self.assertIn("g_screen", self.manifest["crc_scope"])
        # options applied after composition: identity is the requirement
        self.assertIn("crc_equal_postprocess", self.manifest["assertions"])

    def test_gen_cases_produces_files(self) -> None:
        subprocess.run([sys.executable, str(GOLDEN / "gen_cases.py")], check=True)
        for case in self.manifest["cases"]:
            cdir = GOLDEN / "cases" / case["id"]
            self.assertTrue((cdir / "settings.ini").is_file(), case["id"])
            self.assertTrue((cdir / "input.txt").is_file(), case["id"])


if __name__ == "__main__":
    unittest.main()
