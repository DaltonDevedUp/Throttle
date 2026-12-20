"""Synthetic context/stdio unit test. Does not launch Wine."""
import ctypes as C,sys,struct
from pathlib import Path
root=Path(__file__).resolve().parents[2]
U=C.c_ulonglong; D=C.c_uint; B=C.c_ubyte
class Call(C.Structure):
    _fields_=[('result',U),('handle',U),('op',D),('count',D),('xfer',D),('data',B*256)]
class Packet(C.Structure):
    _fields_=[('req',Call),('base',U),('rip',U),('regs',U*16),('iat',U*4),('returnPC',U),('code',B*1024),('marker',D),('profile',D)]
lib=C.CDLL(str(root/'.runtime/arm64ec-jit/xtajit64.so'))
run=C.CFUNCTYPE(C.c_int,C.c_void_p)((C.c_void_p*1).in_dll(lib,'__wine_unix_call_funcs')[0])
p=Packet(); p.base=0x150000000; p.rip=p.base+4096; p.regs[4]=0x3000fff8; p.iat[:]=[101,102,103,104]
pe=(root/'.runtime/cpu/x64-standard.exe').read_bytes()
nt=struct.unpack_from('<I',pe,60)[0]; sec=nt+24+struct.unpack_from('<H',pe,nt+20)[0]; raw=struct.unpack_from('<I',pe,sec+20)[0]; p.code[:184]=pe[raw:raw+184]
case=sys.argv[1]
if case=='badcode': p.code[9]^=1
if case=='badrip': p.rip+=1
if case=='badiat': p.iat[1]=p.iat[0]
if case in ('badcode','badrip','badiat'):
    assert run(C.byref(p))!=0
else:
    value=0xd4c39800f378e12a; seen=[]; output=None
    for _ in range(6):
        assert not run(C.byref(p)); r=p.req; seen.append(r.op)
        if r.op==1: r.result=10 if r.count==2**32-10 else 11
        elif r.op==2: r.data[:8]=value.to_bytes(8,'little'); r.result=1; r.xfer=3 if case=='short' else 8
        elif r.op==3: output=int.from_bytes(bytes(r.data[:r.count]),'little'); r.result=1; r.xfer=r.count
        elif r.op==4: break
        else: raise AssertionError('bad operation')
    if case=='short': assert seen==[1,2,4] and r.count==75
    else: assert seen==[1,2,1,3,4] and r.count==73 and output==(((value^0x5448524f54544c45)*37+11)%(2**64))
print(case,'PASS (synthetic CPU-area unit)')
