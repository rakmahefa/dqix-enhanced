# docs — reference and generated maps

One job: hold the stable reference documents and the generated maps; route each question to one page.

## Inputs

- Working (this run): `docs/options.json` (single declaration of every option), `tools/ownership.py` (ownership rules), `tools/map_index.py` (map generator), `config/usa/arm9/**`, `runtime/**`, `recomp/**`, `wrap.txt`
- Reference (every run): `README.md` (player-facing guide; not an agent catalog)

## Process

1. Pick the page by question:
   - game routine / address / who calls what → `docs/MAP.md` (human) or `docs/map-index.json` (machine); both generated.
   - is this path ours? → `docs/OWNERSHIP.md` (generated).
   - option keys, maturity, rollback → `docs/OPTIONS.md` (generated) and `docs/options.json` (source of truth).
   - ported feature map and waves → `docs/PORTS.md`.
   - release artifact contract and CI budgets → `docs/RELEASE.md`.
   - code review findings → `docs/REVIEW.md`.
   - measured performance baseline → `docs/PERF.md`.
   - credits, decompilation and third-party notices → `docs/CREDITS.md`.
2. Regenerate generated pages instead of editing them: `python3 tools/options_model.py --write`, `python3 tools/ownership.py --write`, `python3 tools/map_index.py`.
3. Keep one home per fact; link to `docs/OPTIONS.md`/`docs/CREDITS.md` from `README.md` rather than duplicating.

Do NOT load: the whole `docs/` tree or `docs/map-index.json` unless the task really is about the game map.

## Outputs

- Edited reference docs in `docs/`.
- Regenerated `docs/OPTIONS.md`, `docs/OWNERSHIP.md`, `docs/MAP.md`, `docs/map-index.json`.

## Check

- `python3 tools/options_model.py` and `python3 tools/ownership.py` pass (packaging tests also assert `docs/OWNERSHIP.md` is not stale).
- Relative links in `docs/CONTEXT.md` resolve.
