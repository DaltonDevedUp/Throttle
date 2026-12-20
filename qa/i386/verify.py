"""Independent Darwin host, exact-file and negative controls. No Wine prefix."""
import select,ctypes,datetime,hashlib,json,os,platform,secrets,shutil,subprocess,tempfile,time
from pathlib import Path
from inspect_pe import FIXTURE,ROOT,inspect,need
HERE=Path(__file__).resolve().parent
ARCH='/usr/bin/arch'; PY='/usr/bin/python3'; BRIDGE=ROOT/'cpu/i386-bridge/prove.py'
def disk():
    need(shutil.disk_usage(ROOT).free>=4*1024**3,'requires 4 GiB free')
def native(p):
    lib=ctypes.CDLL(None); mib=(ctypes.c_int*12)(); n=ctypes.c_size_t(12)
    need(lib.sysctlnametomib(b'sysctl.proc_cputype',mib,ctypes.byref(n))==0 and n.value<12,'sysctl MIB unavailable')
    mib[n.value]=p.pid
    for _ in range(300):
        need(p.poll() is None,'bridge exited before live observation')
        fields=subprocess.check_output(['/bin/ps','-p',str(p.pid),'-o','ppid=,comm='],text=True).strip().split(None,1)
        cpu=ctypes.c_int(); size=ctypes.c_size_t(4)
        if len(fields)==2 and fields[0]==str(os.getpid()) and Path(fields[1]).name.lower() in ('python','python3','python3.9') and lib.sysctl(mib,n.value+1,ctypes.byref(cpu),ctypes.byref(size),None,0)==0 and cpu.value==0x100000c:
            return {'pid':p.pid,'parent_pid':os.getpid(),'process':Path(fields[1]).name,'cputype':'0x0100000c','observer':'external ps direct-child check + sysctl.proc_cputype'}
        time.sleep(.015)
    raise RuntimeError('native bridge not observed')
def run(seed,off,guest):
    disk()
    with tempfile.TemporaryDirectory(prefix='throttle-qa-i386-') as tmp:
        d=Path(tmp); src=d/'throttle-in.bin'; out=d/'throttle-out.bin'
        src.write_bytes(seed.to_bytes(4,'little')); need(not out.exists(),'stale output')
        env={k:v for k,v in os.environ.items() if not k.startswith(('DYLD_','PYTHON','WINE','CX_'))}
        p=subprocess.Popen([ARCH,'-arm64',PY,str(BRIDGE),'--fixture',guest,'--run-dir',str(d),'--wait']+(['--no-engine'] if off else []),stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=env)
        try:
            need(select.select([p.stdout],[],[],15)[0],'bridge readiness timeout')
            first=p.stdout.readline()
            need(b'host=Darwin/arm64' in first and guest.encode()+b'.exe' in first,'unexpected bridge header')
            need(p.stdout.readline().startswith(b'READY:'),'missing bridge wait')
            observed=native(p)
            stdout,stderr=p.communicate(b'\n',timeout=30)
        finally:
            if p.poll() is None:p.kill();p.wait()
        expected=((seed+7)%(2**32)).to_bytes(4,'little').hex()
        got=out.read_bytes().hex() if out.exists() else None
        if off: need(p.returncode==78 and b'engine disabled' in stdout and got is None,'no-engine control must fail and produce no bytes')
        else: need(p.returncode==0 and got==expected,'positive failed: '+(stdout+stderr).decode(errors='replace'))
        need(src.read_bytes()==seed.to_bytes(4,'little'),'input changed')
        return dict(guest=guest,input_hex=src.read_bytes().hex(),expected_if_executed=expected,output_hex=got,engine_enabled=not off,host_exit=p.returncode,live_observation=observed)
def main():
    disk(); names=('file-add7','file-add7-c'); guests=[inspect(n) for n in names]
    with tempfile.TemporaryDirectory(prefix='throttle-qa-build-') as t:
        for name in ('file-add7.S','file-add7-c.c','build.sh'):shutil.copyfile(FIXTURE.parent/name,Path(t)/name)
        subprocess.run(['/bin/sh',str(Path(t)/'build.sh')],cwd=t,check=True)
        for name in names:
            f=name+'.exe'
            need((Path(t)/f).read_bytes()==FIXTURE.with_name(f).read_bytes(),'independent rebuild mismatch: '+f)
    cpu=ROOT/'throttle-cpu'
    arch=subprocess.check_output(['/usr/bin/lipo','-archs',cpu],text=True).strip(); need(arch=='arm64','baseline not ARM64-only')
    summary=subprocess.check_output([cpu],text=True).splitlines()[-1]
    need(summary.startswith('PASS'),'baseline comparison failed')
    seeds=[secrets.randbits(32),secrets.randbits(32),0xffffffff]
    receipt=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),scope='Owned pinned i386 PE executed via native Darwin hosted interpreter and POSIX shim. No ordinary Wine loading, WoW64, Steam, or performance claim.',guests=guests,rebuild='Both independently rebuilt byte-identical: assembler+linker for .S; GCC for .c',baseline={'arch':arch,'result':summary},cases=[run(x,False,g) for g in names for x in seeds]+[run(seeds[0],True,g) for g in names])
    disk(); (HERE/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n'); print('PASS: independent i386 QA')
if __name__=='__main__': main()
