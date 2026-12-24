# SPDX-License-Identifier: GPL-3.0-only
# SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
"""Generate an original synthetic test tone sequence using system libmp3lame."""
import ctypes as c, math, sys, pathlib
lib=c.CDLL("libmp3lame.so.0")
lib.lame_init.restype=c.c_void_p
g=lib.lame_init()
def call(name,*nums):
 f=getattr(lib,name);f.argtypes=[c.c_void_p]+[c.c_int]*len(nums);f.restype=c.c_int
 return f(g,*nums)
for name,n in [('lame_set_in_samplerate',44100),('lame_set_num_channels',1),('lame_set_brate',64),('lame_set_mode',3),('lame_set_bWriteVbrTag',0)]:
 assert call(name,n)==0
assert call('lame_init_params')==0
sr=44100;n=sr*6
samples=(c.c_short*n)()
for i in range(n):
 t=i/sr;sec=int(t);x=t-sec
 envelope=min(1,x*40,(1-x)*40)
 samples[i]=round(5400*envelope*math.sin(2*math.pi*(330+55*sec)*t))
out=(c.c_ubyte*(int(1.25*n)+7200))()
lib.lame_encode_buffer.argtypes=[c.c_void_p,c.POINTER(c.c_short),c.POINTER(c.c_short),c.c_int,c.POINTER(c.c_ubyte),c.c_int]
size=lib.lame_encode_buffer(g,samples,samples,n,out,len(out));assert size>0
data=bytes(out[:size]);lib.lame_encode_flush.argtypes=[c.c_void_p,c.POINTER(c.c_ubyte),c.c_int]
size=lib.lame_encode_flush(g,out,len(out));assert size>=0
lib.lame_close.argtypes=[c.c_void_p];lib.lame_close(g)
pathlib.Path(sys.argv[1]).write_bytes(data+bytes(out[:size]))
