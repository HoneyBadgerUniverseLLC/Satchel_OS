#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
sdk=$(realpath "$1")
out=$(realpath -m "$2")
i=0
for app in RADIX UNITDESK DATEDESK RESISTOR FOCUS COURIER; do
 i=$((i+1)); flag=""; [ "$app" != COURIER ] || flag="-fno-jump-tables"
 make -C "$sdk" APP="$app" APP_SRC="$src/collection.c" BUILD_DIR="$out" APP_CFLAGS="-DAPP_KIND=$i $flag" bite
done
