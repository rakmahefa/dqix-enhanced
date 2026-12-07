"""The options model must match the code, the docs, the README and the corpus."""
from __future__ import annotations

import importlib.util
import json
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools" / "options_model.py"
MODEL = ROOT / "docs" / "options.json"


class OptionsModelTests(unittest.TestCase):
    def test_model_check_passes(self) -> None:
        result = subprocess.run(
            [sys.executable, str(TOOL)], capture_output=True, text=True, check=False
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_check_passes_without_a_generated_settings_ini(self) -> None:
        # A fresh checkout has no settings.ini (the game writes it on first
        # run), so CI must pass without one. Keep this failure out of CI for
        # good: the tracked-key guarantee comes from settings_save.
        spec = importlib.util.spec_from_file_location("dqix_options_model", TOOL)
        assert spec and spec.loader
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module.SETTINGS = ROOT / "tests" / "packaging" / "does-not-exist.ini"
        errors = module.check()
        self.assertEqual([e for e in errors if "settings.ini" in e], [])

    def test_every_option_has_maturity_and_rollback(self) -> None:
        model = json.loads(MODEL.read_text(encoding="utf-8"))
        levels = set(model["maturity_levels"])
        for option in model["options"]:
            self.assertIn(option["maturity"], levels, option["id"])
            self.assertTrue(option["rollback"].strip(), option["id"])

    def test_merge_features_modelled(self) -> None:
        # cycle 2, M3: everything the v36.5 merge brought is declared in the
        # model - the two settings-key telemetry options as full entries, the
        # seven features without a settings key in `features`
        model = json.loads(MODEL.read_text(encoding="utf-8"))
        ids = {o["id"] for o in model["options"]}
        for option_id in ("player_count", "research_mode"):
            self.assertIn(option_id, ids, option_id)
            self.assertNotIn(option_id, model["non_enhancement_keys"], option_id)
        features = {f["id"] for f in model.get("features", [])}
        for feature_id in (
            "presets",
            "cheats",
            "save_slots",
            "chat",
            "open_rooms",
            "screenshots",
            "rom_hacks",
        ):
            self.assertIn(feature_id, features, feature_id)

    def test_every_feature_anchored_and_complete(self) -> None:
        model = json.loads(MODEL.read_text(encoding="utf-8"))
        levels = set(model["maturity_levels"])
        option_ids = {o["id"] for o in model["options"]}
        for feature in model.get("features", []):
            fid = feature["id"]
            self.assertIn(feature["maturity"], levels, fid)
            self.assertTrue(str(feature["default"]).strip(), fid)
            self.assertTrue(feature["rollback"].strip(), fid)
            self.assertIsInstance(feature["affects_picture"], bool, fid)
            self.assertTrue(feature.get("menu_items") or feature.get("code_files"), fid)
            for ref in feature.get("interacts_with", []):
                self.assertIn(ref, option_ids | {f["id"] for f in model["features"]}, f"{fid}: {ref}")

    def test_each_maturity_has_entry_and_exit_criteria(self) -> None:
        model = json.loads(MODEL.read_text(encoding="utf-8"))
        for name, level in model["maturity_levels"].items():
            self.assertTrue(level["entry"], name)
            self.assertTrue(level["exit"], name)

    def test_experimental_options_have_a_decision(self) -> None:
        model = json.loads(MODEL.read_text(encoding="utf-8"))
        experimental = {o["id"] for o in model["options"] if o["maturity"] == "experimental"}
        experimental |= {f["id"] for f in model.get("features", []) if f.get("maturity") == "experimental"}
        decisions = {d["option"]: d for d in model["experimental_decisions"]}
        self.assertLessEqual(experimental, set(decisions))
        for option_id, decision in decisions.items():
            if option_id not in experimental:
                # a value of a stable option (e.g. layout = wide_dynamic) is
                # allowed to be experimental, but must say which value
                self.assertIn("value", decision, option_id)


if __name__ == "__main__":
    unittest.main()
