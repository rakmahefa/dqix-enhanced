# docs — reference and generated maps

One job: hold the stable reference documents and the generated maps; route each question to one page.

## Inputs

- Working (this run): `docs/options.json` (single declaration of every option), `tools/ownership.py` (ownership rules), `tools/map_index.py` (map generator), `config/usa/arm9/**`, `runtime/**`, `recomp/**`, `wrap.txt`
- Reference (every run): `README.md` (player-facing guide; not an agent catalog), `CHANGELOG.md` (recent fork changes)

## Process

1. Pick the page by question:
   - game routine / address / who calls what → [MAP.md](MAP.md) (human) or `docs/map-index.json` (machine); both generated.
   - is this path ours? → [OWNERSHIP.md](OWNERSHIP.md) (generated).
   - option keys, maturity, rollback → [OPTIONS.md](OPTIONS.md) (tables generated) and [options.json](options.json) (source of truth).
   - ported feature map and waves → [PORTS.md](PORTS.md).
   - release artifact contract and CI budgets → [RELEASE.md](RELEASE.md).
   - code review findings → [REVIEW.md](REVIEW.md).
   - measured performance baseline → [PERF.md](PERF.md).
   - credits, decompilation and third-party notices → [CREDITS.md](CREDITS.md).
   - recent fork changes → [../CHANGELOG.md](../CHANGELOG.md).
   - Android build and APK flow → [../android/README.md](../android/README.md) and [../android/CONTEXT.md](../android/CONTEXT.md).
2. Regenerate generated pages instead of editing them: `python3 tools/options_model.py --write`, `python3 tools/ownership.py --write`, `python3 tools/map_index.py`.
3. Keep one home per fact; link to `docs/OPTIONS.md`/`docs/CREDITS.md` from `README.md` rather than duplicating.

Do NOT load: the whole `docs/` tree or `docs/map-index.json` unless the task really is about the game map.

## Outputs

- Edited reference docs in `docs/`.
- Regenerated `docs/OPTIONS.md`, `docs/OWNERSHIP.md`, `docs/MAP.md`, `docs/map-index.json`.

## Check

- `python3 tools/options_model.py` and `python3 tools/ownership.py` pass (packaging tests also assert `docs/OWNERSHIP.md` is not stale).
- Relative links in `docs/CONTEXT.md` resolve.
