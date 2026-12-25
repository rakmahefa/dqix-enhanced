# tests — proofs per feature and packaging contracts

One job: hold the harnesses that prove recompiler, runtime and packaging behavior; pick the suite that covers the change.

## Inputs

- Working (this run): code under test (`recomp/`, `runtime/`, `tools/`, `docs/options.json`, `Makefile`)
- Reference (every run): `CONTEXT.md` (root pipeline), `docs/CONTEXT.md`, per-feature `tests/<feature>/run.sh`

## Process

1. Route by what changed:
   - recompiler / generated semantics → `python3 tests/semantics/run.py 2000`
   - packaging, release, launcher, policy, options model → `python3 -m unittest discover -s tests/packaging -v`
   - Classic mode rendering → `make golden` and `make golden-check` (golden cases live in `tests/golden/cases/`, generated and gitignored)
   - decoder → `python3 tests/verify_decode.py`
   - single feature harnesses → `tests/<feature>/run.sh` (`camerawave`, `convenience`, `coro`, `datawave`, `displaywave`, `interp`, `journal`, `relay_bench`, `relay_tls`, `saves`, `skip_intros`, `speedwave`)
   - GPU/GL checks → `tests/gpu3d/t3d.c`, `tests/gles_pass/driver.c` (driven by packaging tests)
2. `tests/packaging/test_upstream_policy.py` enforces the ownership map; a new tracked path needs a rule in `tools/ownership.py` first.
3. A failing check stops the change; fix the structure or the behavior, not the check.

Do NOT load: every harness; read the one folder matching the change.

## Outputs

- Test artifacts under `tests/golden/cases/`, `tests/golden/corpus/`, and build output under `build/` — never committed.

## Check

- `make test` runs options model, ownership, semantics and packaging tests.
- `make golden-check` verifies the golden diff when rendering changed.
