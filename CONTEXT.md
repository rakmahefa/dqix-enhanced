# dqix-enhanced — build and validation pipeline

One job: turn the owner's own ROM into the native PC game and its release artifacts, keeping ROM-derived output out of git.

## Inputs

- Working (this run): `rom/dqix.nds` (the owner's ROM, ignored by git; scripted as `ROM=/path/to/dqix.nds`)
- Reference (every run): recompiler lists `hle.txt`, `hle7.txt`, `interpret.txt`, `patches.txt`, `tags.txt`, `wrap.txt`
- Reference (every run): `config/usa/arm9/symbols.txt` and `config/usa/arm9/relocs.txt`
- Reference (every run): `Makefile`, `build.mk`, `tools/`, `recomp/`, `runtime/`, `docs/options.json`
- Do NOT load: `docs/MAP.md` or `docs/map-index.json` for ordinary edits (2.4 MB generated game map; use only for game-routine questions), `rom/*.nds` bytes, `third_party/**` internals.

## Process

1. Check the ROM: `make check-rom ROM=/path/to/dqix.nds`.
2. Extract and detect the region: `make extract ROM=...`, `make region ROM=...` (`build/extract/`, `build/region.txt`).
3. Recompile both CPUs: `make recompile-arm9 ROM=...`, `make recompile-arm7 ROM=...` (`build/recomp/`, `build/recomp7/`).
4. Compile and assemble: `make build ROM=...` (`build/obj/`, `game/dqix`, `game/dqixcore.so`).
5. Run the checks: `make test`, and `make golden-check` when rendering/options changed.
6. Release: `make release` (see `docs/RELEASE.md`); Android: `make android` (see `android/CONTEXT.md`).

All stages run from the repository root. Outputs go to `build/` and `game/` (gitignored).

## Outputs

- `game/dqix` + `game/dqixcore.so` (or `game/dqix.exe` + `game/dqixcore.dll` on Windows) — never committed.
- `build/` intermediates — never committed.
- Tracked docs only change through `tools/options_model.py --write` (`docs/OPTIONS.md`), `tools/ownership.py --write` (`docs/OWNERSHIP.md`), `tools/map_index.py` (`docs/MAP.md`, `docs/map-index.json`).

## Check

- `python3 tools/options_model.py` — options declaration and generated table are valid and in sync.
- `python3 tools/ownership.py` — every tracked path has one ownership rule.
- `python3 tests/semantics/run.py 2000` — recompiler vs native semantics.
- `python3 tools/check_context.py` — entry file, contract sections and relative links.
- `python3 -m unittest discover -s tests/packaging -v` — packaging, release and policy contracts.
- `make test` runs all of these; a failure stops the change there.
