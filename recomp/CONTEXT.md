# recomp — ARM9/ARM7 recompiler

One job: translate the extracted game code into C, honoring the project's lists (HLE, interpreter, patches, tags, wraps).

## Inputs

- Working (this run): `build/extract/` (extracted ROM code), `build/region.txt` (usa or eur), `build/region/arm9/` (region-mapped lists and maps when `eur`)
- Reference (every run): `hle.txt`, `interpret.txt`, `patches.txt`, `tags.txt`, `wrap.txt` (ARM9); `hle7.txt` (ARM7)
- Reference (every run): `config/usa/arm9/symbols.txt`, `config/usa/arm9/relocs.txt` and overlay maps under `config/usa/arm9/`
- Do NOT load: `runtime/**` except when checking the target of a HLE/wrap entry.

## Process

1. `python3 recomp/build.py --extract build/extract --config config/usa/arm9 --out build/recomp --hle <cfg>/hle.txt --interpret <cfg>/interpret.txt --patch <cfg>/patches.txt --tags <cfg>/tags.txt --wrap <cfg>/wrap.txt` (exact invocation in `Makefile`, target `recompile-arm9`).
2. `python3 recomp/arm7.py --extract build/extract --out build/recomp7 --hle hle7.txt` (target `recompile-arm7`).
3. `tools/region.py` maps the root lists and maps to `build/region/` for the European ROM; edit the USA lists, never the generated `build/region/` copies.
4. When a wrap is added, update `wrap.txt`, the matching `runtime/<feature>.c` and the option declaration in `docs/options.json` (see `docs/PORTS.md`).

## Outputs

- `build/recomp/` and `build/recomp7/` generated C — never committed, never hand-edited.
- `build/region/` mapped lists for the European ROM.

## Check

- `python3 tests/semantics/run.py 2000` — generated code matches native ARM/Thumb and the interpreter on random inputs.
- `python3 -m unittest discover -s tests/packaging -v` — includes list/makefile contracts (`tests/packaging/test_hle_fallback.py`, `test_makefile.py`, `test_rom_extract.py`).
- `python3 tests/verify_decode.py` — decoder check.
