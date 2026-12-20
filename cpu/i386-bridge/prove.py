"""Run only the pinned project-owned PE32 file-add7 on the bounded i386 core."""
import argparse
import ctypes as C
import hashlib
import os
from pathlib import Path
import platform
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
PINS={'file-add7':'d75c7478a045a70af16de090f0de67928d96ea04cc66407c4547e07580b6100c',
          'file-add7-c':'a16365c899bfe3ffb0248eab927e2fa856472f331922420be6716dd046b066fb'}
PE = HERE.parent / 'i386-fixture/file-add7.exe'
CORE = HERE.parent / 'i386-core'
BASE, N, STACK = 0x400000, 0x100000, 0x4ff000
API = {'CreateFileA': 7, 'ReadFile': 5, 'WriteFile': 5, 'CloseHandle': 1, 'ExitProcess': 1}
U = C.c_uint32
class CPU(C.Structure):
    _fields_ = [('r', U*8), ('eip', U), ('eflags', U), ('mem', C.POINTER(C.c_uint8)), ('base', U), ('size', U)]

def prove(step, image, folder, expect, mapped=False):
    buf = bytearray(N)
    backing = (C.c_uint8*N).from_buffer(buf)
    cpu = CPU(mem=backing, base=BASE, size=N, eflags=2)
    def check(ok, reason):
        if not ok: raise ValueError(reason)
    def index(a,n):
        i = a-BASE
        check(0 <= i <= N-n, 'guest address outside mapped arena')
        return i
    def read(a,n):
        i=index(a,n); return bytes(buf[i:i+n])
    def put(a,s):
        i=index(a,len(s)); buf[i:i+len(s)] = s
    def word(a): return int.from_bytes(read(a,4),'little')
    def store(a,v): put(a,struct.pack('<I',v))
    def string(a):
        s=read(a,128); check(0 in s,'unterminated string')
        return s.split(b'\0',1)[0].decode('ascii')
    def u32(off): return struct.unpack_from('<I',image,off)[0]
    def u16(off): return struct.unpack_from('<H',image,off)[0]
    p=u32(0x3c); opt=p+24
    check(image[:2]==b'MZ' and image[p:p+4]==b'PE\0\0' and u16(p+4)==0x14c and u16(opt)==0x10b and u32(opt+28)==BASE,'not expected PE32/i386')
    check(u32(opt+56)<N//2,'oversize guest image')
    code=[]
    for i in range(u16(p+6)):
        h=opt+u16(p+20)+40*i
        vs,rva,n,f=struct.unpack_from('<IIII',image,h+8)
        check(f+n <= len(image) and rva+max(vs,n)<N//2,'bad section bounds')
        put(BASE+rva,image[f:f+n])
        if u32(h+36)&0x20000000: code.append((BASE+rva,BASE+rva+vs))
    imp=BASE+u32(opt+104)
    ilt,_,_,lib,iat=struct.unpack('<5I',read(imp,20))
    check(string(BASE+lib).lower()=='kernel32.dll' and read(imp+20,20)==bytes(20),'unexpected DLL')
    traps={}
    for i in range(len(API)+1):
        t=word(BASE+(ilt or iat)+4*i)
        if not t: break
        name=string(BASE+t+2)
        check(name in API and name not in traps.values(),'unexpected import')
        trap=0x70000000+4*i; traps[trap]=name; store(BASE+iat+4*i,trap)
    check(set(traps.values())==set(API),'missing imports')
    cpu.eip=BASE+u32(opt+16); cpu.r[4]=STACK
    if mapped: return buf[:N//2], cpu.eip, code, traps
    files={}; trace=[]
    try:
        for count in range(4096):
            name=traps.get(cpu.eip)
            if name is None:
                check(any(lo<=cpu.eip<hi for lo,hi in code),'non-code PC')
                pc=cpu.eip; rc=step(C.byref(cpu))
                check(rc==0, f'i386 step {rc} at {pc:#x}'); continue
            trace.append(name)
            sp=cpu.r[4]; ret=word(sp)
            args=[word(sp+4+4*i) for i in range(API[name])]
            if name=='ExitProcess':
                check(args[0]==expect, f'unexpected exit {args[0]}')
                return count, trace
            if name=='CreateFileA':
                path,access,share,sec,mode,attrs,template=args
                key=(string(path),access,mode)
                modes={('throttle-in.bin',0x80000000,3):('rb',101), ('throttle-out.bin',0x40000000,2):('xb',102)}
                check(key in modes and (share,sec,attrs,template)==(0,0,128,0),'unsupported file open')
                m,h=modes[key]; check(h not in files,'already open')
                try: files[h]=(folder/key[0]).open(m); value=h
                except OSError: value=0xffffffff
            elif name in ('WriteFile','ReadFile'):
                h,a,n,out,over=args
                check(h in files and h==(101 if name=='ReadFile' else 102) and n==4 and over==0,'unsupported file operation')
                if name=='ReadFile':
                    data=files[h].read(4); put(a,data); done=len(data)
                else: done=files[h].write(read(a,4))
                store(out,done); value=1
            else:
                h,=args; check(h in files,'invalid handle'); files.pop(h).close(); value=1
            cpu.r[0]=value; cpu.r[4]=sp+4*(1+len(args)); cpu.eip=ret
        raise ValueError('guest instruction budget exhausted')
    finally:
        for f in files.values(): f.close()

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--stdin',action='store_true',help='wait for one unsigned 32-bit input on stdin')
    ap.add_argument('--run-dir',type=Path,help='fresh private directory containing only throttle-in.bin')
    ap.add_argument('--wait',action='store_true',help='hold until newline on stdin')
    ap.add_argument('--no-engine',action='store_true',help='negative control: do not step guest')
    ap.add_argument('--fixture',choices=list(PINS),default='file-add7')
    args=ap.parse_args()
    if (args.wait or args.no_engine) and not args.run_dir: ap.error('--run-dir required')
    if args.run_dir and args.stdin: ap.error('--stdin incompatible with --run-dir')
    if platform.machine()!='arm64' or platform.system()!='Darwin':
        raise SystemExit('native Darwin arm64 process required')
    image=PE.with_name(args.fixture+'.exe').read_bytes()
    if hashlib.sha256(image).hexdigest()!=PINS[args.fixture]:
        raise SystemExit('not the pinned file-add7 fixture')
    with tempfile.TemporaryDirectory(prefix='throttle-i386-') as t:
        folder=Path(t); lib=folder/'i386.dylib'
        subprocess.run(['/usr/bin/clang','-arch','arm64','-std=c11','-O2','-dynamiclib',str(CORE/'i386.c'),'-o',str(lib)],check=True)
        dylib=C.CDLL(str(lib)); step=dylib.i386_step
        step.argtypes=[C.POINTER(CPU)]; step.restype=C.c_int
        print(f'host=Darwin/{platform.machine()} pid={os.getpid()} shim=POSIX fixture={args.fixture}.exe', flush=True)
        if args.run_dir:
            import sys
            run=args.run_dir.resolve(strict=True)
            f=run/'throttle-in.bin'
            if set(run.iterdir())!={f} or f.is_symlink() or not f.is_file() or f.stat().st_size!=4:
                raise SystemExit('fresh directory with only one four-byte ordinary throttle-in.bin required')
            if args.wait:
                print('READY: newline starts execution; EOF stops', flush=True)
                if not sys.stdin.readline(): return
            if args.no_engine:
                print('engine disabled, guest not run'); raise SystemExit(78)
            count, trace=prove(step,image,run,0)
            print(f'exit=0 guest_steps={count+1-len(trace)} calls={",".join(trace)}')
            return
        cases=[0,1,0xffffffff,0xfffffff9,None,'short']
        if args.stdin:
            import sys
            print('READY: enter one uint32 value, or EOF to stop',flush=True)
            line=sys.stdin.readline()
            if not line: return
            seed=int(line.strip(),0)
            if not 0<=seed<=0xffffffff: raise SystemExit('uint32 required')
            cases=[seed]
        for i,seed in enumerate(cases):
            run=folder/str(i); run.mkdir()
            if seed is not None:
                (run/'throttle-in.bin').write_bytes(b'x' if seed=='short' else struct.pack('<I',seed))
            expected_exit=int(not isinstance(seed,int))
            count,trace=prove(step,image,run,expected_exit)
            output=run/'throttle-out.bin'
            if isinstance(seed,int):
                expected=(seed+7)&0xffffffff
                if output.read_bytes()!=struct.pack('<I',expected): raise RuntimeError('wrong guest output')
                print(f'input={seed} output={expected} output_hex={output.read_bytes().hex()} ',end='')
            else:
                if output.exists(): raise RuntimeError('unexpected guest output')
                print(f'input={seed} output=absent ',end='')
            print(f'exit={expected_exit} guest_steps={count+1-len(trace)} calls={",".join(trace)}')
if __name__=='__main__': main()
