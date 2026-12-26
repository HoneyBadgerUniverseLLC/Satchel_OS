#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
sdk=$(realpath "$1")
mkdir -p "$2"
out=$(CDPATH= cd -- "$2" && pwd)
i=0
for app in RADIX UNITDESK DATEDESK RESISTOR FOCUS COURIER WORKSHOP; do
 i=$((i+1)); flag=""; [ "$app" != COURIER ] || flag="-fno-jump-tables"
 make -C "$sdk" APP="$app" APP_SRC="$src/collection.c" BUILD_DIR="$out" APP_CFLAGS="-DAPP_KIND=$i $flag" bite
done

make -C "$sdk" APP=COMMANDR APP_SRC="$src/commander.c" BUILD_DIR="$out" APP_CFLAGS="-fno-jump-tables" bite
make -C "$sdk" APP=ZIPDESK APP_SRC="$src/zipdesk.c" BUILD_DIR="$out" APP_CFLAGS="-fno-jump-tables" bite
