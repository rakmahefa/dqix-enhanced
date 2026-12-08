#!/usr/bin/env python3
"""Create the Linux release archives: the launcher+payload product and the source.

Since M5 the release is two downloads, not one:

- ``DQIX-Enhanced-<version>-Linux-<arch>.tar.gz`` — the product: dqix-launcher
  and the SDL2 payload, per architecture, small enough to download again;
- ``DQIX-Enhanced-<version>-source.tar.gz`` — the build materials: the source
  snapshot, identical on every architecture, published once per version.

Both carry the same root directory (``DQIX-Enhanced/``), so extracting the two
archives into the same folder merges them into the layout the launcher already
searches (it finds ``source/`` beside itself).
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import platform
import shutil
import subprocess
import tarfile
from pathlib import Path


def command(args: list[str], cwd: Path) -> str:
    return subprocess.run(
        args, cwd=cwd, check=True, capture_output=True, text=True
    ).stdout.strip()


def normalise(info: tarfile.TarInfo) -> tarfile.TarInfo:
    """Strip what changes between runs from an archive member."""
    info.uid = info.gid = 0
    info.uname = info.gname = ""
    info.mtime = 0
    return info


def digest(path: Path) -> str:
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def write_archive(staging: Path, archive: Path) -> None:
    """Same commit ⇒ same archive: entries sorted, owner and timestamps fixed,
    and a gzip header without a name or a current time."""
    entries = [staging, *sorted(staging.rglob("*"), key=lambda p: p.relative_to(staging).as_posix())]
    with archive.open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, compresslevel=6, mtime=0) as gz:
            with tarfile.open(fileobj=gz, mode="w", format=tarfile.PAX_FORMAT) as tar:
                for path in entries:
                    relative = path.relative_to(staging).as_posix()
                    arcname = staging.name if relative == "." else f"{staging.name}/{relative}"
                    tar.add(path, arcname=arcname, recursive=False, filter=normalise)


def write_sums(out: Path, name: str, archive: Path) -> Path:
    sums = out / name
    sums.write_text(f"{digest(archive)}  {archive.name}\n", encoding="ascii")
    return sums


def host_arch() -> str:
    arch = platform.machine().lower()
    return "arm64" if arch in {"aarch64", "arm64"} else "x86_64"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--launcher", type=Path, required=True)
    parser.add_argument("--payload", type=Path, required=True)
    parser.add_argument(
        "--source", type=Path, required=True,
        help="the source snapshot directory (tools/launcher/payload.py --source-out);"
             " it ships in its own architecture-independent archive",
    )
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--version", default="")
    args = parser.parse_args()

    repo = args.repo.resolve()
    launcher = args.launcher.resolve()
    payload = args.payload.resolve()
    source = args.source.resolve()
    out = args.out.resolve()
    if not launcher.is_file() or not launcher.stat().st_mode & 0o111:
        raise SystemExit(f"launcher is missing or not executable: {launcher}")
    manifest_path = payload / "payload.json"
    if not manifest_path.is_file():
        raise SystemExit(f"payload manifest is missing: {manifest_path}")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    for required in (
        "include/SDL2/SDL.h",
        "lib/libSDL2-2.0.so.0",
    ):
        if not (payload / required).exists():
            raise SystemExit(f"payload is incomplete: {required}")
    for required in (
        "Makefile",
        "recomp/build.py",
        "runtime/version.h",
        "third_party/imgui/imgui.h",
    ):
        if not (source / required).exists():
            raise SystemExit(
                f"source snapshot is incomplete: {required}"
                " (build it with: python3 tools/launcher/payload.py --source-out DIR)"
            )

    arch = host_arch()
    version = args.version or manifest.get("version") or command(["git", "rev-parse", "--short=12", "HEAD"], repo)
    out.mkdir(parents=True, exist_ok=True)

    # --- the product archive: launcher + SDL2 payload, per architecture ------
    staging = out / "DQIX-Enhanced"
    if staging.exists():
        shutil.rmtree(staging)
    staging.mkdir(parents=True)

    shutil.copy2(launcher, staging / "dqix-launcher")
    shutil.copytree(payload, staging / "payload", symlinks=True)
    shutil.copy2(repo / "LICENSE", staging / "LICENSE")
    shutil.copy2(repo / "README.md", staging / "README.md")
    provenance = (
        f"Source commit: {manifest.get('source_commit', 'unknown')}\n"
        f"Payload version: {manifest.get('version', version)}\n"
    )
    (staging / "SOURCE-COMMIT.txt").write_text(provenance, encoding="utf-8")
    (staging / "INSTALL-LINUX.txt").write_text(
        "DQIX Enhanced — Linux release\n"
        "==============================\n\n"
        "This is one of two downloads that make the product:\n"
        "1. this archive — dqix-launcher and the SDL2 runtime, for your architecture;\n"
        "2. the source archive — DQIX-Enhanced-<version>-source.tar.gz, the SAME\n"
        "   version, architecture-independent, downloaded once.\n\n"
        "Setup:\n"
        "1. Download both, then extract the two archives into the same folder\n"
        "   (both carry a DQIX-Enhanced directory; they merge). Do not launch\n"
        "   from inside an archive.\n"
        "2. Open the DQIX-Enhanced folder and run ./dqix-launcher.\n"
        "3. Drop your own USA or European Dragon Quest IX .nds ROM onto the window.\n"
        "4. Follow Your ROM, Tools, Options, Build and Play.\n\n"
        "Python 3 and PyYAML are supplied by your Linux distribution.\n"
        "A C compiler, GNU Make and OpenGL development headers are installed by\n"
        "the launcher when missing. SDL2 is bundled here. No ROM or generated\n"
        "game code is distributed. The default workspace and all saves remain\n"
        "in your user data directory.\n",
        encoding="utf-8",
    )

    archive = out / f"DQIX-Enhanced-{version}-Linux-{arch}.tar.gz"
    write_archive(staging, archive)
    sums = write_sums(out, f"SHA256SUMS-Linux-{arch}.txt", archive)
    print(f"release: {archive} ({archive.stat().st_size:,} bytes)")
    print(f"release: {sums}")
    shutil.rmtree(staging)

    # --- the source archive: build materials, once per version ---------------
    source_staging = out / "DQIX-Enhanced"
    if source_staging.exists():
        shutil.rmtree(source_staging)
    source_staging.mkdir(parents=True)
    shutil.copytree(source, source_staging / "source", symlinks=True)
    (source_staging / "SOURCE-COMMIT.txt").write_text(provenance, encoding="utf-8")
    source_archive = out / f"DQIX-Enhanced-{version}-source.tar.gz"
    write_archive(source_staging, source_archive)
    source_sums = write_sums(out, "SHA256SUMS-source.txt", source_archive)
    print(f"release: {source_archive} ({source_archive.stat().st_size:,} bytes)")
    print(f"release: {source_sums}")
    shutil.rmtree(source_staging)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
