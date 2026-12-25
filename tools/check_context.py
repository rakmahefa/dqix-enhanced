#!/usr/bin/env python3
"""ICM walk-test check: contracts carry their sections and every link resolves.

Checks the entry catalog (AGENTS.md, under 60 lines), every CONTEXT.md
contract in the tree (Inputs/Process/Outputs/Check), and the relative
Markdown links in those files plus README.md. Generated and external trees
(.git, build, game, release, rom, third_party, __pycache__) are skipped.

Exit code 0 when the walk test passes; failures name the file and target.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SKIP = {".git", "build", "game", "release", "rom", "third_party", "__pycache__"}
REQUIRED = ("## Inputs", "## Process", "## Outputs", "## Check")
LINK = re.compile(r"!?\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
ENTRY_LIMIT = 60
LINKED_FILES = ("AGENTS.md", "CLAUDE.md", "CONTEXT.md", "README.md")


def contracts() -> list[Path]:
    found = []
    for path in ROOT.rglob("CONTEXT.md"):
        rel = path.relative_to(ROOT)
        if any(part in SKIP for part in rel.parts):
            continue
        found.append(path)
    return sorted(found)


def check_sections(problems: list[str]) -> None:
    if not (ROOT / "AGENTS.md").is_file():
        problems.append("AGENTS.md is missing")
        return
    lines = (ROOT / "AGENTS.md").read_text(encoding="utf-8").splitlines()
    if len(lines) >= ENTRY_LIMIT:
        problems.append(f"AGENTS.md is {len(lines)} lines (keep it under {ENTRY_LIMIT})")
    for path in contracts():
        text = path.read_text(encoding="utf-8")
        for heading in REQUIRED:
            if heading not in text:
                problems.append(
                    f"{path.relative_to(ROOT)}: missing section {heading!r}"
                )


def check_links(problems: list[str]) -> None:
    files = [ROOT / name for name in LINKED_FILES if (ROOT / name).is_file()]
    files += contracts()
    seen = set()
    for path in files:
        if path in seen:
            continue
        seen.add(path)
        text = path.read_text(encoding="utf-8")
        for match in LINK.finditer(text):
            target = match.group(1)
            if target.startswith(("http://", "https://", "mailto:", "#")):
                continue
            target = target.split("#", 1)[0].strip()
            if not target:
                continue
            dest = (path.parent / target).resolve()
            try:
                dest.relative_to(ROOT)
            except ValueError:
                problems.append(
                    f"{path.relative_to(ROOT)}: link leaves the repository: {target}"
                )
                continue
            if not dest.exists():
                problems.append(
                    f"{path.relative_to(ROOT)}: broken link: {target}"
                )


def main() -> int:
    problems: list[str] = []
    check_sections(problems)
    check_links(problems)
    if problems:
        for problem in problems:
            print(f"check_context: {problem}", file=sys.stderr)
        return 1
    print(f"check_context: ok — {len(contracts())} contracts, links resolve")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
