# tools — build, launcher, release, cheats and relay helpers

One job: hold the scripts the build, launcher, release and maintenance tasks call; pick the right tool by job.

## Inputs

- Working (this run): `rom/dqix.nds` (for ROM tools), `build/` intermediates, `android/app/**` (for APK tools)
- Reference (every run): `Makefile` targets, `docs/RELEASE.md` (artifact contract), `docs/options.json` (options model), `docs/OWNERSHIP.md` (ownership map)
- Do NOT load: every script; read the one matching the job below.

## Process

1. Route by job:
   - ROM checks / extraction / region mapping → `tools/check-rom.py`, `tools/extract_rom.py`, `tools/region.py`, `tools/rom_icon.py`, `tools/rom-unzip.ps1`.
   - Options declaration and generated docs → `tools/options_model.py`, `docs/options.json`, `docs/OPTIONS.md`.
   - Ownership map → `tools/ownership.py`, `docs/OWNERSHIP.md`.
   - Game map → `tools/map_index.py`, `docs/MAP.md`, `docs/map-index.json`.
   - Launcher build and packaging → `tools/launcher/` (`Makefile`, `launcher.cpp`, `package.py`, `payload.py`, `embed_assets.py`, `convert-screenshots.py`), `make launcher`, `make release`.
   - Release zips → `tools/make-release.py` with `tools/launcher/package.py` (`docs/RELEASE.md`).
   - Cheats / live codes → `tools/cheats/` (`catalog.py`, `usrcheat.py`, `livepatch.py`, `rom_text.py`, `apply_code_mods.py`).
   - Relay / research / updates → `tools/relay/`, `tools/research/`, `tools/update/`.
   - Player run scripts → `tools/play.sh`, `tools/play.bat`, `tools/where.sh`.
2. Run scripts from the repository root with `python3 tools/<script>.py ...` as documented in their header or the `Makefile` target.
3. Generated outputs belong in `build/` (never committed).

Do NOT load: `tools/relay/*` or `tools/research/*` when editing the launcher.

## Outputs

- Build artifacts under `build/`; release archives under `build/release/` via `make release`; launcher binary under `build/launcher/` — never committed.
- Tracked generated docs only via `--write` on `options_model.py` / `ownership.py` and `map_index.py`.

## Check

- `python3 -m unittest discover -s tests/packaging -v` — release, artifact, launcher, packaging and policy contracts.
- `python3 tools/check_context.py` — ICM walk test: entry size, contract sections, relative links.
- `python3 tools/options_model.py` and `python3 tools/ownership.py` — model and ownership checks.
- `python3 -m compileall -q tools` — tools syntax.
