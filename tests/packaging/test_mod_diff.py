"""What a ROM hack changed is interpreted; the rest stays recompiled."""

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "recomp"))
import build  # noqa: E402
import mod_diff  # noqa: E402

BASE, RESIDENT, NOP, RET = 0x02000000, 0x023D0000, 0xE1A00000, 0xE12FFF1E


def module(words):
    """Functions of four words each."""
    m = build.Module("main", -1, BASE, struct.pack(f"<{len(words)}I", *words))
    for a in range(BASE, m.end, 16):
        m.funcs[a] = build.Func(m, "f", a, 16, False)
    return m


def branch(at, to):
    return 0xEA000000 | (((to - at - 8) >> 2) & 0xFFFFFF)


class ModDiffTests(unittest.TestCase):
    def touched(self, changed=None, resident=()):
        clean = [NOP, NOP, NOP, RET] * 3
        words = list(clean)
        for i, w in (changed or {}).items():
            words[i] = w
        mod = module(words)
        blocks = [(RESIDENT, struct.pack(f"<{len(resident)}I", *resident))] if resident else []
        diff = mod_diff.ModDiff([mod], [module(clean)], blocks)
        return [diff.touched(f) for f in mod.funcs.values()]

    def test_an_identical_rom_changes_nothing(self):
        self.assertEqual(self.touched(), [False, False, False])

    def test_a_patched_function(self):
        self.assertEqual(self.touched({5: 0xE3A00001}), [False, True, False])

    def test_resident_code_returning_into_the_middle(self):
        self.assertEqual(self.touched(resident=[branch(RESIDENT, BASE + 36)]), [False, False, True])

    def test_a_call_to_an_entry_is_not_a_change(self):
        self.assertEqual(self.touched(resident=[branch(RESIDENT, BASE + 32)]), [False, False, False])

    def test_a_new_entry_inside_a_patched_function(self):
        clean = [NOP, NOP, NOP, RET]
        mod = module([0xE3A00001, NOP, NOP, RET])
        diff = mod_diff.ModDiff([mod], [module(clean)])
        self.assertTrue(diff.touched(build.Func(mod, "mid", BASE + 8, 8, False)))


if __name__ == "__main__":
    unittest.main()
