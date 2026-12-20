"""Verify only the immutable project-owned fixture, private Wine build and disposable prefixes."""
import argparse, hashlib, json, os, re, secrets, shutil, struct, subprocess, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]; sys.path.insert(0,str(ROOT/'qa'))
from host_observer import observe
FIX=ROOT/'cpu/tls-fixture/tls-check.exe'
SHA='49d8a14b60df718f0371d65724ef7ef0e148b254cf5c32bde9546e4ceaacb179'
STAGE=ROOT/'.runtime/ec-darwin-r1'; BUILD=STAGE/'build'; LOADER=BUILD/'loader/wine'
MARKER=11
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def meta():
    b=FIX.read_bytes(); assert hashlib.sha256(b).hexdigest()==SHA
    def read(f,o): return struct.unpack_from('<'+f,b,o)
    pe,=read('I',60); assert b[pe:pe+4]==b'PE\0\0'; h=pe+4
    mach,n=read('HH',h); opt=h+20; optlen,=read('H',h+16)
    assert mach==0x8664 and read('H',opt)[0]==0x20b
    base,=read('Q',opt+24); entry,=read('I',opt+16)
    rows=[read('8sIIII',opt+optlen+40*i) for i in range(n)]
    def off(r):
        for _,_,addr,size,raw in rows:
            if addr<=r<addr+size: return raw+r-addr
        raise ValueError(r)
    tls,sz=read('II',opt+112+9*8); assert sz>=40
    cbarr,=read('Q',off(tls)+24); cbs=[]
    for i in range(8):
        cb,=read('Q',off(cbarr-base+8*i))
        if not cb: break
        assert cb>base and cb-base!=entry
        cbs.append(cb-base)
    else: raise ValueError('unterminated TLS callback array')
    assert cbs and len(set(cbs))==len(cbs)
    return dict(sha256=SHA,machine=hex(mach),base=base,tls_rva=tls,callback_rvas=cbs,entry_rva=entry)
def run(mode):
    m=meta(); assert subprocess.check_output(['/usr/bin/lipo','-archs',str(LOADER)],text=True).strip()=='arm64'
    with tempfile.TemporaryDirectory(prefix='throttle-tls-verifier-') as d:
        build=BUILD; loader=LOADER
        if mode=='no-sidecar':
            build=Path(d)/'build'; subprocess.run(['/bin/cp','-cR',str(BUILD),str(build)],check=True)
            # This is the disposable clone only; leave all shared binaries intact.
            (build/'dlls/xtajit64/xtajit64.so').unlink()
            for source in STAGE.glob('wine-macos-arm64-*'):
                if source.is_dir(): (Path(d)/source.name).symlink_to(source, target_is_directory=True)
            loader=build/'loader/wine'
        p=Path(d)/'prefix'; sy=p/'drive_c/windows/system32'; sy.mkdir(parents=True)
        dos=p/'dosdevices'; dos.mkdir(); (dos/'c:').symlink_to('../drive_c'); (dos/'z:').symlink_to('/')
        hashes={}
        for name in ('ntdll','kernelbase','kernel32','apisetschema','xtajit64'):
            src=build/'dlls'/name/'aarch64-windows'/(name+'.dll')
            if mode=='stock' and name=='xtajit64': src=STAGE/'stock-xtajit64.dll'
            dst=sy/(name+'.dll'); shutil.copyfile(src,dst); hashes[name]=sha(dst)
        env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
        env.update(WINEPREFIX=str(p),WINEDEBUG='-all,err+all,+loaddll')
        if mode!='off': env['WINEARM64ECEMU']='1'
        inp=secrets.token_bytes(8 if mode!='short' else 2)
        with tempfile.TemporaryFile() as err:
            proc=subprocess.Popen([loader,FIX],env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err)
            host=None; errors=[]
            try:
                if mode=='positive':
                    limit=time.monotonic()+9
                    while proc.poll() is None and time.monotonic()<limit:
                        time.sleep(.12)
                        try: h=observe(proc,FIX.name)
                        except (RuntimeError,OSError,subprocess.SubprocessError) as e: errors.append(str(e)); continue
                        host=h
                        if h['waiting_in_win32_read'] and h['xtajit_mappings']: break
                out,_=proc.communicate(input=inp,timeout=25)
            finally:
                if proc.poll() is None: proc.kill(); proc.wait()
            err.seek(0); lines=err.read().decode(errors='replace').splitlines()
        wanted=((int.from_bytes(inp,'little')^0x5448524f54544c45)*37+MARKER)%(1<<64)
        tr=[int(x,16) for l in lines for x in re.findall(r'Throttle ExitToX64 x9=(?:0x)?([a-fA-F0-9]+)',l)]
        # Compare observed dispatch addresses relative to runtime image base, not preferred base.
        bases=[int(x,16) for l in lines if 'Throttle ExitToX64 x9=' in l for x in re.findall(r'primary=(?:0x)?([a-fA-F0-9]+)',l)]
        rvas=[a-b for a,b in zip(tr,bases)]; order=rvas==m['callback_rvas']+[m['entry_rva']]
        returns=[tuple(map(int,m)) for l in lines for m in re.findall(r'owned callback returned to Wine, reason=(\d+) marker=(\d+)',l)]
        order=order and returns==([(1,11),(1,23)] if MARKER==23 else [(1,11)])
        if mode=='positive':
            ok=bool(order and host and host['waiting_in_win32_read'] and host['xtajit_mappings'] and out==wanted.to_bytes(8,'little') and proc.returncode==73)
        elif mode=='short': ok=order and out==b'' and proc.returncode==75
        elif mode=='no-sidecar': ok=out==b'' and proc.returncode==87 and rvas==m['callback_rvas'][:1] and any('0xc0000135' in l for l in lines)
        elif mode=='off': ok=out==b'' and proc.returncode==53 and not rvas
        else: ok=False  # A prefix DLL alone is not a stock control when Wine prefers its built-in tree.
        return dict(mode=mode,pass_test=ok,pid=proc.pid,fixture=m,loader_sha=sha(LOADER),prefix=str(p),dll_sha=hashes,sidecar_sha=(None if mode=='no-sidecar' else sha(build/'dlls/xtajit64/xtajit64.so')),dispatch_rvas=rvas,callback_returns=returns,host=host,sample_errors=errors[-1:],input=inp.hex(),expected=(wanted.to_bytes(8,'little').hex() if mode=='positive' else ''),output=out.hex(),exit=proc.returncode,diagnostics=[l for l in lines if 'Throttle' in l or 'throttle-' in l or ':err:' in l or ':trace:loaddll:' in l][-60:])
if __name__=='__main__':
    a=argparse.ArgumentParser(); a.add_argument('mode',choices=['positive','short','off','stock','no-sidecar']); a.add_argument('--v2',action='store_true'); a.add_argument('--initial-base',action='store_true'); args=a.parse_args()
    if args.v2:
        FIX=ROOT/'cpu/tls-fixture-v2/tls-check.exe'; SHA='ba5673b6a282f91c5f82c3a60b45ed7e588b4329c31f1f19c751ad0144bab509'; MARKER=23
    if args.initial_base:
        FIX=ROOT/'qa/tls/alternate-base-original.exe'; SHA='2eb63606a3d48ec54035316130c43adb58528e70129507195e0984ed49db450b'; MARKER=23
    result=run(args.mode); print(json.dumps(result,indent=2)); sys.exit(0 if result['pass_test'] else 1)
