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
  -DSATCHEL_NATIVE_FILE_APPS=1 -DTEST_COMMANDER "$src/commander.c" "$src/test_native_file_apps.c" "$common/core/zip_small.c" "$common/core/zip_stream.c" -o "$out/commander"
"$cc" -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$common" \
  -DSATCHEL_NATIVE_FILE_APPS=1 "$src/zipdesk.c" "$src/test_native_file_apps.c" "$common/core/zip_small.c" "$common/core/zip_stream.c" -o "$out/zipdesk"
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
# Large streaming source and tree, including incompressible data, partial
# final blocks, nested paths, empty directory and empty regular file.
big=p/'big.txt';big.write_bytes((b'Satchel OS stream test\\n'*8000)+b'tail')
bigzip=p/'big.zip'
run('zipdesk','pyxq',big,bigzip,expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(bigzip) as z:
    assert z.testzip() is None and z.read('big.txt')==big.read_bytes()
    assert z.infolist()[0].compress_type==zipfile.ZIP_DEFLATED
bigout=p/'bigout'
run('zipdesk','eyxq',bigzip,bigout,expect='Streaming ZIP extracted; CRC readback verified.')
assert (bigout/'big.txt').read_bytes()==big.read_bytes()
tree=p/'tree';tree.mkdir();(tree/'Sub Folder').mkdir();(tree/'emptydir').mkdir()
(tree/'Sub Folder'/'big.txt').write_bytes(big.read_bytes())
(tree/'random.bin').write_bytes(rng.randbytes(130123));(tree/'empty.txt').touch()
treezip=p/'tree.zip'
run('zipdesk','tyxq',tree,treezip,expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(treezip) as z:
    assert z.testzip() is None and z.read('Sub Folder/big.txt')==big.read_bytes()
    assert z.read('random.bin')==(tree/'random.bin').read_bytes()
    assert z.getinfo('random.bin').compress_type==zipfile.ZIP_STORED
    assert z.read('empty.txt')==b'' and z.getinfo('emptydir/').is_dir()
treeout=p/'treeout'
run('zipdesk','eyxq',treezip,treeout,expect='Streaming ZIP extracted; CRC readback verified.')
assert (treeout/'Sub Folder/big.txt').read_bytes()==big.read_bytes()
assert (treeout/'random.bin').read_bytes()==(tree/'random.bin').read_bytes()
assert (treeout/'emptydir').is_dir() and (treeout/'empty.txt').read_bytes()==b''
# External dynamic deflate with full history window, crossing ring wrap.
external=p/'external.zip';pattern=rng.randbytes(30000);externaldata=pattern*5+b'x'*5000
with zipfile.ZipFile(external,'w',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('external.bin',externaldata);z.writestr('nested/empty/','')
externalout=p/'externalout'
run('zipdesk','eyxq',external,externalout,expect='Streaming ZIP extracted; CRC readback verified.')
assert (externalout/'external.bin').read_bytes()==externaldata and (externalout/'nested/empty').is_dir()
run('zipdesk','eyxq',bigzip,bigout,expect='Cannot create new directory.')
run('zipdesk','pyxq',big,bigzip,expect='Destination exists; unchanged.')
run('zipdesk','exq',bad,p/'stream-bad',expect='Invalid, unsupported, cancelled or over limits.')
assert not (p/'stream-bad').exists()
run('zipdesk','exq',corrupt,p/'stream-crc',expect='Invalid, unsupported, cancelled or over limits.')
assert not (p/'stream-crc').exists()
run('zipdesk','enxq',bigzip,p/'stream-cancel')
assert not (p/'stream-cancel').exists()
huge=p/'huge.bin';huge.write_bytes(b'a'*(2*1024*1024+1))
hugezip=p/'huge.zip'
run('zipdesk','pyxq',huge,hugezip,expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(hugezip) as z:
    assert z.testzip() is None and z.read('huge.bin')==huge.read_bytes()
hugeout=p/'hugeout'
run('zipdesk','eyxq',hugezip,hugeout,expect='Streaming ZIP extracted; CRC readback verified.')
assert (hugeout/'huge.bin').read_bytes()==huge.read_bytes()
# Exceed the old 4 MiB archive, 64 entries, and eight directory levels.
wide=p/'wide';wide.mkdir()
for i in range(80):(wide/f'F{i:03}.TXT').write_bytes(b'data'+bytes([i]))
deep=wide
for i in range(12):deep=deep/'D';deep.mkdir()
(deep/'LEAF.TXT').write_bytes(b'leaf')
(wide/'BIG1.BIN').write_bytes(rng.randbytes(2*1024*1024+123))
(wide/'BIG2.BIN').write_bytes(rng.randbytes(2*1024*1024+131072))
widezip=p/'wide.zip'
run('zipdesk','tyxq',wide,widezip,expect='Streaming ZIP created; CRC readback verified.')
assert widezip.stat().st_size>4*1024*1024+65536
with zipfile.ZipFile(widezip) as z:
    assert z.testzip() is None and len(z.infolist())==95
    assert z.read('BIG1.BIN')==(wide/'BIG1.BIN').read_bytes()
    assert z.read('BIG2.BIN')==(wide/'BIG2.BIN').read_bytes()
    assert z.read('/'.join(['D']*12+['LEAF.TXT']))==b'leaf'
wideout=p/'wideout'
run('zipdesk','eyxq',widezip,wideout,expect='Streaming ZIP extracted; CRC readback verified.')
for f in wide.rglob('*'):
    target=wideout/f.relative_to(wide)
    assert target.is_dir() if f.is_dir() else target.read_bytes()==f.read_bytes()
run('zipdesk','txq',wide,wide/'SELF.ZIP',expect='ZIP destination must be outside source tree.')
assert not (wide/'SELF.ZIP').exists()
mixed=p/'mixed.bin';mixeddata=b'A'*4096+rng.randbytes(4096)+b'XYZ'*2300+rng.randbytes(333)
mixed.write_bytes(mixeddata);mixedzip=p/'mixed.zip'
run('zipdesk','pyxq',mixed,mixedzip,expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(mixedzip) as z:
    assert z.testzip() is None and z.read('mixed.bin')==mixeddata
    assert z.getinfo('mixed.bin').compress_type==zipfile.ZIP_DEFLATED
mixedout=p/'mixedout'
run('zipdesk','eyxq',mixedzip,mixedout,expect='Streaming ZIP extracted; CRC readback verified.')
assert (mixedout/'mixed.bin').read_bytes()==mixeddata
linkzip=p/'link.zip'
with zipfile.ZipFile(linkzip,'w') as z:
    info=zipfile.ZipInfo('link');info.create_system=3;info.external_attr=0o120777<<16
    z.writestr(info,'../escape')
run('zipdesk','exq',linkzip,p/'linkout',expect='Invalid, unsupported, cancelled or over limits.')
assert not (p/'linkout').exists()
print('PASS 18 streaming ZIP UI cases, including former size/depth/count caps')
# Exercise the genuine integrated Commander/streaming workflows against a
# deterministic virtual SD directory, rather than stubbing the ZIP calls.
import os
sd=p/'sd';sd.mkdir();sdir=sd/'SRC';sdir.mkdir();ddir=sd/'DST';ddir.mkdir()
(sdir/'A.TXT').write_bytes(b'A'*12000);(sdir/'B.TXT').write_bytes(b'BCD'*5000)
(sdir/'DIR').mkdir();(sdir/'DIR'/'NEEDLE.TXT').write_bytes(b'needle')
with zipfile.ZipFile(sdir/'IN.ZIP','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('first.txt',b'first'*2000);z.writestr('second.txt',b'second')
    z.writestr('nested/third.txt',b'third'*4000);z.writestr('nested/','')
def commander(keys,*args,expect=''):
    env=dict(os.environ,SATCHEL_TEST_ROOT=str(sd))
    r=subprocess.run([str(p/'commander'),keys,*args],env=env,capture_output=True,text=True,timeout=20)
    assert r.returncode==0,(r.stdout[-3000:],r.stderr)
    assert expect in r.stdout,(expect,r.stdout[-3000:])
    return r.stdout
panes='\t\r\tj\r'
commander(panes+' j zyxq','PACK.ZIP',expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(ddir/'PACK.ZIP') as z:
    assert z.testzip() is None and z.namelist()==['A.TXT','B.TXT']
    assert z.read('A.TXT')==(sdir/'A.TXT').read_bytes() and z.read('B.TXT')==(sdir/'B.TXT').read_bytes()
commander(panes+'jjzyxq','TREE.ZIP',expect='Streaming ZIP created; CRC readback verified.')
with zipfile.ZipFile(ddir/'TREE.ZIP') as z:
    assert z.testzip() is None and z.read('DIR/NEEDLE.TXT')==b'needle'
out=commander(panes+'f\r jj xyxqq','*.zip','SELECT',expect='Streaming ZIP extracted; CRC readback verified.')
assert 'ZIP browser' in out and 'Checking CRC' in out and 'Readback' in out
assert (ddir/'SELECT'/'first.txt').read_bytes()==b'first'*2000
assert (ddir/'SELECT'/'nested'/'third.txt').read_bytes()==b'third'*4000
assert not (ddir/'SELECT'/'second.txt').exists()
commander(panes+'f\rayxqq','*.zip','ALL',expect='Streaming ZIP extracted; CRC readback verified.')
assert (ddir/'ALL'/'second.txt').read_bytes()==b'second'
commander(panes+'s\rq','needle',expect='Search: 1 results')
commander(panes+'fdq','*.txt',expect='Files:*.txt')
commander(panes+'f\rjjj\rxyxqq','*.zip','SUBTREE',expect='Streaming ZIP extracted; CRC readback verified.')
assert (ddir/'SUBTREE'/'nested'/'third.txt').read_bytes()==b'third'*4000
assert not (ddir/'SUBTREE'/'first.txt').exists()
commander(panes+'f\rxyxqq','*.zip','SELECT',expect='Cannot create new directory.')
assert (ddir/'SELECT'/'first.txt').read_bytes()==b'first'*2000
with zipfile.ZipFile(sdir/'WIDE.ZIP','w',compression=zipfile.ZIP_DEFLATED) as z:
    for i in range(90):z.writestr(f'ITEM{i:03}.TXT',str(i))
commander(panes+'f\r'+'j'*75+'xyxqq','WIDE.ZIP','WIDEOUT',expect='Streaming ZIP extracted; CRC readback verified.')
assert (ddir/'WIDEOUT'/'ITEM075.TXT').read_text()=='75'
assert len(list((ddir/'WIDEOUT').iterdir()))==1
print('PASS 9 integrated Commander scenarios, including selection beyond entry 64')
PY
