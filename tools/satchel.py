#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
"""Satchel SDK helper: scaffold, build, inspect, validate and test BITE apps."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "tools" / "sdk"
ARENA_MAX = 16 * 1024

class SatchelError(Exception):
    pass

def inspect_bite(path: Path) -> dict:
    try:
        data = path.read_bytes()
    except OSError as exc:
        raise SatchelError(f"cannot read {path}: {exc}") from exc
    if len(data) < 60:
        raise SatchelError("file is shorter than a BITE v1 header")
    magic, fmt, kind, header_size, image_size, bss_size, entry, reloc_count = struct.unpack_from("<4sHHIIIII", data)
    if magic != b"MAPP":
        raise SatchelError("bad BITE magic (expected MAPP)")
    if fmt not in (1, 2) or header_size != (60 if fmt == 1 else 128):
        raise SatchelError("unsupported or inconsistent BITE format/header size")
    expected = header_size + reloc_count * 4 + image_size
    if expected != len(data):
        raise SatchelError(f"file length mismatch: header declares {expected}, actual {len(data)}")
    if kind not in (1, 2):
        raise SatchelError(f"unsupported BITE image kind {kind}")
    if image_size + bss_size > ARENA_MAX:
        raise SatchelError(f"image+BSS uses {image_size+bss_size} bytes; 16 KiB arena limit exceeded")
    if entry >= image_size:
        raise SatchelError("entry point is outside the image")
    name = data[28:60].split(b"\0", 1)[0].decode("utf-8", "replace")
    result = {"name": name, "format": fmt, "kind": "Thumb native" if kind == 1 else "bytecode",
              "header_size": header_size, "image_size": image_size, "bss_size": bss_size,
              "arena_bytes": image_size+bss_size, "entry_offset": entry,
              "relocations": reloc_count, "file_bytes": len(data),
              "sha256": hashlib.sha256(data).hexdigest()}
    if fmt == 2:
        result["abi_version"] = struct.unpack_from("<I", data, 60)[0]
        result["firmware_min"] = ".".join(str(x) for x in data[64:67])
        result["firmware_max"] = ".".join(str(x) for x in data[67:70])
        result["target_arch"] = struct.unpack_from("<H", data, 70)[0]
        result["required_capabilities"] = struct.unpack_from("<I", data, 72)[0]
        result["minimum_arena"] = struct.unpack_from("<I", data, 76)[0]
    return result

def cmd_new(args) -> int:
    name = args.name
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,23}", name):
        raise SatchelError("app name must start with a letter and contain only letters, digits, _ or - (max 24 chars)")
    dest = args.directory.resolve()
    if dest.exists():
        raise SatchelError(f"refusing to overwrite existing directory: {dest}")
    template = SDK / "template"
    dest.mkdir(parents=True)
    shutil.copy2(template / "main.c", dest / "main.c")
    shutil.copy2(template / "README.md", dest / "README.md")
    sdk_rel = os.path.relpath(SDK, dest)
    makefile = f"""# Satchel application build\nAPP := {name.upper().replace('-', '_')}\nSDK ?= {sdk_rel}\nAPP_SRC := $(CURDIR)/main.c\nBUILD_DIR := $(CURDIR)/build\n.PHONY: all clean\nall:\n\t$(MAKE) -C $(SDK) APP=$(APP) APP_SRC=$(APP_SRC) BUILD_DIR=$(BUILD_DIR) APP_NAME=\"{name}\" bite\nclean:\n\trm -rf $(BUILD_DIR)\n"""
    (dest / "Makefile").write_text(makefile)
    print(f"Created {dest}\nNext: edit main.c, then run make or `python3 tools/satchel.py build {name} {dest/'main.c'}`")
    return 0

def cmd_build(args) -> int:
    source = args.source.resolve()
    if not source.is_file() or source.suffix.lower() != ".c":
        raise SatchelError("source must be an existing C file")
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,23}", args.name):
        raise SatchelError("invalid application name")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    app = args.name.upper().replace('-', '_')
    cmd = ["make", "-C", str(SDK), f"APP={app}", f"APP_SRC={source}",
           f"BUILD_DIR={out}", f"APP_NAME={args.name}", "bite"]
    subprocess.run(cmd, check=True)
    info = inspect_bite(out / f"{app}.bite")
    print(json.dumps(info, indent=2))
    return 0

def cmd_inspect(args) -> int:
    print(json.dumps(inspect_bite(args.package.resolve()), indent=2))
    return 0

def cmd_validate(args) -> int:
    index_path = args.index.resolve()
    try:
        index = json.loads(index_path.read_text())
    except (OSError, ValueError) as exc:
        raise SatchelError(f"cannot read candidate index: {exc}") from exc
    if index.get("not_for_device_install") is not True:
        raise SatchelError("candidate index must carry not_for_device_install=true")
    packages = index.get("packages")
    if not isinstance(packages, list) or not packages:
        raise SatchelError("candidate index has no packages")
    seen = set()
    approved = 0
    for entry in packages:
        filename = entry.get("file", "")
        if not filename or Path(filename).name != filename or filename in seen:
            raise SatchelError(f"unsafe or duplicate candidate filename: {filename!r}")
        seen.add(filename)
        package = index_path.parent / filename
        info = inspect_bite(package)
        data = package.read_bytes()
        if info["file_bytes"] != entry.get("size") or info["sha256"] != entry.get("sha256"):
            raise SatchelError(f"{filename}: size or SHA-256 differs from candidate metadata")
        if entry.get("depot_approved"):
            approved += 1
        print(f"PASS {entry.get('name', filename)}: {info['file_bytes']} bytes, {info['arena_bytes']} arena bytes")
    print(f"Validated {len(packages)} packages; {approved} exact approved artifact(s). Candidate index is not installable.")
    return 0

def cmd_test(args) -> int:
    cc = args.cc or ("/usr/bin/clang" if Path("/usr/bin/clang").exists() else "clang")
    env = os.environ.copy(); env["CC"] = cc
    commands = [
        [sys.executable, str(ROOT / "tools/hub/test_hub.py")],
        ["sh", str(ROOT / "standalone-apps/test-file-apps.sh")],
        ["sh", str(ROOT / "standalone-apps/test-native-file-apps.sh")],
        ["sh", str(ROOT / "applications/first-party/test-first-party.sh")],
    ]
    for command in commands:
        subprocess.run(command, cwd=ROOT, env=env, check=True)
    print("Satchel host application and Hub test suites passed.")
    return 0

def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="satchel", description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("new", help="create a starter application project")
    p.add_argument("name"); p.add_argument("directory", type=Path); p.set_defaults(func=cmd_new)
    p = sub.add_parser("build", help="build and inspect a BITE application")
    p.add_argument("name"); p.add_argument("source", type=Path); p.add_argument("--out", type=Path, default=ROOT/"build"/"apps"); p.set_defaults(func=cmd_build)
    p = sub.add_parser("inspect", help="inspect and validate a BITE package")
    p.add_argument("package", type=Path); p.set_defaults(func=cmd_inspect)
    p = sub.add_parser("validate", help="verify a non-installable Depot candidate index")
    p.add_argument("index", type=Path); p.set_defaults(func=cmd_validate)
    p = sub.add_parser("test", help="run host application and Hub tests")
    p.add_argument("--cc", help="host C compiler (defaults to /usr/bin/clang on macOS)"); p.set_defaults(func=cmd_test)
    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except (SatchelError, subprocess.CalledProcessError, OSError) as exc:
        print(f"satchel: {exc}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    raise SystemExit(main())
