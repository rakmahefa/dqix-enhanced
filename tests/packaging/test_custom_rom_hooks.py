"""A ROM hack's mid-function hook makes the whole function interpreted."""

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "recomp"))
import build  # noqa: E402

BASE = 0x02000000


def branch(at, to):
    return 0xEA000000 | (((to - at - 8) >> 2) & 0xFFFFFF)


class HookTests(unittest.TestCase):
    def find(self, target):
        # push {lr}; b target; pop {pc}
        code = struct.pack("<3I", 0xE92D4000, branch(BASE + 4, target), 0xE8BD8000)
        module = build.Module("main", -1, BASE, code + bytes(0x100))
        func = build.Func(module, "f", BASE, len(code), False)
        module.funcs[BASE] = func
        return build.Recompiler([module]).hooked(func)

    def test_a_branch_into_resident_code_is_a_hook(self):
        self.assertEqual(self.find(0x023D0000), 0x023D0000)

    def test_a_branch_inside_a_module_is_not(self):
        self.assertIsNone(self.find(BASE + 0x40))


if __name__ == "__main__":
    unittest.main()
