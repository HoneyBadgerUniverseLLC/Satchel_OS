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
run('commander','\t\r\tj j cyxq',expect='2 item(s) verified.')
run('commander','\t\r\tjjjmyxq',expect='1 item(s) verified.')
run('commander','\t\r\tj j uq',absent='[transfer')
extra=p/'extra.txt';extra.write_bytes(b'ABC'*300)
batch=p/'batch.zip'
run('zipdesk','byxq',batch,source,extra,'.',expect='Batch ZIP created; readback verified.')
with zipfile.ZipFile(batch) as z:
    assert z.testzip() is None and z.namelist()==['notes.txt','extra.txt']
    assert z.read('notes.txt')==source.read_bytes() and z.read('extra.txt')==extra.read_bytes()
    assert all(i.compress_type==zipfile.ZIP_DEFLATED for i in z.infolist())
destdir=p/'batch-out'
run('zipdesk','ayxq',batch,destdir,expect='2 entries extracted and verified.')
assert (destdir/'notes.txt').read_bytes()==source.read_bytes()
assert (destdir/'extra.txt').read_bytes()==extra.read_bytes()
run('zipdesk','ayxq',batch,destdir,expect='Cannot create new directory.')
nested=p/'nested.zip'
with zipfile.ZipFile(nested,'w',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('docs/','');z.writestr('docs/note.txt',b'hello');z.writestr('empty/','')
nestedout=p/'nested-out'
run('zipdesk','ayxq',nested,nestedout,expect='3 entries extracted and verified.')
assert (nestedout/'docs/note.txt').read_bytes()==b'hello' and (nestedout/'empty').is_dir()
bad=p/'bad.zip'
with zipfile.ZipFile(bad,'w') as z:
    z.writestr('good.txt',b'good');z.writestr('../escape.txt',b'bad')
badout=p/'bad-out'
run('zipdesk','axq',bad,badout,expect='Unsupported ZIP format or name.')
assert not badout.exists()
dup=p/'duplicate.zip'
run('zipdesk','bxq',dup,source,source,expect='Invalid ZIP structure or stream.')
assert not dup.exists()
corrupt=p/'corrupt.zip'
with zipfile.ZipFile(corrupt,'w') as z:
    z.writestr('first.txt',b'first-good');z.writestr('second.txt',b'second-bad')
blob=bytearray(corrupt.read_bytes());blob[blob.index(b'second-bad')]^=1;corrupt.write_bytes(blob)
corruptout=p/'corrupt-out'
run('zipdesk','axq',corrupt,corruptout,expect='CRC/size verification failed.')
assert not corruptout.exists()
cancelout=p/'cancel-out'
run('zipdesk','anxq',batch,cancelout)
assert not cancelout.exists()
large1=p/'large1';large2=p/'large2'
import random
rng=random.Random(123);large1.write_bytes(rng.randbytes(8192));large2.write_bytes(rng.randbytes(8192))
oversize=p/'over.zip'
run('zipdesk','bxq',oversize,large1,large2,expect='Size limit or insufficient buffer.')
assert not oversize.exists()
run('commander','\t\r\tj '+'j'*17+' cyxq',expect='2 item(s) verified.')
print('PASS 20 native UI copy/move/ZIP cases')
PY
