#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=$(mktemp -d "${TMPDIR:-/tmp}/satchel6-native-file-apps.XXXXXX")
trap 'rm -rf "$out"' 0
trap 'exit 1' HUP INT TERM
cc=${CC:-clang}
common="$src/../picocalc/src"
"$cc" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$common" \
  -DSATCHEL_NATIVE_FILE_APPS=1 -DTEST_COMMANDER "$src/commander.c" "$src/test_native_file_apps.c" -o "$out/commander"
"$cc" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$common" \
  -DSATCHEL_NATIVE_FILE_APPS=1 "$src/zipdesk.c" "$src/test_native_file_apps.c" "$common/core/zip_small.c" -o "$out/zipdesk"
"$cc" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$common" \
  "$common/core/zip_small.c" "$src/test_zip_codec.c" -o "$out/codec"
python3 "$src/test_zip_codec.py" "$out/codec"
python3 - "$out" <<'PY'
import pathlib,subprocess,sys,zipfile
p=pathlib.Path(sys.argv[1])
def run(app,keys,*args,expect='',absent=''):
    r=subprocess.run([str(p/app),keys,*map(str,args)],capture_output=True,text=True,timeout=15)
    assert r.returncode==0,(r.stdout,r.stderr)
    assert expect in r.stdout,(expect,r.stdout)
    if absent:assert absent not in r.stdout
run('commander','\t\r\tjcyxq',expect='[transfer copy]')
run('commander','\t\r\tjmyxq',expect='[transfer move]')
run('commander','\t\r\tjcnq',absent='[transfer')
source=p/'notes.txt';source.write_bytes(b'Satchel/OS 6\n'*300)
archive=p/'archive.zip';stored=p/'stored.zip';dest=p/'restore.txt'
run('zipdesk','cyxq',source,archive,expect='Created; readback verified.')
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and z.read('notes.txt')==source.read_bytes()
    assert z.infolist()[0].compress_type==zipfile.ZIP_DEFLATED
run('zipdesk','syxq',source,stored,expect='Created; readback verified.')
with zipfile.ZipFile(stored) as z:assert z.infolist()[0].compress_type==zipfile.ZIP_STORED
run('zipdesk','xyxq',archive,'1',dest,expect='Created; readback verified.')
assert dest.read_bytes()==source.read_bytes()
run('zipdesk','xyxq',archive,'1',dest,expect='Destination exists; unchanged.')
assert dest.read_bytes()==source.read_bytes()
print('PASS 7 native UI copy/move/ZIP cases')
PY
