"""Owned ordinary Wine launch tests. Refuses unknown guest or a non-native runtime."""
from pathlib import Path
import ctypes as C, hashlib, json, os, platform, re, shutil, signal, struct, subprocess as sp, tempfile, time
from step_oracle import verify
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent.parent
RUNTIME=ROOT/'.runtime'
B=RUNTIME/'owned-wow32-r1/build'
PE=HERE/'ThrottleExit73.exe'
PIN='f54b6889765fc5726decd1111967257e26ef38c96ebd376120d1ba92fcec6e3e'
PROBE=RUNTIME/'owned-wow32-probe/xtajit.dll'
HASH=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
def guard():
    if shutil.disk_usage(ROOT).free<4*2**30: raise SystemExit('4 GiB floor')
def cpu_of(pid):
    lib=C.CDLL(None,use_errno=True)
    mib=(C.c_int*24)(); n=C.c_size_t(23)
    if lib.sysctlnametomib(b'sysctl.proc_cputype',mib,C.byref(n)): return None
    mib[n.value]=pid; v=C.c_int(); size=C.c_size_t(4)
    if lib.sysctl(mib,n.value+1,C.byref(v),C.byref(size),None,0): return None
    return hex(v.value)
def run(mode,guest):
    guard()
    with tempfile.TemporaryDirectory(prefix='wow32-qa-',dir=RUNTIME) as tmp:
        t=Path(tmp); prefix=t/'prefix'; winds=prefix/'drive_c/windows'
        dirs=[winds/'system32',winds/'syswow64']
        for d in dirs: d.mkdir(parents=True)
        # Only private, project-built DLLs; no reads or copies of a user Wine prefix.
        for arch,d,names in [('aarch64',dirs[0],'ntdll kernelbase kernel32 apisetschema wow64 wow64win win32u'),('i386',dirs[1],'ntdll kernelbase kernel32 apisetschema')]:
            for name in names.split():
                f=B/f'dlls/{name}/{arch}-windows/{name}.dll'
                if f.exists(): shutil.copy(f,d)
        if mode in ('probe','first','step'): shutil.copy(PROBE if mode=='probe' else PROBE.parent/mode/PROBE.name,dirs[0]/'xtajit.dll')
        dd=prefix/'dosdevices'; dd.mkdir(); (dd/'c:').symlink_to('../drive_c')
        g=prefix/'drive_c'/guest.name; shutil.copy(guest,g)
        e={'HOME':str(t),'PATH':'/usr/bin:/bin','TMPDIR':str(t),'WINEPREFIX':str(prefix),'WINEWOW64EMU':'1','WINEARCH':'wow64','WINEDEBUG':'-all,+module,+process,+debugstr,+loaddll,+wow,err+all'}
        cmd=[str(B/'loader/wine'),'C:\\'+g.name]; blob=struct.pack('<Q',42)
        try:
            with (t/'in').open('wb') as f: f.write(blob)
            with (t/'in').open('rb') as fi,(t/'out').open('wb') as fo,(t/'err').open('wb') as fe:
                p=sp.Popen(cmd,env=e,cwd=t,stdin=fi,stdout=fo,stderr=fe,start_new_session=True)
                deadline=time.monotonic()+22; cpus=set()
                while p.poll() is None:
                    c=cpu_of(p.pid)
                    if c: cpus.add(c)
                    if time.monotonic()>deadline or shutil.disk_usage(ROOT).free<4*2**30:
                        os.killpg(p.pid,signal.SIGKILL); p.wait(); break
                    time.sleep(.005)
            log=(t/'err').read_text(errors='replace'); stdout=(t/'out').read_bytes()
            traces=[line for line in log.splitlines() if re.search(r'err:|xtajit|THROTTLE_WOW32|could not|failed to|cannot |wow64win\.dll|syswow64.*ntdll\.dll',line,re.I)]
            (HERE/(mode+".log")).write_text(log)
            marker='THROTTLE_WOW32_DISCOVERY:BTCpuProcessInit:probe-only' in log
            native=(cpus=={'0x100000c'})
            expected=struct.pack('<Q',((42^0x5448524f54544c45)*37+11)%(2**64))
            missing=any('xtajit' in s.lower() and re.search(r'failed|could not|not found|cannot|unable|couldn.t',s,re.I) for s in traces)
            mapped_guest=any('map_image_into_view mapping PE file' in line and g.name.lower() in line.lower() for line in log.splitlines())
            guest_ntdll=any('load_wow64_ntdll loaded' in line and 'syswow64' in line.lower() for line in log.splitlines())
            first_context=bool(re.search(r'THROTTLE_WOW32_FIRST:BTCpuSimulate machine=014c context=\S+ eip=[0-9a-f]{8} esp=[0-9a-f]{8}',log,re.I))
            step_report=verify(log,dirs[1]/'ntdll.dll') if mode=='step' else None
            passed=native and mapped_guest and (mode=='native' or guest_ntdll) and {'native':p.returncode==73 and stdout==expected,'missing':missing and not marker and p.returncode==53 and not stdout,'probe':p.returncode==93 and marker,'first':p.returncode==95 and first_context,'step':p.returncode==97 and step_report is not None}[mode]
            return dict(mode=mode,runtime_sha256={i:HASH(B/i) for i in ('loader/wine','server/wineserver','dlls/ntdll/ntdll.so')},module_sha256=HASH(dirs[0]/'xtajit.dll') if (dirs[0]/'xtajit.dll').exists() else None,command=cmd,sha256=HASH(g),pid=p.pid,kernel_process_cputypes=sorted(cpus),exit=p.returncode,stdout=stdout.hex(),mapped_command_guest=mapped_guest,loaded_wow64_ntdll=guest_ntdll,first_context_marker=first_context,module_init_marker=marker,explicit_missing_module=missing,check_passed=passed,startup_instruction_receipt=step_report,app_entry_proven=False,guest_exit_proven=False,guest_execution_proven=passed and mode=='step',trace=traces[-25:])
        finally:
            for arg in ['-k','-w']:
                try: sp.run([str(B/'server/wineserver'),arg],env=e,cwd=t,capture_output=True,timeout=4)
                except sp.TimeoutExpired: pass
if __name__=='__main__':
    guard()
    if HASH(PE)!=PIN or platform.machine()!='arm64': raise SystemExit('fixture or architecture mismatch')
    for p in ('loader/wine','server/wineserver','dlls/ntdll/ntdll.so'):
        if sp.check_output(['/usr/bin/lipo','-archs',str(B/p)],text=True).strip()!='arm64': raise SystemExit('not thin ARM64: '+p)
    smoke=next((RUNTIME/'armwine').glob('pe-*/smoke.exe'))
    all_ok=True
    for mode,guest in [('native',smoke),('missing',PE),('probe',PE),('first',PE),('step',PE)]:
        r=run(mode,guest)
        (HERE/f'{mode}.json').write_text(json.dumps(r,indent=2)+'\n')
        all_ok &= r['check_passed']
        print(mode,r['exit'],r['check_passed'],r['trace'][-4:],flush=True)
    raise SystemExit(0 if all_ok else 1)
