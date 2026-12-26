#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=$(mktemp -d "${TMPDIR:-/tmp}/satchel-file-apps.XXXXXX")
trap 'rm -rf "$out"' 0
trap 'exit 1' HUP INT TERM
cc=${CC:-clang}
for item in commander:COMMANDR zipdesk:ZIPDESK; do
    source=${item%:*}
    app=${item#*:}
    "$cc" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
        -I"$src/../picocalc/src" "$src/$source.c" "$src/test_file_apps.c" -o "$out/$app"
done
python3 "$src/test_file_apps.py" "$out"
