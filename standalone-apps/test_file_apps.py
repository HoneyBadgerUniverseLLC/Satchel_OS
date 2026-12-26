# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import zipfile

base = Path(sys.argv[1])
def run(app, keys, *args, expect=(), absent=()):
    result = subprocess.run([str(base / app), keys, *map(str, args)],
                            text=True, capture_output=True, timeout=20)
    assert result.returncode == 0, (app, result.stderr, result.stdout[-1000:])
    for phrase in expect:
        assert phrase in result.stdout, (app, phrase, result.stdout[-1200:])
    for phrase in absent:
        assert phrase not in result.stdout, (app, phrase)
    print('PASS', app, repr(keys), [str(x) for x in args])

run('COMMANDR', '\r\tjj\r\t\bq', expect=('[LIST /DOCS]', '[LIST /EMPTY]',
    '[0,2]/DOCS', '[20,2]/EMPTY', 'A long note name', '(empty)', '[opens=0 closes=0]'))
run('COMMANDR', 'j\rq', expect=('[LIST /BROKEN]', 'Cannot list'))
run('COMMANDR', 'j'*22+'\rq', expect=('FILE19.TXT', 'More below', '[14,16]19', '[opens=0 closes=0]'),
    absent=('[LIST /FILE19.TXT]', 'BAD/NAME'))
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    basic = root / 'basic.zip'
    with zipfile.ZipFile(basic, 'w') as z:
        z.writestr('note.txt', 'hello', compress_type=zipfile.ZIP_STORED)
        z.writestr('folder/long-filename-example.txt', b'x'*1234, compress_type=zipfile.ZIP_DEFLATED)
        z.writestr('../unsafe.txt', b'not extracted')
        z.writestr('control\x1b.txt', 'x')
    run('ZIPDESK', 'lxq', basic, 0, 7, expect=('note.txt 5 S', 'folder/long-filename-ex~ 1234 D',
        '../unsafe.txt', 'control?.txt', 'Directory entries: 4', 'Payloads NOT verified.', '[opens=2 closes=2]'))
    empty = root / 'empty.zip'
    with zipfile.ZipFile(empty, 'w'): pass
    run('ZIPDESK', 'lxq', empty, expect=('Directory entries: 0', '[opens=2 closes=2]'))
    many = root / 'many.zip'
    with zipfile.ZipFile(many, 'w') as z:
        for i in range(9): z.writestr(f'{i}.txt', 'a')
    run('ZIPDESK', 'lxxq', many, expect=('Any key: more', '8.txt 1', 'Directory entries: 9'))
    run('ZIPDESK', 'lqxq', many, expect=('Cancelled.', '[opens=2 closes=2]'), absent=('Directory entries:',))
    run('ZIPDESK', 'lxq', basic, 1, expect=('Cancelled.', '[opens=1 closes=1]'), absent=('Directory entries:',))
    raw = basic.read_bytes()
    variants = {'truncated': raw[:-1], 'junk': b'not a zip file',
                'comment': raw[:-2]+b'\x01\x00x'}
    for label, delta, fmt, value in [('disk', 4, '<H', 1), ('count', 10, '<H', 513),
            ('size', 12, '<I', 0xffffffff), ('offset', 16, '<I', 0xffffffff)]:
        modified = bytearray(raw)
        struct.pack_into(fmt, modified, len(raw)-22+delta, value)
        variants[label] = modified
    central = struct.unpack_from('<I', raw, len(raw)-6)[0]
    for label, delta, fmt, value in [('badcentral', 0, '<I', 0),
            ('badname', 28, '<H', 0xffff), ('badlocal', 42, '<I', 0xffffffff)]:
        modified = bytearray(raw)
        struct.pack_into(fmt, modified, central+delta, value)
        variants[label] = modified
    variants['oversize'] = b'x'*(4*1024*1024+1)
    for label, data in variants.items():
        p = root / (label+'.zip')
        p.write_bytes(data)
        run('ZIPDESK', 'lxq', p, 0, 512, expect=('Unsupported or invalid archive.',),
            absent=('Directory entries:',))
print('ALL FILE APP TESTS PASSED')
