"""Exercise disjoint RX code, RW FS data and unmapped addresses without Wine."""
import ctypes as C
import subprocess
import tempfile
from pathlib import Path
from test_core import CPU,U,B

Map=C.CFUNCTYPE(C.c_void_p,C.c_void_p,U,U,C.c_int)
class Bus(C.Structure):
    _fields_=[('ctx',C.c_void_p),('map',Map),('fs_base',U)]
def check(step,ext):
    pc,fs=0x401000,0x7fff1000
    code=(B*64)(); data=(B*64)(); log=[]
    @Map
    def translate(ctx,a,n,mode):
        log.append((a,n,mode))
        for base,arr,perms in [(pc,code,[4]),(fs,data,[1,2])]:
            if mode in perms and 0<=a-base<=len(arr)-n:
                return C.addressof(arr)+(a-base)
        return None
    bus=Bus(None,translate,fs)
    cpu=CPU();cpu.eflags=0x202
    def one(bs):
        code[:len(bs)]=bs;cpu.eip=pc;log.clear()
        return step(C.byref(cpu),C.byref(bus))
    data[24:28]=b'ABCD'
    assert one(bytes.fromhex('64a118000000'))==0 and cpu.r[0]==0x44434241
    assert log[-1]==(fs+24,4,1)
    assert one(bytes.fromhex('64a310000000'))==0 and bytes(data[16:20])==b'ABCD'
    assert log[-1]==(fs+16,4,2)
    cpu.r[1]=24
    assert one(bytes.fromhex('648b01'))==0 and cpu.r[0]==0x44434241
    assert one(bytes.fromhex('648d01'))==0 and cpu.r[0]==24
    assert one(bytes.fromhex('6690'))==0
    for b in [0,1,15,127,128,255]:
        for a in range(256):
            cpu.r[0]=a<<8
            for opcode,modrm in [(0x80,0xfc),(0xf6,0xc4)]:
                assert one(bytes([opcode,modrm,b]))==0
                cmp=opcode==0x80
                r=(a-b if cmp else a&b)&255
                flags=0x202|(r==0)*64|(r>=128)*128|(bin(r).count('1')%2==0)*4
                if cmp:
                    signed=lambda x:x if x<128 else x-256
                    flags|=(a<b)|((a%16<b%16)*16)|((not -128<=signed(a)-signed(b)<=127)*2048)
                assert cpu.eflags==flags and cpu.r[0]==a<<8
    assert one(bytes.fromhex('64803d1800000041'))==0 and cpu.eflags&64
    assert one(bytes.fromhex('64f60140'))==0 and not cpu.eflags&64
    for flags in range(32):
        cf,pf,zf,sf,of=[bool(flags&(1<<i)) for i in range(5)]
        cpu.eflags=2|cf|(pf*4)|(zf*64)|(sf*128)|(of*2048)
        truth=[of,not of,cf,not cf,zf,not zf,cf or zf,not(cf or zf),
               sf,not sf,pf,not pf,sf!=of,sf==of,zf or sf!=of,not zf and sf==of]
        for cc,take in enumerate(truth):
            old=cpu.eflags
            cpu.r[0]=7;cpu.r[1]=0x12345678
            assert one(bytes([15,0x40+cc,0xc1]))==0 and cpu.r[0]==(0x12345678 if take else 7)
            assert one(bytes([15,0x90+cc,0xc5]))==0 and cpu.r[1]==0x12340078|(int(take)<<8)
            assert cpu.eflags==old
    cpu.eflags=2;cpu.r[0]=0xffffffff
    assert one(bytes.fromhex('0f4400'))==-1 # CMOV false still reads the unmapped source
    for a in [0,1,0x80000000,0xffffffff,0x71234]:
        for count in [0,1,4,31,32,33]:
            for g in [4,5,7]:
                cpu.eflags=0x247;cpu.r[1]=a
                assert one(bytes([0xc1,0xc1+(g<<3),count]))==0
                n=count%32;signed=a if a<2**31 else a-2**32
                expected=((a<<n) if g==4 else ((a if g==5 else signed)>>n))&0xffffffff
                assert cpu.r[1]==expected
                if n:
                    assert cpu.eflags&1==(a>>(32-n if g==4 else n-1))&1
                    assert bool(cpu.eflags&64)==(not expected)
                else:assert cpu.eflags==0x247
    for a in range(256):
        for b in [0,1,15,127,128,255]:
            for carry in [0,1]:
                cpu.r[0]=0xffffff00|a;cpu.eflags=0x202|carry
                assert one(bytes([0x1c,b]))==0
                val=(a-b-carry)&255
                signed=lambda v:v if v<128 else v-256
                flags=0x202|(a<b+carry)|((a%16<b%16+carry)*16)|((not -128<=signed(a)-signed(b)-carry<=127)*2048)
                flags|=(val==0)*64|(val>=128)*128|(bin(val).count('1')%2==0)*4
                assert cpu.eflags==flags and cpu.r[0]==0xffffff00|val
    for a in [0,1,4,127,128,255]:
        for b in [0,15,128,255]:
            cpu.r[0]=a;cpu.r[3]=0xffffff00|b;cpu.eflags=0x202
            assert one(bytes.fromhex('08c3'))==0
            val=a|b
            assert cpu.r[3]==0xffffff00|val
            assert cpu.eflags==0x202|(val==0)*64|(val>>7)*128|(bin(val).count('1')%2==0)*4
    assert one(bytes.fromhex('666666662e0f1f840000000000'))==0 and cpu.eip==pc+13
    cpu.r[6]=fs+1
    data[1:3]=bytes.fromhex('89ab')
    assert one(bytes.fromhex('0fb73e'))==0 and cpu.r[7]==0xab89
    cpu.r[6]=0xffff89ab
    assert one(bytes.fromhex('0fb7fe'))==0 and cpu.r[7]==0x89ab
    cpu.r[6]=fs+63
    assert one(bytes.fromhex('0fb73e'))==-1 and cpu.r[7]==0x89ab and cpu.eip==pc
    for a in [0,1,0x80,0xff]:
        for b in [0,1,0x80,0xff]:
            for bs,reg,shift,is_or in [(bytes([0x24,b]),0,0,False),(bytes([0x0c,b]),0,0,True),
                  (bytes([0x80,0xc8,b]),0,0,True),(bytes([0x80,0xe0,b]),0,0,False),
                  (bytes.fromhex('20d5'),1,8,False)]:
                cpu.r[0]=0xabcd0000|a;cpu.r[1]=0xabcd0000|(a<<8);cpu.r[2]=b
                before=cpu.r[reg];cpu.eflags=0x203
                assert one(bs)==0
                val=a|b if is_or else a&b
                assert cpu.r[reg]==(before&~(255<<shift))|(val<<shift)
                assert cpu.eflags==0x202|(val==0)*64|(val>>7)*128|(bin(val).count('1')%2==0)*4
    for v in [0]+[1<<i for i in range(32)]+[0xffffffff]:
        cpu.r[0]=0xfeed;cpu.r[1]=v;cpu.eflags=0x203
        assert one(bytes.fromhex('0fbdc1'))==0
        assert cpu.r[0]==(v.bit_length()-1 if v else 0xfeed)
        assert bool(cpu.eflags&64)==(not v)
    cpu.r[0]=0xabcd1111;cpu.r[2]=0x28
    assert one(bytes.fromhex('b014'))==0 and cpu.r[0]==0xabcd1114
    assert one(bytes.fromhex('28d0'))==0 and cpu.r[0]==0xabcd11ec and cpu.eflags&1
    cpu.r[7]=0x80000000;cpu.r[1]=0x11f
    assert one(bytes.fromhex('d3ef'))==0 and cpu.r[7]==1
    for a in [0x00,0x08,0x88,0xf7,0xff]:
        for b in [4,8,0x80,0xff]:
            cpu.r[0]=0xabcd0000|a;cpu.eflags=0x203
            assert one(bytes([0xa8,b]))==0 and cpu.r[0]==0xabcd0000|a
            val=a&b
            assert cpu.eflags==0x202|(val==0)*64|(val>>7)*128|(bin(val).count('1')%2==0)*4
    for a in [0,1,0x5555aaaa,0x80000000,0xffffffff]:
        cpu.r[6]=a;cpu.eflags=0xad7
        assert one(bytes.fromhex('f7d6'))==0 and cpu.r[6]==a^0xffffffff and cpu.eflags==0xad7
    signed16=lambda a:a if a<32768 else a-65536
    for a in [0,1,15,16,32767,32768,65535]:
        for b in [0,1,15,16,32767,32768,65535]:
            cpu.r[2]=0xabcd0000|a;cpu.r[3]=fs+5;cpu.eflags=0x202
            data[1:3]=b.to_bytes(2,'little')
            assert one(bytes.fromhex('662b53fc'))==0
            val=(a-b)&65535
            flags=0x202|(a<b)|((a%16<b%16)*16)|((not -32768<=signed16(a)-signed16(b)<32768)*2048)
            flags|=(val==0)*64|(val>>15)*128|(bin(val&255).count('1')%2==0)*4
            assert cpu.r[2]==0xabcd0000|val and cpu.eflags==flags
    cpu.r[3]=fs+67;old=cpu.r[2],cpu.eflags
    assert one(bytes.fromhex('662b53fc'))==-1 and (cpu.r[2],cpu.eflags)==old and cpu.eip==pc
    x=(B*128)(*range(128))
    for prefix,n in [(b'',16),(b'\xf2',8),(b'\xf3',4)]:
        for op in [16,17]:
            for register in (True,False):
                x[:]=range(128);cpu.r[5]=fs+1
                data[1:17]=bytes(range(224,240));predata=bytes(data)
                bs=prefix+bytes([15,op])+ (bytes([0xc1]) if register else bytes([0x45,0]))
                code[:len(bs)]=bs;cpu.eip=pc;prior=bytes(x)
                assert ext(C.byref(cpu),C.byref(bus),x)==0
                assert cpu.eip==pc+len(bs)
                if op==16:
                    want=prior[16:16+n] if register else predata[1:1+n]
                    assert bytes(x[:16])==want+(prior[n:16] if register else bytes(16-n))
                    assert bytes(x[16:])==prior[16:] and bytes(data)==predata
                elif register:
                    assert bytes(x[16:32])==prior[:n]+prior[16+n:32]
                    assert bytes(data)==predata
                else:
                    assert bytes(data)==predata[:1]+prior[:n]+predata[n+1:]
                    assert bytes(x)==prior
        cpu.r[5]=fs+63;before=bytes(x)
        bs=prefix+bytes.fromhex('0f104500')
        code[:len(bs)]=bs;cpu.eip=pc
        assert ext(C.byref(cpu),C.byref(bus),x)==-1 and bytes(x)==before and cpu.eip==pc
    def vector(codehex):
        bs=bytes.fromhex(codehex);code[:len(bs)]=bs;cpu.eip=pc
        assert ext(C.byref(cpu),C.byref(bus),x)==0
    cpu.r[3]=0x12345678
    vector('660f6ec3');assert bytes(x[:16])==bytes.fromhex('78563412')+bytes(12)
    import struct
    x[:16]=struct.pack('<4I',1,7,0xffffffff,42)
    vector('660f70c01b');assert struct.unpack('<4I',bytes(x[:16]))==(42,0xffffffff,7,1)
    vector('660ffec0');assert struct.unpack('<4I',bytes(x[:16]))==(84,0xfffffffe,14,2)
    cpu.r[3]=fs+1
    vector('f30f7f03');assert bytes(data[1:17])==bytes(x[:16])
    vector('660fefc0');assert bytes(x[:16])==bytes(16)
    vector('f30f6f03');assert bytes(x[:16])==bytes(data[1:17])
    vector('66c7033412');assert bytes(data[1:3])==bytes.fromhex('3412')
    cpu.r[1]=0x98765432
    vector('66890b');assert bytes(data[1:3])==bytes.fromhex('3254')
    assert one(bytes.fromhex('f7d9'))==0 and cpu.r[1]==(-0x98765432)&0xffffffff
    # Native LOCK memory operations. Model INC/DEC flags independently.
    cpu.r[6]=fs+12
    for initial in [0,15,16,127,0x7fffffff,0x80000000,0xffffffff]:
        for inc in (False,True):
            for cf in (0,1):
                cpu.eflags=0x202|cf
                data[16:20]=initial.to_bytes(4,'little')
                assert one(bytes([0xf0,0xff,0x46 if inc else 0x4e,4]))==0
                out=(initial+(1 if inc else -1))&0xffffffff
                assert int.from_bytes(data[16:20],'little')==out
                flags=0x202|cf|(out==0)*64|(out>>31)*128|(bin(out&255).count('1')%2==0)*4
                flags|=((initial&15)==(15 if inc else 0))*16
                flags|=(initial==(0x7fffffff if inc else 0x80000000))*2048
                assert cpu.eflags==flags
    for initial in [0,7,0x80000000,0xffffffff]:
        for expected in [0,7,0x80000000,0xffffffff]:
            data[16:20]=initial.to_bytes(4,'little')
            cpu.r[0]=expected;cpu.r[1]=42
            assert one(bytes.fromhex('f00fb14e04'))==0
            assert int.from_bytes(data[16:20],'little')==(42 if expected==initial else initial)
            assert cpu.r[0]==initial and bool(cpu.eflags&64)==(expected==initial)
    cpu.r[6]=fs+13
    old=bytes(data)
    assert one(bytes.fromhex('f0ff4604'))==-2 and bytes(data)==old
    for addr in [pc,fs+63,0xffffffff]:
        old=bytes(data)
        assert one(bytes([0xa3])+addr.to_bytes(4,'little'))==-1
        assert cpu.eip==pc and bytes(data)==old
    cpu.eip=fs
    assert step(C.byref(cpu),C.byref(bus))==-1 and cpu.eip==fs
    print('mapped RX/RW, FS moffs/ModRM, LEA, CMP/TEST/SBB byte flags, shifts, LOCK atomics, XMM moves and fault atomicity passed')

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        lib=str(Path(tmp)/'core.dylib')
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',str(Path(__file__).with_name('i386.c')),'-o',lib],check=True)
        step=C.CDLL(lib).i386_step_mapped
        step.argtypes=[C.POINTER(CPU),C.POINTER(Bus)]
        ext=C.CDLL(lib).i386_step_ext
        ext.argtypes=[C.POINTER(CPU),C.POINTER(Bus),C.POINTER(B)]
        check(step,ext)
