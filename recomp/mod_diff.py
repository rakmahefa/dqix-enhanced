"""What a ROM hack changed, compared with the untouched cartridge.

A function the hack changed, or that its new code enters in the middle, is run by
the interpreter. Everything else is recompiled as usual. Both ROMs stay local.
"""

import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from extract_rom import NITROCODE, blz_decompress  # noqa: E402

MAIN_RAM, DTCM = 0x02000000, 0x027E0000


def resident_blocks(rom):
    """The hack's autoload blocks in main RAM (tools/extract_rom.py leaves them out)."""
    off, _, load, size = struct.unpack_from("<4I", rom, 0x20)
    arm9 = bytearray(rom[off:off + size])
    p = arm9.find(NITROCODE) - 0x1C
    if p < 0:
        raise SystemExit("mod_diff: no ARM9 module parameters in the ROM")
    start, end, data, _, _, comp_end = struct.unpack_from("<6I", arm9, p)
    if comp_end:
        n = comp_end - load
        arm9 = bytearray(blz_decompress(arm9[:n]) + arm9[n:])
    pos, blocks = data - load, []
    for entry in range(start - load, end - load, 12):
        dest, length, _ = struct.unpack_from("<3I", arm9, entry)
        if MAIN_RAM <= dest < DTCM:
            blocks.append((dest, bytes(arm9[pos:pos + length])))
        pos += length
    return blocks


def branch_target(pc, word):
    """Where an ARM B/BL at pc goes, or None."""
    if (word >> 25) & 7 != 5 or word >> 28 == 0xF:
        return None
    imm = word & 0xFFFFFF
    if imm & 0x800000:
        imm -= 0x1000000
    return (pc + 8 + imm * 4) & 0xFFFFFFFF


def words(base, data):
    for i in range(0, len(data) - 3, 4):
        yield base + i, struct.unpack_from("<I", data, i)[0]


class ModDiff:
    def __init__(self, mods, clean_mods, blocks=()):
        self.clean = {m.name: m for m in clean_mods}
        targets = set()
        for base, data in blocks:                       # the hack's own code
            for pc, word in words(base, data):
                t = branch_target(pc, word)
                if t is not None:
                    targets.add(t)
                if MAIN_RAM <= word < MAIN_RAM + 0x400000:   # an address it may jump through
                    targets.add(word & ~1)
        for m in mods:                                  # and the words it rewrote
            clean = self.clean.get(m.name)
            old = dict(words(clean.base, clean.data)) if clean else {}
            for pc, word in words(m.base, m.data):
                if old.get(pc) != word:
                    t = branch_target(pc, word)
                    if t is not None:
                        targets.add(t)
        targets = sorted(targets)
        self.ranges = {}                                # module -> touched [start, end)
        for m in mods:
            for f in list(m.funcs.values()):
                end = f.addr + max(f.size, 4)
                if self.differs(m, f.addr, end) or any(f.addr < t < end for t in targets):
                    self.ranges.setdefault(m.name, []).append((f.addr, end))

    def differs(self, mod, start, end):
        clean = self.clean.get(mod.name)
        if clean is None or start < clean.base or end > clean.end:
            return True
        return mod.data[start - mod.base:end - mod.base] != clean.data[start - clean.base:end - clean.base]

    def touched(self, fn):
        """Also true for code found later: a new entry inside a touched function, or new code."""
        if self.differs(fn.module, fn.addr, fn.addr + max(fn.size, 4)):
            return True
        return any(a <= fn.addr < b for a, b in self.ranges.get(fn.module.name, ()))
