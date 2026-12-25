# DQIX Enhanced — agent entry

Native PC recompilation of Dragon Quest IX (fork of sackchief's dqix-enhanced).
No game code, ROM or build output is committed. Player guide: [README.md](README.md).

## Where to live

| Folder | Holds |
|---|---|
| `recomp/` | ARM9/ARM7 recompiler (Python) |
| `runtime/` | C runtime: wraps, GPU/GL, SDL frontend, network, options |
| `tools/` | build, launcher, release, cheats, relay, research, checks |
| `tests/` | semantic, golden, packaging and per-option C harnesses |
| `docs/` | reference docs, generated maps ([docs/CONTEXT.md](docs/CONTEXT.md)) |
| `config/` | USA symbol maps derived from the decompilation |
| `android/` | Gradle launcher APK project ([android/README.md](android/README.md)) |
| root `*.txt` | recompiler lists: `hle.txt`, `hle7.txt`, `interpret.txt`, `patches.txt`, `tags.txt`, `wrap.txt` |

## Route by task

| If… | Read first | Then stop at |
|---|---|---|
| building / running the game | [CONTEXT.md](CONTEXT.md) | `make test` |
| adding or fixing a hook/wrap | [runtime/CONTEXT.md](runtime/CONTEXT.md), `wrap.txt`, `docs/PORTS.md` | `make test`, `make golden-check` |
| touching the recompiler | [recomp/CONTEXT.md](recomp/CONTEXT.md) | `python3 tests/semantics/run.py 2000` |
| touching a tool, launcher or release | [tools/CONTEXT.md](tools/CONTEXT.md), `docs/RELEASE.md` | `make test`, `make release` |
| adding or running a test | [tests/CONTEXT.md](tests/CONTEXT.md) | the suite named there |
| Android build / APK | [android/CONTEXT.md](android/CONTEXT.md), `android/README.md` | `python3 -m unittest discover -s tests/packaging` |
| asking "what is this doc for?" | [docs/CONTEXT.md](docs/CONTEXT.md) | — |
| adding a tracked file | `tools/ownership.py` | `python3 tools/ownership.py` |

## Rules

- Every tracked path needs a rule in `tools/ownership.py` (first match wins).
- Never commit ROM-derived output: `build/`, `game/`, `release/`, `rom/*.nds`, `tests/golden/cases/`.
- Never hand-edit generated files: `docs/OWNERSHIP.md`, `docs/MAP.md`, `docs/map-index.json`, `docs/OPTIONS.md`.
- Each working folder's `CONTEXT.md` names its inputs, commands, outputs and check.
- Paths in contracts are relative to the repository root unless linked.
