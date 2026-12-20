"""Independent, fail-closed gate for Throttle's owned Windows editor only."""
import ctypes,hashlib,json,os,shutil,re,subprocess,sys,tempfile,time
from pathlib import Path
root=Path(__file__).resolve().parents[2]
stage=root/'.runtime/ec-darwin-r1/build'
exe=root/'cpu/gui-fixture/editor.exe'
assert hashlib.sha256(exe.read_bytes()).hexdigest()=='bd00996d221f5d65a94c73bd1d5e728f9546ac31b291738218d4c3f9f55c52f5'
control=(sys.argv[1:]==['--arm-control'])
if control:
    exe=Path(__file__).parent.resolve()/'editor-native-control.exe'
    assert hashlib.sha256(exe.read_bytes()).hexdigest()=='eebdfc6828de7ff42ffb1c38e68f18c016eaebee85066f35b6f9ca548b873241'
elif sys.argv[1:]: raise SystemExit('Only optional flag: --arm-control')
loader=stage/'loader/wine'
assert subprocess.check_output(['/usr/bin/lipo','-archs',loader],text=True).strip()=='arm64'
expected=b'Throttle editor ready'
with tempfile.TemporaryDirectory(prefix='throttle-gui-native-') as d:
    assert shutil.disk_usage(d).free>=4*1024**3, '4 GiB free space required'
    p=Path(d)/'prefix'
    src=root/'.runtime/vscode-win-test/verification.Jy81KO/prefix'
    subprocess.run(['/bin/cp','-cR',src,p],check=True)
    sy=p/'drive_c/windows/system32'
    new_dll=stage/'dlls/xtajit64/aarch64-windows/xtajit64.dll'
    shutil.copyfile(new_dll,sy/'xtajit64.dll')
    explorer=stage/'programs/explorer/aarch64-windows/explorer.exe'
    driver=stage/'dlls/winemac.drv/aarch64-windows/winemac.drv'
    if explorer.is_file(): shutil.copyfile(explorer,sy/'explorer.exe')
    if driver.is_file(): shutil.copyfile(driver,sy/'winemac.drv')
    for name in ('imm32','shcore','ole32','oleaut32','comctl32','shlwapi','shell32'):
        target=stage/'dlls'/name/'aarch64-windows'/(name+'.dll')
        if target.is_file() and not (sy/(name+'.dll')).exists():
            shutil.copyfile(target,sy/(name+'.dll'))
    eager_user=stage.parent/'private/gui-eager/user32.dll'
    if eager_user.is_file(): shutil.copyfile(eager_user,sy/'user32.dll')

    source_fonts=next(stage.parent.glob('wine-macos-arm64-*/fonts'))
    fonts=sy.parent/'Fonts'; fonts.mkdir(exist_ok=True)
    for ttf in source_fonts.glob('*.ttf'):
        shutil.copyfile(ttf,fonts/ttf.name)
    gui_runtime={str(f.name):hashlib.sha256(f.read_bytes()).hexdigest() for f in [sy/'user32.dll',sy/'explorer.exe',stage/'dlls/win32u/win32u.so'] if f.is_file()}
    used_dll_sha=hashlib.sha256((sy/'xtajit64.dll').read_bytes()).hexdigest()
    output=p/'drive_c/ThrottleGuiFixtureOutput.txt'
    assert not output.exists()
    assert shutil.disk_usage(d).free>=4*1024**3, '4 GiB reserve required before launch'
    env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
    env.update(WINEPREFIX=str(p),WINEDEBUG='-all,err+all,+loaddll,+explorer,+winstation,+macdrv,+module,+seh',WINEARM64ECEMU='1',WINEDLLOVERRIDES='user32=n,b')
    with tempfile.TemporaryFile() as err:
        proc=subprocess.Popen([loader,exe],env=env,stdout=subprocess.DEVNULL,stderr=err)
        native=None
        end=time.monotonic()+15
        while proc.poll() is None and time.monotonic()<end:
            row=subprocess.run(['/bin/ps','-p',str(proc.pid),'-o','ppid=,comm='],capture_output=True,text=True).stdout.strip().split(None,1)
            if len(row)==2 and row[0]==str(os.getpid()) and Path(row[1]).name.lower()==exe.name.lower():
                # Apple's sysctl.proc_cputype takes the observed process ID appended to its MIB.
                lib=ctypes.CDLL(None); mib=(ctypes.c_int*12)(); size=ctypes.c_size_t(12)
                if lib.sysctlnametomib(b'sysctl.proc_cputype',mib,ctypes.byref(size))==0 and size.value<12:
                    mib[size.value]=proc.pid; cpu=ctypes.c_int(); n=ctypes.c_size_t(ctypes.sizeof(cpu))
                    if lib.sysctl(mib,size.value+1,ctypes.byref(cpu),ctypes.byref(n),None,0)==0 and cpu.value==0x0100000c:
                        native={'pid':proc.pid,'parent':os.getpid(),'arch':'arm64','method':'macOS sysctl.proc_cputype on named direct child','cputype':hex(cpu.value)}; break
            time.sleep(.02)
        try: rc=proc.wait(timeout=18)
        except subprocess.TimeoutExpired: proc.kill(); proc.wait(); rc=None
        err.seek(0); log=err.read().decode(errors='replace')
    (Path(__file__).parent/('arm-last.stderr.log' if control else 'latest.stderr.log')).write_text(log)
    subprocess.run([stage/'server/wineserver','-k'],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=10)
    subprocess.run([stage/'server/wineserver','-w'],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=10)
    content=output.read_bytes() if output.is_file() else None
    events=[s for s in log.splitlines() if 'Throttle' in s or ':err:' in s or 'not found' in s or 'unimplemented' in s]
    entered=bool(re.search(r'Throttle ExitToX64 x9=(?:0x)?0*14000124b\b',log,re.I))
    real_gui=bool(re.search(r'Throttle GUI real ExitProcess\(0\), native calls=[1-9]\d* paints=[1-9]\d*',log))
    ok=bool(native and (control or (entered and real_gui)) and rc==0 and content==expected)
    print(json.dumps(dict(arm64_control=control,native_child=native,gui_runtime=gui_runtime,xtajit_sha256=used_dll_sha,loader_arch='arm64',fixture_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),pid=proc.pid,exit=rc,entered_guest_entry=entered,observed_gui_success=real_gui,output=None if content is None else content.hex(),passed=ok,events=events[-25:]),indent=2))
    sys.exit(0 if ok else 1)
