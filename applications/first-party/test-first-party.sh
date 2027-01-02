#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
TMP=${TMPDIR:-/tmp}/satchel-first-party-test-$$
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
CC=${CC:-cc}
"$CC" -std=c11 -Wall -Wextra -I"$ROOT/picocalc/src" \
  "$ROOT/applications/first-party/ascii-chart.c" \
  "$ROOT/standalone-apps/test_harness.c" -o "$TMP/ascii-chart"
"$TMP/ascii-chart" npq > "$TMP/ascii.out"
grep -q 'ASCII CHART' "$TMP/ascii.out"
grep -q 'DEC 000  HEX 00' "$TMP/ascii.out"
grep -q 'DEC 016  HEX 10' "$TMP/ascii.out"
echo 'PASS ASCII Chart page navigation and control codes'
"$CC" -std=c11 -Wall -Wextra -I"$ROOT/picocalc/src" \
  "$ROOT/applications/first-party/morse-trainer.c" \
  "$ROOT/applications/first-party/test_morse_harness.c" -o "$TMP/morse-trainer"
"$TMP/morse-trainer"

"$CC" -std=c11 -Wall -Wextra -I"$ROOT/picocalc/src" \
  "$ROOT/applications/first-party/typing-tutor.c" \
  "$ROOT/applications/first-party/test-typing-harness.c" -o "$TMP/typing-tutor"
"$TMP/typing-tutor"
