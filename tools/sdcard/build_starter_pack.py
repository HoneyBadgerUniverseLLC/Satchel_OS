#!/usr/bin/env python3
"""Build sd_starter_pack.zip — a ready-to-copy FAT32 card layout.

Layout produced inside the archive:

    README.TXT          quick-start notes generated at build time
    apps/               user applications
    themes/             NAME.thm palettes for the ``theme`` command
    bin/                user shell scripts
    docs/               offline copies of the user documentation

The archive is deterministic (fixed timestamps and ordering) so release
artifacts are reproducible.
"""

from __future__ import annotations

import argparse
import datetime as dt
import pathlib
import sys
import zipfile

from build_documentation_pack import documentation_entries

ROOT = pathlib.Path(__file__).resolve().parents[2]
STARTER = pathlib.Path(__file__).resolve().parent / "starter"

# Maintain the same repository-shaped documentation as the standalone pack.

FIXED_DATE = (2024, 1, 1, 0, 0, 0)


def project_version() -> str:
    try:
        return (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    except OSError:
        return "0.0.0"


def readme_text(version: str) -> str:
    return f"""Satchel/OS {version} - SD card starter pack
=================================================

Copy the contents of this archive to the root of a FAT16 or FAT32
SD card, insert it into the PicoCalc, then run:

    mount
    ls /apps

What is here
------------

apps/    Your own BASIC, Tiny C, Forth and .bite applications appear
         in the launcher automatically. Create this folder as needed.

themes/  Palette files. Apply one with:   theme ocean
         Built-in palettes are always available; these are extras.

bin/     Your own shell scripts.

docs/    Offline user, command, hardware and technical handbook.
START-HERE.md is the documentation index; keep the directory layout intact.

First things to try
-------------------

    help                 list command groups; palette searches command names
    home                 open the launcher
    tessera              graphical TesseraGrid laboratory
    theme ocean
    sysinfo              live core, heap, SD, and battery view

Hardware workbench
------------------

    hw pins              GPIO ownership, free pins, peripheral placement
    term                 full-screen VT100 terminal on UART1 (GP4/GP5)
    i2cdetect            scan I2C0 (SDA GP8, SCL GP9)
    Only attach compatible hardware to confirmed free pins; see hw pins.
    xmodem recv FILE     receive over USB (-p usb) or UART (-p uart1)

See docs/HARDWARE.md and docs/COMMANDS.md for safe hardware and language bindings.

Writing your own app
--------------------

BASIC and Tiny C files only need a title comment on the first line:

    REM @app-name: My BASIC app
    // @app-name: My Tiny C app
    \\ @app-name: My Forth app

Native .bite modules are built with the host SDK in tools/sdk/ of the
source tree; see docs/PROGRAMMING_GUIDE.md.

Packages (Pico 2 W only)
------------------------

The Wi-Fi build includes Satchel Depot and mpkg:

    depot
    depot installed
    depot verify

See docs/SATCHEL-DEPOT.md to configure the approved repository and refresh.
Packages are SHA-256 verified before they are written; installation does not launch them.

Safety
------

.bite modules run with full firmware privileges; there is no sandbox.
Only install packages and apps from sources you trust.
"""


def add_entry(zf: zipfile.ZipFile, arcname: str, data: bytes) -> None:
    info = zipfile.ZipInfo(arcname, date_time=FIXED_DATE)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o644 << 16
    zf.writestr(info, data)


def collect_starter_files() -> list[tuple[str, pathlib.Path]]:
    if not STARTER.is_dir():
        raise SystemExit(f"missing starter directory: {STARTER}")
    files: list[tuple[str, pathlib.Path]] = []
    for path in sorted(STARTER.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(STARTER).as_posix()
        # Never ship user-facing sample applications or shell scripts.
        if path.suffix.casefold() == ".mp3":
            raise SystemExit(f"MP3 prohibited in media-free starter pack: {rel}")
        if rel.startswith(("apps/", "bin/")):
            continue
        files.append((rel, path))
    return files


def build(out: pathlib.Path, version: str) -> int:
    files = collect_starter_files()
    handbook = documentation_entries(version)
    docs: list[tuple[str, pathlib.Path]] = []

    # Retain license texts with offline documentation, including original MIT grants.
    required = ["LICENSE", "LICENSE-MIT-LEGACY", "LICENSE-TESSERAGRID-MIT", "NOTICE-HB.md"]
    for name in required:
        path = ROOT / name
        if not path.is_file():
            raise SystemExit(f"missing required notice: {name}")
        docs.append((f"licenses/{name}", path))
    notice_dir = ROOT / "licenses"
    required_notices = ["README.md", "FONT8X8.txt", "PICO-SDK.txt", "TINYUSB.txt",
                        "LWIP.txt", "MBEDTLS.txt", "CYW43-LICENSE.txt",
                        "CYW43-LICENSE.RP.txt", "CYW43-FIRMWARE-README.txt",
                        "MINIMP3-CC0.txt", "TJPGDEC.txt", "SDK-MIT.txt", "CLOCKWORK-PROVENANCE.txt", "CYW43-V2-MIT.txt", "STANDALONE-APPS-GPLv3.txt",
                        "gcc-arm-none-eabi-copyright.txt", "libnewlib-arm-none-eabi-copyright.txt",
                        "libnewlib-dev-copyright.txt", "libstdc++-arm-none-eabi-dev-copyright.txt",
                        "libstdc++-arm-none-eabi-newlib-copyright.txt", "GCC-GPLv3.txt",
                        "GCC-RUNTIME-EXCEPTION.txt", "NEWLIB-UPSTREAM.txt", "NEWLIB-LGPL.txt", "LINKED-RUNTIME-NOTICES.txt", "LINKED-RUNTIME-OBJECTS.tsv", "MEDIA-CC0.txt", "MEDIA-PROVENANCE.json", "MEDIA-CREDITS.txt"]
    for name in required_notices:
        path = notice_dir / name
        if not path.is_file():
            raise SystemExit(f"missing required notice: {name}")
        docs.append((f"licenses/{name}", path))

    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        add_entry(zf, "README.TXT", readme_text(version).encode("utf-8"))
        for arcname, path in files:
            add_entry(zf, arcname, path.read_bytes())
        for arcname, data in sorted(handbook.items()):
            add_entry(zf, arcname, data)
        for arcname, path in docs:
            if arcname not in handbook:
                add_entry(zf, arcname, path.read_bytes())

    size = out.stat().st_size
    print(f"Wrote {out} ({size} bytes, {len(files) + len(set(handbook) | {arcname for arcname, _ in docs}) + 1} files)")
    for arcname, _ in files:
        print(f"  {arcname}")
    for arcname in sorted(set(handbook) | {arcname for arcname, _ in docs}):
        print(f"  {arcname}")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        type=pathlib.Path,
        default=ROOT / "build" / "sd_starter_pack.zip",
        help="output archive (default: build/sd_starter_pack.zip)",
    )
    parser.add_argument(
        "--version",
        default=project_version(),
        help="version banner written into README.TXT",
    )
    args = parser.parse_args(argv)

    stamp = dt.datetime.now().strftime("%Y-%m-%d %H:%M")
    print(f"Building SD starter pack for Satchel/OS {args.version} at {stamp}")
    return build(args.out, args.version)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
