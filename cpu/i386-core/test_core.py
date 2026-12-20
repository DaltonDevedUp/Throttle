"""Differential tests: native C decoder vs independent Python integer/ABI models."""
import ctypes as C
import platform
import random
import subprocess
import tempfile
from pathlib import Path

U = C.c_uint32
B = C.c_uint8

class CPU(C.Structure):
    _fields_ = [('r', U*8), ('eip', U), ('eflags', U),
                ('mem', C.POINTER(B)), ('base', U), ('size', U)]

def run(step):
    rng = random.Random(386)
    mask = 2**32-1
    def signed(v):
        return v if v < 2**31 else v-2**32
    def state(code):
        arr = (B*256)()
        arr[:len(code)] = code
        c = CPU((U*8)(), 0x1000, 0x202, arr, 0x1000, len(arr))
        c.r[4] = 0x1100
        return c,arr
    total = 0
    for op in [0x05,0x0d,0x25,0x2d,0x35,0x3d]:
        edges = [0,1,15,16,127,128,255,2**31-1,2**31,mask]
        for a,b in [(a,b) for a in edges for b in edges] + [(rng.getrandbits(32),rng.getrandbits(32)) for _ in range(300)]:
            c,_ = state(bytes([op])+b.to_bytes(4,'little'))
            c.r[0]=a
            assert step(C.byref(c))==0
            full={5:a+b,13:a|b,37:a&b,45:a-b,53:a^b,61:a-b}[op]
            out=full&mask
            assert c.r[0]==(a if op==61 else out)
            flags=0x202 | (bin(out&255).count("1")%2==0)*4 | (out==0)*64 | (signed(out)<0)*128
            if op in [5,45,61]:
                carry = full < 0 or full > mask
                s = signed(a)+(signed(b) if op==5 else -signed(b))
                half = ((a%16+b%16)>15) if op==5 else ((a%16)<(b%16))
                flags |= carry | (half*16) | ((not -2**31<=s<2**31)*2048)
            assert c.eflags==flags and c.eip==0x1005
            total += 1
    branches=0
    for flags5 in range(32):
        cf,pf,zf,sf,of=[bool(flags5 & (1<<i)) for i in range(5)]
        flags=2 | cf | (pf*4) | (zf*64) | (sf*128) | (of*2048)
        truths=[of,not of,cf,not cf,zf,not zf,cf or zf,not(cf or zf),
                sf,not sf,pf,not pf,sf!=of,sf==of,zf or sf!=of,not zf and sf==of]
        for i,take in enumerate(truths):
            for code,delta in [(bytes([0x70+i,0xfe]),-2),
                               (bytes([0x0f,0x80+i,12,0,0,0]),12)]:
                c,m=state(code);c.eflags=flags
                assert step(C.byref(c))==0
                assert c.eip==0x1000+len(code)+(delta if take else 0)
                branches+=1
    # import-like indirect call [ebx + ecx*4 + 8]; stack return, ret 8
    c,m=state(bytes.fromhex('ff548b08'))
    c.r[3]=0x1040;c.r[1]=4
    m[0x58:0x5c]=bytes.fromhex('80100000');m[0x80:0x83]=bytes.fromhex('c20800')
    assert step(C.byref(c))==0 and c.eip==0x1080 and c.r[4]==0x10fc
    assert bytes(m[-4:])==bytes.fromhex('04100000')
    assert step(C.byref(c))==0 and c.eip==0x1004 and c.r[4]==0x1108
    for code,sp,rc in [('0f0b',0x1100,-2),('50',0x1002,-1),('8305ff10000007',0x1100,-1)]:
        c,m=state(bytes.fromhex(code));c.r[4]=sp
        before=bytes(c),bytes(m)
        assert step(C.byref(c))==rc and (bytes(c),bytes(m))==before
    print(f'{platform.machine()}: {total} arithmetic and {branches} branch cases, indirect stdcall and 3 fault cases passed')

if __name__=='__main__':
    here = Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory() as tmp:
        lib = str(Path(tmp)/'core.dylib')
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',str(here/'i386.c'),'-o',lib],check=True)
        step = C.CDLL(lib).i386_step
        step.argtypes = [C.POINTER(CPU)]
        step.restype = C.c_int
        run(step)
