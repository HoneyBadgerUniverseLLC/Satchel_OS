#!/usr/bin/env python3
"""Lightweight repository and offline handbook checks, without network access."""
from __future__ import annotations

import argparse
import posixpath
import re
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
LINK = re.compile(r'!?\[[^\]\n]+\]\(\s*(<?[^\s)>]+>?)(?:\s+["\'][^"\']*["\'])?\s*\)')
ACTIVE = (
    "README.md", "SECURITY.md", "docs/HANDBOOK.md", "docs/INSTRUCTIONS.md",
    "docs/INSTALL.md", "docs/WIFI.md", "docs/USER_GUIDE.md",
    "docs/USER_REFERENCE.md", "docs/QUICK_REFERENCE.md", "docs/COMMANDS.md",
    "docs/WORKFLOWS.md", "docs/PROGRAMMING.md", "docs/TROUBLESHOOTING.md",
    "docs/RELEASE-HISTORY.md", "docs/TECHNICAL_REFERENCE.md",
    "docs/ARCHITECTURE.md", "docs/TUTORIAL.md", "docs/SATCHEL-DEPOT.md",
    "docs/SATCHEL7-REMOTE-CONSOLE.md", "docs/HB-LINK.md",
)
FEATURES = ("hbwork", "commander2", "navigator", "depot",
            "schedule", "taskmgr", "power", "rconsole")


def without_fences(text: str) -> str:
    lines = []
    fence = None
    for line in text.splitlines(keepends=True):
        match = re.match(r"^\s*(" + chr(96) + r"{3,}|~{3,})", line)
        if match:
            marker = match.group(1)
            if not fence:
                fence = marker
                continue
            if marker.startswith(fence):
                fence = None
                continue
        if not fence:
            lines.append(line)
    return "".join(lines)


def local_destination(source: str, link: str) -> str | None:
    target = urlsplit(link.strip("<>"))
    if target.scheme or target.netloc or not target.path:
        return None
    path = unquote(target.path)
    return posixpath.normpath(posixpath.join(posixpath.dirname(source), path))


def link_errors(entries: dict[str, bytes], all_paths: set[str] | None = None) -> tuple[list[str], int]:
    """Validate local file/directory targets; external URLs are deliberately not fetched."""
    paths = set(entries) if all_paths is None else all_paths
    errors = []
    count = 0
    for name, data in sorted(entries.items()):
        if not name.endswith(".md"):
            continue
        for match in LINK.finditer(without_fences(data.decode("utf-8"))):
            destination = local_destination(name, match.group(1))
            if destination is None:
                continue
            count += 1
            if destination.startswith("../") or (
                destination not in paths and not any(p.startswith(destination.rstrip("/") + "/") for p in paths)
            ):
                errors.append(f"{name}: unresolved {match.group(1)}")
    return errors, count


def repository_entries(root: Path) -> tuple[dict[str, bytes], set[str]]:
    entries = {}
    paths = set()
    excluded = {".git", "build", ".venv", "__pycache__", "pico-sdk"}
    for directory in ("docs", "licenses", "standalone-apps", "picocalc", "tools", "store", ".github"):
        base = root / directory
        for p in base.rglob("*"):
            rel = p.relative_to(root)
            if any(part in excluded or part.startswith("build-") for part in rel.parts):
                continue
            if p.is_file():
                paths.add(rel.as_posix())
                if p.suffix == ".md":
                    entries[rel.as_posix()] = p.read_bytes()
    for p in root.iterdir():
        if p.is_file():
            paths.add(p.name)
            if p.suffix == ".md":
                entries[p.name] = p.read_bytes()
    return entries, paths


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root
    version = (root / "VERSION").read_text().strip()
    entries, paths = repository_entries(root)
    errors, count = link_errors(entries, paths)
    for name in ACTIVE:
        if name not in entries:
            errors.append(f"missing active 7.0 manual: {name}")
    # Preserve dated historical documents; enforce current installation paths only.
    for name in ("docs/INSTRUCTIONS.md", "docs/USER_GUIDE.md"):
        text = entries.get(name, b"").decode()
        if f"SatchelOS_v{version}_pico.uf2" not in text:
            errors.append(f"{name}: missing current released Pico filename")
        for old in re.findall(r"(?:releases/(?:tag|download)/v|SatchelOS_v)(\d+\.\d+\.\d+)", text):
            if old != version:
                errors.append(f"{name}: obsolete release link/name {old}")
        if re.search(r"Satchel/OS [3456]\.0(?:\.0)? User Guide", text):
            errors.append(f"{name}: obsolete manual title")
    for name in ("docs/QUICK_REFERENCE.md", "docs/USER_REFERENCE.md"):
        text = entries.get(name, b"").decode()
        if "Pause for N seconds" in text:
            errors.append(f"{name}: sleep units must be milliseconds")
        for command in FEATURES:
            if command not in text:
                errors.append(f"{name}: missing 7.0 command {command}")
    if f"## [{version}]" not in entries.get("docs/CHANGELOG.md", b"").decode():
        errors.append("CHANGELOG: missing released version heading")
    if errors:
        for error in errors:
            print(error, file=sys.stderr)
        return 1
    print(f"PASS {len(ACTIVE)} active manuals; {count} local Markdown links; release {version}; feature coverage")
    return 0


if __name__ == "__main__":
    sys.exit(main())
