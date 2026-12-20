"""Synthetic VM-level negatives and non-attach cases; not an end-to-end Wine test."""
import ctypes as C
from pathlib import Path
import struct
root=Path(__file__).resolve().parents[2]
U=C.c_ulonglong; D=C.c_uint; B=C.c_ubyte
class Call(C.Structure):
    _fields_=[('result',U),('handle',U),('op',D),('count',D),('xfer',D),('data',B*256)]
class Packet(C.Structure):
    _fields_=[('req',Call),('base',U),('rip',U),('regs',U*16),('iat',U*4),('returnPC',U),('code',B*1024),('marker',D),('profile',D)]
lib=C.CDLL(str(root/'.runtime/arm64ec-jit/xtajit64.so'))
run=C.CFUNCTYPE(C.c_int,C.c_void_p)((C.c_void_p*1).in_dll(lib,'__wine_unix_call_funcs')[0])
pe=(root/'cpu/tls-fixture/tls-check.exe').read_bytes()
nt=struct.unpack_from('<I',pe,60)[0]; sec=nt+24+struct.unpack_from('<H',pe,nt+20)[0]; raw=struct.unpack_from('<I',pe,sec+20)[0]
def packet():
    p=Packet(); p.base=0x150000000; p.rip=p.base+0x1000; p.regs[1]=p.base; p.regs[4]=0x3000fff8;p.returnPC=0x1234
    p.iat[:]=[101,102,103,104];p.profile=1;p.code[:218]=pe[raw:raw+218];return p
for reason in [0,1,2,3,42,1]:
    p=packet();p.regs[2]=reason;p.marker=0xfffffffc
    assert run(C.byref(p))==0 and p.req.op==5 and p.marker==((0xfffffffc+(11 if reason==1 else 0))&0xffffffff)
p=packet();p.code[10]^=1;assert run(C.byref(p))!=0
from profiles import fixtures, profile
text,length,entry,image,iat,marker,callbacks,code=profile(*fixtures[2])
def packet2(rva, initial):
    p=packet();p.profile=2;p.rip=p.base+rva;p.code[:length]=code;p.regs[2]=1;p.marker=initial;return p
for sequence, expected in [(callbacks,23),(callbacks[::-1],11),([callbacks[1]],0)]:
    marker=0
    for rva in sequence:
        p=packet2(rva,marker)
        assert run(C.byref(p))==0 and p.req.op==5
        marker=p.marker
    assert marker==expected
print('Alternate layout TLS synthetic PASS: correct order -> 23; reversed -> 11; only second -> 0')
p=packet();p.rip+=20;assert run(C.byref(p))==0 and p.req.op==4 and p.req.count==76
print('TLS synthetic PASS: attach + wraparound, non-attach leaves marker intact, altered code rejected, direct entry without callback exits 76')
