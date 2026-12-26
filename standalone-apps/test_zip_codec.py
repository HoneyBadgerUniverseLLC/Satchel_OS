# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
from pathlib import Path
import random, struct, subprocess, sys, tempfile, zipfile, zlib
exe = Path(sys.argv[1])
rng = random.Random(42)
cases = 0
def run(kind, source, dest, arg, expect=0, cancel=0):
    global cases
    if dest.exists(): dest.unlink()
    r = subprocess.run([str(exe),kind,str(source),str(dest),str(arg),str(cancel)],
                       capture_output=True,text=True,timeout=15)
    assert r.returncode == expect, (kind, source, arg, expect, r.returncode, r.stdout, r.stderr)
    assert dest.exists() == (expect==0)
    cases+=1
    return r.stdout
def external(path, data, strategy, level=6):
    # Construct a ZIP from Python's raw DEFLATE reference encoder, explicitly
    # covering fixed, dynamic and uncompressed blocks.
    p=zlib.compressobj(level,zlib.DEFLATED,-15,8,strategy)
    packed=p.compress(data)+p.flush()
    name=b'fixture.txt'; crc=zlib.crc32(data)
    local=struct.pack('<IHHHHHIIIHH',0x04034b50,20,0,8,0,0x21,crc,len(packed),len(data),len(name),0)+name+packed
    cd=struct.pack('<IHHHHHHIIIHHHHHII',0x02014b50,20,20,0,8,0,0x21,crc,len(packed),len(data),len(name),0,0,0,0,0,0)+name
    e=struct.pack('<IHHHHIIH',0x06054b50,0,0,1,1,len(cd),len(local),0)
    path.write_bytes(local+cd+e)
    return packed
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp); source=root/'source'; arc=root/'sample.zip'; dest=root/'output'
    samples=[b'',b'a',b'a'*8192,bytes(range(256))*32,b'hello world\n'*500,
             rng.randbytes(8192),rng.randbytes(1024),b'aaaabbcdef'*128]
    for data in samples:
        source.write_bytes(data)
        for kind in ('pack','store'):
            run(kind,source,arc,'note.txt')
            with zipfile.ZipFile(arc) as z:
                assert z.testzip() is None and z.read('note.txt')==data
                if kind=='store': assert z.infolist()[0].compress_type==zipfile.ZIP_STORED
                if kind=='pack' and data==b'a'*8192:
                    assert z.infolist()[0].compress_type==zipfile.ZIP_DEFLATED and z.infolist()[0].compress_size<200
            run('extract',arc,dest,1)
            assert dest.read_bytes()==data
    # Slow physical keyboard: cancellation callbacks must occur within a
    # bounded byte window, not once per random literal. Verify the stream
    # itself against zlib and cancellation after work has started.
    data=rng.randbytes(4096);source.write_bytes(data)
    run('chunk',source,arc,'unused',0,32)
    assert zlib.decompress(arc.read_bytes(),-15)==data
    run('chunk',source,arc,'unused',5,2)
    data=rng.randbytes(8192);source.write_bytes(data)
    run('pack',source,arc,'random.bin',0,64)
    assert zipfile.ZipFile(arc).read('random.bin')==data
    run('pack',source,arc,'random.bin',5,3)
    # A fixed Huffman stream of low-alphabet random literals exercises the
    # decoder checkpoint rate, plus a cancellation after decoding starts.
    data=bytes(rng.randrange(16) for _ in range(8192))
    packed=external(arc,data,zlib.Z_FIXED)
    assert (packed[0]>>1)&3==1
    run('extract',arc,dest,1,0,64);assert dest.read_bytes()==data
    run('extract',arc,dest,1,5,4)
    for strategy,level in [(zlib.Z_FIXED,6),(zlib.Z_DEFAULT_STRATEGY,6),(zlib.Z_DEFAULT_STRATEGY,0)]:
        data=(b'hello world! '*400+b'abcdef'*100)
        packed=external(arc,data,strategy,level)
        assert (packed[0]>>1)&3 == (1 if strategy==zlib.Z_FIXED else 0 if level==0 else 2)
        run('extract',arc,dest,1);assert dest.read_bytes()==data
    for i in range(24):
        data=(rng.randbytes(rng.randrange(1,80))*rng.randrange(1,70))[:8192]
        external(arc,data,zlib.Z_DEFAULT_STRATEGY,rng.randrange(1,10))
        run('extract',arc,dest,1);assert dest.read_bytes()==data
    with zipfile.ZipFile(arc,'w',compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr('first.txt',b'one');z.writestr('nested/second.txt',b'two'*100)
    run('extract',arc,dest,2);assert dest.read_bytes()==b'two'*100
    run('extract',arc,dest,0,1);run('extract',arc,dest,3,1)
    raw=arc.read_bytes(); bad=root/'bad.zip'
    for name in ('../evil','/absolute','foo/../evil','a\\b','a:bad','dir/'):
        with zipfile.ZipFile(bad,'w') as z:z.writestr(name,b'x')
        run('extract',bad,dest,1,3)
    source.write_bytes(b'x'*8193);run('pack',source,arc,'note.txt',2)
    source.write_bytes(b'x'*100);run('pack',source,arc,'../evil',1)
    run('pack',source,arc,'note.txt',5,1)
    run('pack',source,arc,'note.txt')
    run('extract',arc,dest,1,5,1)
    with zipfile.ZipFile(arc,'w') as z:z.writestr('plain',b'abcdef')
    raw=arc.read_bytes(); central=struct.unpack_from('<I',raw,len(raw)-6)[0]
    for label,offset,fmt,value,expect in [
        ('CRC',30+5,'B',0,4),('local mismatch',6,'<H',1,1),
        ('offset',central+42,'<I',0xffffffff,1),('encrypted',central+8,'<H',1,3),
        ('descriptor',central+8,'<H',8,3),('huge',central+24,'<I',8193,2),
        ('symlink',central+38,'<I',0o120777<<16,3)]:
        changed=bytearray(raw);struct.pack_into(fmt,changed,offset,value)
        if label=='symlink':changed[central+5]=3
        bad.write_bytes(changed);run('extract',bad,dest,1,expect)
    bad.write_bytes(raw[:-1]);run('extract',bad,dest,1,3)
    bad.write_bytes(b'x'*12289);run('extract',bad,dest,1,2)
print(f'PASS {cases} ZIP codec interoperability and rejection cases')
