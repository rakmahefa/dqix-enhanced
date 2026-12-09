"""The C extractor (runtime/rom_extract.c) against the build's own Python
one (tools/extract_rom.py): byte-identical trees on a synthetic ROM, the
launcher's own no-PC pipeline proven against the desktop build's.

The ROM is synthetic — built here, in the test, from the public NDS
format (header, ARM9 with module parameters and autoload blocks, ARM7,
overlays, one of them BLZ-compressed by the test's own encoder) — never
a real one: the first non-negotiable holds, and CI proves the launcher's
prepare step without any game in it.

The equivalence is the strong form: every file the Python writes, the C
writes too, and the two trees compare equal, file for file, byte for
byte — a workspace prepared on a phone is the desktop build's own
game folder.

Skipped when no C compiler is present (a contributor's minimal image).
"""
from __future__ import annotations

import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXTRACTOR = ROOT / "tools" / "extract_rom.py"
DRIVER_C = ROOT / "tests" / "rom_extract" / "driver.c"
ROM_EXTRACT_C = ROOT / "runtime" / "rom_extract.c"
ROM_EXTRACT_H = ROOT / "runtime" / "rom_extract.h"

NITROCODE = struct.pack("<II", 0xDEC00621, 0x2106C0DE)


def u32b(value: int) -> bytes:
    return struct.pack("<I", value)


def blz_decompress(data: bytes) -> bytes:
    """tools/extract_rom.py's decoder, verbatim (the reference the C mirrors)."""
    data = bytearray(data)
    top_hdr = struct.unpack_from("<I", data, len(data) - 8)[0]
    extra = struct.unpack_from("<I", data, len(data) - 4)[0]
    if extra == 0:
        return bytes(data)
    comp_len = top_hdr & 0xFFFFFF
    hdr_len = top_hdr >> 24
    out = bytearray(len(data) + extra)
    out[: len(data)] = data
    src = len(data) - hdr_len
    dst = len(out)
    stop = len(data) - comp_len
    while src > stop:
        src -= 1
        flags = data[src]
        for _ in range(8):
            if src <= stop:
                break
            if flags & 0x80:
                src -= 2
                pair = data[src] | data[src + 1] << 8
                n = (pair >> 12) + 3
                disp = (pair & 0xFFF) + 3
                for _ in range(n):
                    dst -= 1
                    out[dst] = out[dst + disp]
            else:
                src -= 1
                dst -= 1
                out[dst] = data[src]
            flags = (flags << 1) & 0xFF
            if dst <= stop:
                break
    return bytes(out)


def blz_encode(payload: bytes) -> bytes:
    """A minimal greedy backward BLZ encoder for the synthetic ROM: at each
    position (walking down) the longest pair (n<=10, disp>=3) whose source is
    already written and matches, else a literal. Self-checked by the
    caller against the reference decoder above."""
    K = len(payload)
    items = []  # walk order: ('lit', byte) | ('pair', n, disp)
    p = K - 1
    while p >= 0:
        best = None
        for n in range(10, 2, -1):
            if p - n + 1 < 0:
                continue
            for disp in range(3, 4099):
                if p + disp >= K:
                    break
                if all(payload[j] == payload[j + disp] for j in range(p - n + 1, p + 1)):
                    best = (n, disp)
                    break
            if best:
                break
        if best:
            items.append(("pair", best[0], best[1]))
            p -= best[0]
        else:
            items.append(("lit", payload[p]))
            p -= 1
    chunks = []
    for g in range(0, len(items), 8):
        group = items[g : g + 8]
        flags = 0
        body = b""
        for item in reversed(group):
            if item[0] == "lit":
                body += bytes([item[1]])
            else:
                body += struct.pack("<H", ((item[1] - 3) << 12) | (item[2] - 3))
        for i, item in enumerate(group):
            if item[0] == "pair":
                flags |= 0x80 >> i
        chunks.append(body + bytes([flags]))
    stream = b"".join(reversed(chunks))
    expansion = K - len(stream) - 8
    assert expansion > 0, "the synthetic payload does not compress"
    return stream + struct.pack("<II", (8 << 24) | (len(stream) + 8), expansion)


