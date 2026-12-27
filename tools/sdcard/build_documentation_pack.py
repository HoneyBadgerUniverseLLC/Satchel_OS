#!/usr/bin/env python3
"""Build a reproducible, repository-shaped offline Satchel/OS handbook.

No firmware, packages, media, private data or user files are included.
Source-only targets omitted from the ZIP are explicit pinned online links.
Run from a clean committed maintenance checkout for the published supplement.
"""
from __future__ import annotations

import argparse
import posixpath
import subprocess
import sys
import zipfile
from pathlib import Path
from urllib.parse import quote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "quality"))
from check_docs import LINK, link_errors, local_destination  # noqa: E402

REPO = "https://github.com/HoneyBadgerUniverseLLC/Satchel_OS"
FIXED_DATE = (2024, 1, 1, 0, 0, 0)
SUPPORT_DOCS = (
    "README.md", "ABOUT.md", "SECURITY.md", "CONTRIBUTING.md", "CODE_OF_CONDUCT.md", "LICENSE",
    "LICENSE-MIT-LEGACY", "LICENSE-TESSERAGRID-MIT", "NOTICE-HB.md",
    "hb-classic-banner.svg", "picocalc/README.md",
    "picocalc/sdk-patches/README.md", "picocalc/src/media/LICENSE.minimp3",
    "picocalc/src/media/README.md", "standalone-apps/README.md",
    "standalone-apps/LICENSE", "tools/sdk/README.md", "tools/sdk/LICENSE",
    "tools/hub/README.md", "tools/hub/template/README.md",
    "tools/hub/depot-packages/RADIX.md", "tools/mdev/README.md",
    "tools/sim/README.md",
)


def revision() -> str:
    try:
        return subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"],
                                       text=True, stderr=subprocess.DEVNULL).strip()
    except (FileNotFoundError, subprocess.CalledProcessError):
        return "v" + (ROOT / "VERSION").read_text().strip()


def documentation_entries(version: str, ref: str | None = None) -> dict[str, bytes]:
    ref = ref or revision()
    names = set(SUPPORT_DOCS)
    for directory in ("docs", "licenses"):
        for path in (ROOT / directory).rglob("*"):
            if path.is_file() and not path.is_symlink() and not any(
                part.startswith(".") for part in path.relative_to(ROOT).parts
            ):
                if path.suffix.lower() in (".md", ".txt", ".svg", ".png", ".jpg", ".jpeg",
                                           ".tsv", ".json", ".rst") or path.name.endswith("SHA256SUMS"):
                    names.add(path.relative_to(ROOT).as_posix())
    entries = {name: (ROOT / name).read_bytes() for name in sorted(names)
               if (ROOT / name).is_file()}

    def recast(name: str, data: bytes) -> bytes:
        text = data.decode("utf-8")
        # Preserve the code blocks verbatim. In prose only, keep bundled
        # references local and send omitted source paths to exact repository revision.
        lines = text.splitlines(keepends=True)
        fence = None
        for i, line in enumerate(lines):
            stripped = line.lstrip()
            mark = next((m for m in (chr(96)*3, "~~~") if stripped.startswith(m)), None)
            if mark:
                fence = None if fence == mark else (mark if fence is None else fence)
                continue
            if fence:
                continue

            def change(match):
                link = match.group(1)
                target = local_destination(name, link)
                if target is None:
                    return match.group(0)
                if target in entries or any(p.startswith(target.rstrip("/") + "/") for p in entries):
                    return match.group(0)
                original = ROOT / target
                if not original.exists():
                    raise ValueError(f"{name}: unknown source target {target}")
                kind = "tree" if original.is_dir() else "blob"
                anchor = urlsplit(link.strip("<>")).fragment
                new = f"{REPO}/{kind}/{ref}/{quote(target, safe='/')}"
                if anchor:
                    new += "#" + anchor
                start = match.start(1) - match.start()
                end = match.end(1) - match.start()
                return match.group(0)[:start] + new + match.group(0)[end:]

            lines[i] = LINK.sub(change, line)
        return "".join(lines).encode("utf-8")

    # Keep the original relative source layout instead of moving the root
    # README into docs/ (which broke its relative links in the previous pack).
    entries = {name: recast(name, data) if name.endswith(".md") else data
               for name, data in entries.items()}
    entries["START-HERE.md"] = (
        f"# Satchel/OS {version} — offline documentation supplement\n\n"
        f"Documentation source revision: {ref}.\n\n"
        "Open [the Handbook](docs/HANDBOOK.md), [Quick Start](docs/INSTRUCTIONS.md), "
        "[User Guide](docs/USER_GUIDE.md), or [Command Reference](docs/COMMANDS.md).\n\n"
        "Read on a computer or copy this whole folder to a separate directory on your "
        "SD card. Never overwrite personal files. Keep the directory layout intact. "
        "This supplement contains documentation and notices, not firmware or apps. "
        "Offline paths are checked; explicit external URLs (such as source files "
        "and releases) require Internet access. Historical evidence is preserved as "
        "release-time records. Use the current handbook for installation.\n\n"
        "[License](LICENSE) · [Third-party notices](licenses/README.md) · "
        "[Security policy](SECURITY.md)\n"
    ).encode()
    entries["docs/README.md"] = b"# Offline documentation\n\nStart with [the Handbook](HANDBOOK.md) or [Quick Start](INSTRUCTIONS.md).\n"
    lowered = [name.casefold() for name in entries]
    if len(set(lowered)) != len(lowered):
        raise ValueError("case-insensitive path collision in FAT archive")
    errors, count = link_errors(entries)
    if errors:
        raise ValueError("\n".join(errors))
    print(f"PASS documentation archive has {len(entries)} files and {count} resolved local links")
    return entries


def build(out: Path, version: str, ref: str | None = None) -> int:
    entries = documentation_entries(version, ref)
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=FIXED_DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            archive.writestr(info, data)
    with zipfile.ZipFile(out) as archive:
        assert archive.testzip() is None
        assert set(archive.namelist()) == set(entries)
    print(f"Wrote {out} ({out.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--revision", default=None)
    p.add_argument("--version", default=(ROOT / "VERSION").read_text().strip())
    args = p.parse_args()
    sys.exit(build(args.out, args.version, args.revision))
