#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUT=${1:-"$ROOT/build/depot-candidates"}
mkdir -p "$OUT"
OUT=$(CDPATH= cd -- "$OUT" && pwd)
SDK="$ROOT/tools/sdk"
make -C "$SDK" APP=ASCII_CHART APP_SRC="$ROOT/applications/first-party/ascii-chart.c" BUILD_DIR="$OUT" APP_NAME="ASCII Chart" bite
make -C "$SDK" APP=MORSE_TRAINER APP_SRC="$ROOT/applications/first-party/morse-trainer.c" BUILD_DIR="$OUT" APP_NAME="Morse Trainer" bite
make -C "$SDK" APP=TYPING_TUTOR APP_SRC="$ROOT/applications/first-party/typing-tutor.c" BUILD_DIR="$OUT" APP_NAME="Typing Tutor" bite
python3 - "$ROOT" "$OUT" <<'PY'
import hashlib, json, pathlib, sys
root, out = map(pathlib.Path, sys.argv[1:])
items = []
for app, genre, caps, status in [
    ("ASCII_CHART", "Reference / Developer Tools", ["display", "keyboard"], "candidate; physical qualification pending"),
    ("MORSE_TRAINER", "Education / Audio", ["display", "keyboard", "audio"], "candidate; physical qualification pending"),
    ("TYPING_TUTOR", "Education / Accessibility", ["display", "keyboard"], "candidate; physical qualification pending"),
]:
    artifact = out / (app + ".bite")
    data = artifact.read_bytes()
    if len(data) > 16384:
        raise SystemExit(f"{app}: image exceeds the 16 KiB application arena budget")
    items.append({"id": app.lower().replace("_", "-"), "name": app.replace("_", " ").title(),
                  "version": "0.1.0", "genre": genre, "kind": "mapp", "file": artifact.name,
                  "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
                  "abi_version": 3, "target_arch": "Cortex-M0+ Thumb",
                  "supported_boards": ["Pico", "Pico 2", "Pico 2 W"],
                  "source": "applications/first-party/", "license": "GPL-3.0-only",
                  "required_capabilities": caps, "status": status,
                  "depot_approved": False, "physical_qualification": "pending"})
manifest = {"schema": 1, "catalog": "Satchel Depot candidate packages", "not_for_device_install": True,
            "note": "Candidate inventory only. Not the approved Depot manifest.", "packages": items}
(out / "candidate-index.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(f"Prepared {len(items)} candidate packages in {out}")
for item in items:
    print(item["name"], item["size"], item["sha256"])
PY
