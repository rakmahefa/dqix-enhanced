"""The all-interpreted game (the APK template, whose generated tables are
empty) must reach the same native SDK stand-ins the generated tables give a
ROM build: hle.txt / hle7.txt name them, dispatch.c's hle_fallback finds them
by address when the tables do not. Without it the interpreter ran the SDK's
real context-switch code on the runtime's coroutine threads - zero thread
switches, no VBlank handled past the first, a black screen and no sound on the
first device run (2026-12-09). ROM-free: the lists and the table are compared
as text, so the two cannot drift apart unseen.
"""
from __future__ import annotations

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def listed(path: Path) -> dict[int, str]:
    """address -> the name in the trailing comment, for the data lines."""
    out: dict[int, str] = {}
    for line in path.read_text().splitlines():
        m = re.match(r"^(?:main|itcm|a7w)\s+([0-9a-fA-F]{8})\s+(\w+)?", line)
        if m:
            out[int(m.group(1), 16)] = m.group(2) or ""
    return out


class HleFallbackTests(unittest.TestCase):
    def setUp(self) -> None:
        self.src = (ROOT / "runtime" / "dispatch.c").read_text()

    def test_every_listed_address_is_in_the_fallback(self) -> None:
        for name in ("hle.txt", "hle7.txt"):
            addrs = listed(ROOT / name)
            self.assertTrue(addrs, name)
            for addr in addrs:
                self.assertRegex(self.src, rf"0x{addr:08x}", f"{name}: {addr:08x} missing from hle_fallback")

    def test_the_fallback_has_no_address_the_lists_lack(self) -> None:
        known = set(listed(ROOT / "hle.txt")) | set(listed(ROOT / "hle7.txt"))
        body = self.src.split("hle_fallback(Core* k, uint32_t key) {", 1)[1].split("\n}\n", 1)[0]
        for m in re.finditer(r"0x(0[0-9a-f]{7})", body):
            self.assertIn(int(m.group(1), 16), known, m.group(0))

    def test_thread_switch_entries_pop_their_return(self) -> None:
        # the two interrupt-time switches end with pop {pc} in the real code
        self.assertEqual(self.src.count("HLE_POPS_PC, 0x"), 2)
        interp = (ROOT / "runtime" / "interp.c").read_text()
        self.assertIn("HLE_POPS_PC", interp)


if __name__ == "__main__":
    unittest.main()
