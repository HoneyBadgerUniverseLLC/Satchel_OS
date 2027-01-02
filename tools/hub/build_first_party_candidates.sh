#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUT=${1:-"$ROOT/build/depot-candidates"}
mkdir -p "$OUT"
OUT=$(CDPATH= cd -- "$OUT" && pwd)
SDK="$ROOT/tools/sdk"
sh "$ROOT/standalone-apps/build-apps.sh" "$SDK" "$OUT"
make -C "$SDK" APP=ASCII_CHART APP_SRC="$ROOT/applications/first-party/ascii-chart.c" BUILD_DIR="$OUT" APP_NAME="ASCII Chart" bite
make -C "$SDK" APP=MORSE_TRAINER APP_SRC="$ROOT/applications/first-party/morse-trainer.c" BUILD_DIR="$OUT" APP_NAME="Morse Trainer" bite
make -C "$SDK" APP=TYPING_TUTOR APP_SRC="$ROOT/applications/first-party/typing-tutor.c" BUILD_DIR="$OUT" APP_NAME="Typing Tutor" bite
make -C "$SDK" APP=SUDOKU APP_SRC="$ROOT/applications/first-party/sudoku.c" BUILD_DIR="$OUT" APP_NAME="Sudoku" bite
make -C "$SDK" APP=REVERSI APP_SRC="$ROOT/applications/first-party/reversi.c" BUILD_DIR="$OUT" APP_NAME="Reversi" bite
make -C "$SDK" APP=NOTESTACK APP_SRC="$ROOT/applications/first-party/notestack.c" BUILD_DIR="$OUT" APP_NAME="NoteStack" bite
make -C "$SDK" APP=FLASHCARDS APP_SRC="$ROOT/applications/first-party/flashcards.c" BUILD_DIR="$OUT" APP_NAME="Flashcards" APP_CFLAGS="-fno-jump-tables" bite
python3 - "$ROOT" "$OUT" <<'PY'
import hashlib, json, pathlib, sys
root, out = map(pathlib.Path, sys.argv[1:])
approved_index = json.loads((root / "tools/hub/depot-approved.json").read_text())
approved = {entry["sha256"].lower(): entry for entry in approved_index.get("packages", [])}
items = []
apps = [
    ("RADIX", "Calculator / Number Tools", ["display", "keyboard"]),
    ("UNITDESK", "Productivity / Conversion", ["display", "keyboard"]),
    ("DATEDESK", "Productivity / Date Tools", ["display", "keyboard"]),
    ("RESISTOR", "Science / Electronics Reference", ["display", "keyboard"]),
    ("FOCUS", "Productivity / Timer", ["display", "keyboard", "timer"]),
    ("COURIER", "Games / Puzzle Arcade", ["display", "keyboard", "graphics"]),
    ("WORKSHOP", "Engineering / Calculator", ["display", "keyboard"]),
    ("COMMANDR", "Files / Management", ["display", "keyboard", "files"]),
    ("ZIPDESK", "Files / Archives", ["display", "keyboard", "files"]),
    ("ASCII_CHART", "Reference / Developer Tools", ["display", "keyboard"]),
    ("MORSE_TRAINER", "Education / Audio", ["display", "keyboard", "audio", "timer"]),
    ("TYPING_TUTOR", "Education / Accessibility", ["display", "keyboard"]),
    ("SUDOKU", "Games / Logic Puzzles", ["display", "keyboard"]),
    ("REVERSI", "Games / Strategy", ["display", "keyboard"]),
    ("NOTESTACK", "Productivity / Notes", ["display", "keyboard"]),
    ("FLASHCARDS", "Education / Study", ["display", "keyboard"]),
]
display_names = {"RADIX":"RADIX", "UNITDESK":"UnitDesk", "DATEDESK":"DateDesk", "RESISTOR":"Resistor Desk", "FOCUS":"Focus", "COURIER":"Courier", "WORKSHOP":"Workshop Desk", "COMMANDR":"Commander", "ZIPDESK":"ZIP Desk", "ASCII_CHART":"ASCII Chart", "MORSE_TRAINER":"Morse Trainer", "TYPING_TUTOR":"Typing Tutor", "SUDOKU":"Sudoku", "REVERSI":"Reversi", "NOTESTACK":"NoteStack", "FLASHCARDS":"Flashcards"}
for app, genre, caps in apps:
    artifact = out / (app + ".bite")
    data = artifact.read_bytes()
    if len(data) > 16384:
        raise SystemExit(f"{app}: image exceeds the 16 KiB application arena budget")
    digest = hashlib.sha256(data).hexdigest()
    approved_entry = approved.get(digest)
    exact_approved = bool(approved_entry and approved_entry.get("size") == len(data))
    items.append({"id": app.lower().replace("_", "-"), "name": display_names[app],
                  "version": approved_entry["version"] if exact_approved else "0.1.0-candidate.1",
                  "genre": genre, "kind": "mapp", "file": artifact.name,
                  "size": len(data), "sha256": digest,
                  "abi_version": 3, "target_arch": "Cortex-M0+ Thumb",
                  "supported_boards": ["Pico", "Pico 2", "Pico 2 W"],
                  "source": "applications/first-party/" if app in ("ASCII_CHART", "MORSE_TRAINER", "TYPING_TUTOR") else "standalone-apps/",
                  "license": "GPL-3.0-only", "capabilities_used": caps,
                  "optional_capabilities": ["audio"] if app == "MORSE_TRAINER" else [],
                  "status": "approved exact artifact" if exact_approved else "candidate; physical qualification pending",
                  "depot_approved": exact_approved,
                  "physical_qualification": "passed; exact bytes match approved Depot artifact" if exact_approved else "pending"})
manifest = {"schema": 1, "catalog": "Satchel Depot candidate packages", "not_for_device_install": True,
            "note": "Candidate inventory only. Not the approved Depot manifest.", "packages": items}
(out / "candidate-index.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(f"Prepared {len(items)} candidate packages in {out}")
for item in items:
    print(item["name"], item["size"], item["sha256"])
PY