# the synthetic ARM9: a NOP sled for the static program, three autoload
# blocks (two ITCM with a gap between them, one DTCM), the module
# parameters and the nitrocode. The addresses are DQIX-shaped (the
# ITCM below 0x02000000, the DTCM above it) but invented.
A9_LOAD = 0x02000400
A9_ENTRY = A9_LOAD + 0x10
A7_LOAD = 0x037F8000
A7_ENTRY = A7_LOAD + 0x10
STATIC = b"\x00\x00\xa0\xe1" * 64                       # mov r0, r0 — 0x100 bytes
ENTRIES = b"".join(
    u32b(d) + u32b(s) + u32b(bss)
    for d, s, bss in [(0x01000000, 0x20, 8), (0x01000080, 0x10, 4), (0x02FFC000, 0x18, 0xC)]
)
BLOCK_DATA = bytes([0xAB]) * 0x20 + bytes([0xCD]) * 0x10 + bytes([0xEF]) * 0x18
AL_START = A9_LOAD + len(STATIC)
AL_END = AL_START + len(ENTRIES)
AL_DATA = AL_END
SDK = 0x20071029


def build_rom(*, compressed_arm9: bool, game_code: bytes) -> bytes:
    """Assemble a synthetic NDS ROM from the public format."""
    assert len(game_code) == 4
    if compressed_arm9:
        # the program (static + entries + data) compressed; the module
        # parameters ride uncompressed after it, the real layout
        program = STATIC + ENTRIES + BLOCK_DATA
        unit = blz_encode(program)
        assert blz_decompress(unit) == program
        comp_end = A9_LOAD + len(unit)
        params = struct.pack(
            "<7I", AL_START, AL_END, AL_DATA, 0x02001000, 0x02002000, comp_end, SDK
        )
        arm9 = unit + params + NITROCODE
    else:
        params = struct.pack(
            "<7I", AL_START, AL_END, AL_DATA, 0x02001000, 0x02002000, 0, SDK
        )
        arm9 = STATIC + ENTRIES + BLOCK_DATA + params + NITROCODE
    arm7 = bytes(((i * 11 + 5) & 0xFF for i in range(0x40)))

    # two overlays: one stored raw, one BLZ-compressed (decompressed 0x48
    # bytes, its header claims 0x40 of code — the write truncates)
    ov0 = bytes(((i * 13 + 1) & 0xFF for i in range(0x40)))
    ov1_plain = b"\x2d\xe9\xf0\x4f" * 0x12                   # 0x48 bytes
    ov1 = blz_encode(ov1_plain)
    assert blz_decompress(ov1) == ov1_plain
    ov1_code_size = 0x40

    header = bytearray(0x160)
    header[0x00:0x0C] = b"SYNTHDQIX\0\0\0"
    header[0x0C:0x10] = game_code
    header[0x15:0x18] = b"SYN"                               # maker code
    header[0x1B] = 0x00                                      # unit code
    struct.pack_into("<I", header, 0x70, 0x02000710)          # a9 autoload callback
    struct.pack_into("<I", header, 0x74, 0x02000714)          # a7 autoload callback

    rom = bytearray(header)
    a9_off = len(rom)
    rom += arm9
    a7_off = len(rom)
    rom += arm7
    ov0_off = len(rom)
    rom += ov0
    ov1_off = len(rom)
    rom += ov1
    ovt_off = len(rom)
    ovt = struct.pack("<8I", 0, 0x02200000, 0x40, 0x20, 0, 0, 0, 0)
    ovt += struct.pack(
        "<8I", 1, 0x02201000, ov1_code_size, 0x10, 0, 0, 1, 0x01000000 | len(ov1)
    )
    rom += ovt
    fat_off = len(rom)
    rom += u32b(ov0_off) + u32b(ov0_off + len(ov0)) + u32b(ov1_off) + u32b(ov1_off + len(ov1))

    struct.pack_into("<I", rom, 0x20, a9_off)
    struct.pack_into("<I", rom, 0x24, A9_ENTRY)
    struct.pack_into("<I", rom, 0x28, A9_LOAD)
    struct.pack_into("<I", rom, 0x2C, len(arm9))
    struct.pack_into("<I", rom, 0x30, a7_off)
    struct.pack_into("<I", rom, 0x34, A7_ENTRY)
    struct.pack_into("<I", rom, 0x38, A7_LOAD)
    struct.pack_into("<I", rom, 0x3C, len(arm7))
    struct.pack_into("<I", rom, 0x48, fat_off)
    struct.pack_into("<I", rom, 0x50, ovt_off)
    struct.pack_into("<I", rom, 0x54, len(ovt))
    return bytes(rom)


class RomExtractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.cc = shutil.which("cc") or shutil.which("gcc")
        if cls.cc is None:
            raise unittest.SkipTest("no C compiler")
        cls.tmp = tempfile.TemporaryDirectory(prefix="dqix-rom-extract-")
        base = Path(cls.tmp.name)
        cls.roms = {}
        for name, kwargs in (
            ("uncompressed", dict(compressed_arm9=False, game_code=b"YDQE")),
            ("compressed", dict(compressed_arm9=True, game_code=b"YDQE")),
            ("europe", dict(compressed_arm9=True, game_code=b"YDQP")),
        ):
            path = base / f"synthetic-{name}.nds"
            path.write_bytes(build_rom(**kwargs))
            cls.roms[name] = path
        driver = base / "driver"
        subprocess.run(
            [cls.cc, "-O2", "-Wall", "-Wextra", "-Wno-unused-parameter",
             "-I", str(ROOT / "runtime"), str(DRIVER_C), str(ROM_EXTRACT_C),
             "-o", str(driver)],
            check=True, capture_output=True, text=True, timeout=120,
        )
        cls.driver = driver

    @classmethod
    def tearDownClass(cls) -> None:
        if hasattr(cls, "tmp"):
            cls.tmp.cleanup()

    def extract_both(self, rom: Path):
        """Run the Python extractor and the C one on the same ROM."""
        outs = {}
        for side, command in (
            ("py", [sys.executable, str(EXTRACTOR), str(rom)]),
            ("c", [str(self.driver), str(rom)]),
        ):
            out = rom.parent / f"out-{side}-{rom.stem}"
            subprocess.run(
                command + [str(out)],
                check=True, capture_output=True, text=True, timeout=120,
            )
            outs[side] = out
        return outs["py"], outs["c"]

    def assert_trees_equal(self, left: Path, right: Path) -> None:
        left_files = sorted(p.relative_to(left).as_posix() for p in left.rglob("*") if p.is_file())
        right_files = sorted(p.relative_to(right).as_posix() for p in right.rglob("*") if p.is_file())
        self.assertEqual(left_files, right_files, "the two extractors wrote different file sets")
        for name in left_files:
            self.assertEqual(
                (left / name).read_bytes(),
                (right / name).read_bytes(),
                f"the two extractors disagree on {name}",
            )

    def test_equivalence_uncompressed(self) -> None:
        py, c = self.extract_both(self.roms["uncompressed"])
        self.assert_trees_equal(py, c)
        self.assertTrue((c / "arm9" / "itcm.bin").is_file())
        self.assertTrue((c / "arm9" / "dtcm.bin").is_file())

    def test_equivalence_compressed(self) -> None:
        """The BLZ-compressed ARM9: the C decoder against the Python's."""
        py, c = self.extract_both(self.roms["compressed"])
        self.assert_trees_equal(py, c)

    def test_equivalence_europe(self) -> None:
        py, c = self.extract_both(self.roms["europe"])
        self.assert_trees_equal(py, c)

    def test_the_layout_the_runtime_loads(self) -> None:
        """The tree the runtime's overlays_init reads: overlays.yaml with the
        keys its parser sscanf's, and one .bin per overlay."""
        py, _ = self.extract_both(self.roms["compressed"])
        yaml_text = (py / "arm9_overlays" / "overlays.yaml").read_text()
        for needle in ("table_signed: false", "overlays:", "- id: 1", "base_address:",
                      "code_size:", "file_name: ov001.bin", "compressed: true"):
            self.assertIn(needle, yaml_text)
        self.assertTrue((py / "arm9_overlays" / "ov000.bin").is_file())
        self.assertTrue((py / "arm9_overlays" / "ov001.bin").is_file())

    def test_the_launcher_status_names_the_game(self) -> None:
        result = subprocess.run(
            [str(self.driver), str(self.roms["uncompressed"]),
             str(self.roms["uncompressed"].parent / "out-status")],
            capture_output=True, text=True, timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Dragon Quest IX (USA)", result.stderr)
        self.assertIn("extracted ARM9", result.stderr)
        self.assertIn("2 autoload blocks merged", result.stderr)

    def test_a_truncated_file_fails_with_a_message(self) -> None:
        rom = self.roms["uncompressed"]
        short = rom.parent / "short.nds"
        short.write_bytes(rom.read_bytes()[:0x100])
        result = subprocess.run(
            [str(self.driver), str(short), str(rom.parent / "out-short")],
            capture_output=True, text=True, timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("too small to contain a complete Nintendo DS header", result.stderr)

    def test_a_non_ds_file_fails_with_a_message(self) -> None:
        rom = self.roms["uncompressed"].parent / "not-a-rom.nds"
        rom.write_bytes(b"PK\x03\x04 this is a zip file, not a DS ROM" * 10)
        result = subprocess.run(
            [str(self.driver), str(rom), str(rom.parent / "out-notarom")],
            capture_output=True, text=True, timeout=120,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("game-code field is empty or invalid", result.stderr)

    def test_the_runtime_files_exist(self) -> None:
        for path in ("runtime/rom_extract.c", "runtime/rom_extract.h",
                     "tests/rom_extract/driver.c"):
            self.assertTrue((ROOT / path).is_file(), path)


if __name__ == "__main__":
    unittest.main()
