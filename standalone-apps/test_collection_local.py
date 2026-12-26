# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
from pathlib import Path
import subprocess,sys,collections,re,struct
base=Path(sys.argv[1]);source=Path(__file__).resolve().parent/'collection.c'
def run(app,keys,lines,expected):
 p=subprocess.run([str(base/app),keys,*lines],text=True,capture_output=True,timeout=10)
 assert p.returncode==0,(app,p.stderr,p.stdout[-200:])
 for s in expected:assert s in p.stdout,(app,s,p.stdout[-500:])
 print('PASS',app,repr(lines),expected)
run('RADIX','dxhx bxq'.replace(' ',''),['4294967295','FFFFFFFF','11111111'],['DEC 4294967295','HEX FFFFFFFF','BIN 11111111111111111111111111111111','DEC 255'])
run('RADIX','dxhx bxq'.replace(' ',''),['4294967296','100000000','102'],['Invalid or overflow.'])
run('UNITDESK','1x2x3x4x5x1xq',['2','10','1','100','100','10001'],['50.800 mm','304.800 cm','0.454 kg','62.100 mi','26.400 US gal','Invalid value.'])
run('DATEDESK','dxdxdxdxq',['20000228','20000301','19000228','19000301','20261221','20261220','19000229'],['Elapsed days: 2','Elapsed days: 1','Elapsed days: -1','Invalid calendar date.'])
run('RESISTOR','rgxrxq',['472','999'],['Resistance: 4700 ohms','Tolerance: +/-5%','Invalid'])
run('FOCUS','sxq',['1'],['Session complete.','1:00 RUNNING','0:00 RUNNING'])
run('FOCUS','sxq',['0'],['Invalid duration.'])
run('WORKSHOP','gxgxrxq',['20','60','60','20','30','10'],['Reduction ratio: 3.000:1','Output turns per input turn: 0.333','Reduction ratio: 0.333:1','Output turns per input turn: 3.000','Nominal RPM: 955'])
for keys, values in [('gxq',['0']),('gxq',['10001']),('gxq',['abc']),('gxq',['5','0']),('rxq',['5','0']),('rxq',['1001']),('rxq',['5','1001'])]:
 run('WORKSHOP',keys,values,['Invalid value.'])
run('WORKSHOP','gxrxq',['1','10000','1000','1'],['Reduction ratio: 10000.000:1','Output turns per input turn: <0.001','Nominal RPM: 318310'])
run('WORKSHOP','q',[],['WORKSHOP DESK'])
raw=source.read_text()
start=raw.index('maps[3][8]')
end=raw.index('};',start)
rows=re.findall(r'"([SPE.#]{8})"',raw[start:end])
assert len(rows)==24
keys=''
for level in range(3):
 g=rows[level*8:level*8+8];parcels=[(x,y) for y in range(8) for x in range(8) if g[y][x]=='P'];assert len(parcels)==3
 queue=collections.deque([(0,0,0,'')]);seen={(0,0,0)}
 while queue:
  x,y,mask,path=queue.popleft()
  if g[y][x]=='E' and mask==7:keys+=path;print('Solved level',level+1,'moves',len(path));break
  for dx,dy,k in [(1,0,'d'),(-1,0,'a'),(0,1,'s'),(0,-1,'w')]:
   nx,ny=x+dx,y+dy
   if not(0<=nx<8 and 0<=ny<8) or g[ny][nx]=='#':continue
   nm=mask|(1<<parcels.index((nx,ny)) if (nx,ny) in parcels else 0)
   state=(nx,ny,nm)
   if state not in seen:seen.add(state);queue.append((*state,path+k))
 else:raise AssertionError(('unsolvable',level))
run('COURIER',keys+'x',[],['All routes delivered!'])
run('COURIER','awrdq',[],['Level 1','Parcels 0/3'])
for p in sorted(Path(sys.argv[2]).glob('*.bite')):
 data=p.read_bytes();magic,ver,kind,header,image,bss,entry,reloc=struct.unpack_from('<4sHHIIIII',data)
 assert magic==b'MAPP' and ver==2 and kind==1 and header==128 and image+bss<=16384 and entry<image and len(data)==header+image+4*reloc,(p,image,bss)
 print('PASS BITE header/arena',p.name,image+bss)
print('ALL APPLICATION TEST CASES PASSED')