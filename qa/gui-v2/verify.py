"""Run only two immutable Throttle-owned GUI fixtures on isolated APFS clones."""
import argparse, ctypes, hashlib, json, os, re, shutil, struct, subprocess, sys, tempfile, time
from pathlib import Path
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
BUILD=ROOT/'.runtime/ec-darwin-r1/build'
PREFIX_ROOT=ROOT/'.runtime/vscode-win-test'
REFERENCE_HASH='e7aa3eda01557740112608a3eb2990182ac7d888cae90d870b45520829e239aa'
def scratch(path,h):
    require(re.fullmatch('[0-9a-f]{64}',h),'expected SHA256')
    if path is None:
        path=next((p for p in BUILD.parent.glob('gui-v2-xtajit-*/xtajit64.dll') if digest(p)==h),None)
    require(path is not None,'no matching scratch bridge; specify --dll and --dll-sha256')
    path=Path(path).resolve()
    require(path.parent.parent==BUILD.parent and path.parent.name.startswith('gui-v2-xtajit-') and path.name=='xtajit64.dll' and digest(path)==h,'unapproved scratch DLL location/hash')
    return path
def prefix(path):
    if path is None: path=Path((PREFIX_ROOT/'latest-independent.path').read_text().strip())/'prefix'
    path=Path(path).resolve()
    require(path.parent.parent==PREFIX_ROOT and path.parent.name.startswith('verification.') and path.name=='prefix' and (path/'system.reg').is_file() and (path/'drive_c/windows/system32').is_dir(),'expected initialized verification prefix within owned staging tree')
    return path
CASES={
 'palette':('gui-fixture-v2/palette.exe','b951c44e087904fb38fde37003c83de28692f00b8e530c889d4a821fabaad24f','ThrottlePaletteOutput.txt',b'palette:'+b'blue','Throttle | palette test'),
 'editor':('gui-fixture/editor.exe','bd00996d221f5d65a94c73bd1d5e728f9546ac31b291738218d4c3f9f55c52f5','ThrottleGuiFixtureOutput.txt',b'Throttle editor ready','Throttle | editor smoke test')
}
def require(test,msg):
    if not test: raise RuntimeError(msg)
def disk(p):
    require(shutil.disk_usage(p).free>=4*1024**3,'4 GiB reserve required')
def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def checkpe(p,h):
    b=p.read_bytes(); require(hashlib.sha256(b).hexdigest()==h,'fixture hash changed')
    pe=struct.unpack_from('<I',b,60)[0]
    require(b[pe:pe+6]==b'PE\0\0\x64\x86' and struct.unpack_from('<H',b,pe+24)[0]==0x20b,'not AMD64 PE32+')
    return struct.unpack_from('<I',b,pe+40)[0]
def native(proc,name):
    lib=ctypes.CDLL(None); mib=(ctypes.c_int*12)(); size=ctypes.c_size_t(12)
    if lib.sysctlnametomib(b'sysctl.proc_cputype',mib,ctypes.byref(size)) or size.value>=12: return
    pid=proc.pid; mib[size.value]=pid
    while proc.poll() is None:
        row=subprocess.run(['/bin/ps','-p',str(pid),'-o','ppid=,comm='],capture_output=True,text=True).stdout.strip().split(None,1)
        cpu=ctypes.c_int(); n=ctypes.c_size_t(ctypes.sizeof(cpu))
        if len(row)==2 and row[0]==str(os.getpid()) and Path(row[1]).name.lower()==name and lib.sysctl(mib,size.value+1,ctypes.byref(cpu),ctypes.byref(n),None,0)==0 and cpu.value==0x0100000c:
            return dict(pid=pid,parent=os.getpid(),process=Path(row[1]).name,cpu_type=hex(cpu.value),method='ps + sysctl.proc_cputype')
        if time.monotonic()>native.deadline: break
        time.sleep(.015)
def clone(a,b): subprocess.run(['/bin/cp','-cR',a,b],check=True)
def test(case,mode,d,dll,template):
    rel,h,out,expected,title=CASES[case]; exe=ROOT/'cpu'/rel; entry=checkpe(exe,h)
    disk(d); build=BUILD
    build=d/'build'; clone(BUILD,build)
    if mode=='stock':
        dll=BUILD.parent/'stock-xtajit64.dll'
        require(digest(dll)=='c152314f03047cd2ba332d971f588ddd1d8ce97eb0f55cac6a0bdaff80a7d747','stock DLL hash mismatch')
    target=build/'dlls/xtajit64/aarch64-windows/xtajit64.dll'
    require(target.resolve().is_relative_to(build.resolve()),'clone link escaped'); shutil.copyfile(dll,target)
    if mode=='no-sidecar': (build/'dlls/xtajit64/xtajit64.so').unlink()
    for src in BUILD.parent.glob('wine-macos-arm64-*'):
        if src.is_dir(): (d/src.name).symlink_to(src)
    p=d/'prefix'; clone(template,p); sy=p/'drive_c/windows/system32'
    def install(src,dest):
        require(dest.resolve().is_relative_to(p.resolve()),'prefix destination escaped clone'); shutil.copyfile(src,dest)
    for rel,name in [('dlls/xtajit64/aarch64-windows/xtajit64.dll','xtajit64.dll'),('programs/explorer/aarch64-windows/explorer.exe','explorer.exe'),('dlls/winemac.drv/aarch64-windows/winemac.drv','winemac.drv')]:
        install(build/rel,sy/name)
    for name in ('imm32','shcore','ole32','oleaut32','comctl32','shlwapi','shell32'):
        src=build/'dlls'/name/'aarch64-windows'/(name+'.dll')
        if src.is_file() and not (sy/src.name).exists(): install(src,sy/src.name)
    install(BUILD.parent/'private/gui-eager/user32.dll',sy/'user32.dll')
    fonts=sy.parent/'Fonts'; fonts.mkdir(exist_ok=True)
    for src in next(BUILD.parent.glob('wine-macos-arm64-*/fonts')).glob('*.ttf'): install(src,fonts/src.name)
    dst=p/'drive_c'/out; require(not os.path.lexists(dst),'output already exists')
    loader=build/'loader/wine'
    require(subprocess.check_output(['/usr/bin/lipo','-archs',loader],text=True).strip()=='arm64','unexpected loader')
    env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
    env.update(WINEPREFIX=str(p),WINEDEBUG='-all,err+all,+loaddll,+macdrv',WINEDLLOVERRIDES='user32=n,b')
    if mode!='off': env['WINEARM64ECEMU']='1'
    disk(d); require(checkpe(exe,h)==entry,'fixture changed during prefix setup'); obs=None; rc=None
    with tempfile.TemporaryFile() as stderr:
        proc=subprocess.Popen([loader,exe],env=env,stdout=subprocess.DEVNULL,stderr=stderr)
        try:
            native.deadline=time.monotonic()+8
            obs=native(proc,exe.name)
            try: rc=proc.wait(timeout=15)
            except subprocess.TimeoutExpired: pass
        finally:
            if proc.poll() is None: proc.kill(); proc.wait()
            for flag in ('-k','-w'):
                subprocess.run([build/'server/wineserver',flag],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=10)
        stderr.seek(0); lines=stderr.read().decode(errors='replace').splitlines()
    data=dst.read_bytes() if dst.is_file() else None
    dispatch=[int(a,16)-int(b,16) for l in lines for a,b in re.findall(r'Throttle ExitToX64 x9=([0-9a-fA-F]+).*?primary=([0-9a-fA-F]+)',l)]
    paint=any('WM_PAINT' in l and 'Throttle' in l for l in lines)
    window=any('macdrv_SetWindowText' in l and title in l for l in lines)
    exits=any(re.search(r'ExitProcess\(0\).*paints=[1-9]\d*',l) for l in lines)
    passed=bool(obs and entry in dispatch and paint and window and exits and rc==0 and data==expected)
    if mode=='off': passed=bool(rc==53 and not dispatch and data is None and not (paint or exits or window))
    if mode=='stock': passed=bool(obs and rc==1 and not dispatch and data is None and not (paint or exits or window))
    return dict(case=case,mode=mode,passed=passed,exit=rc,native_child=obs,fixture_sha256=h,pe_machine='AMD64',entry_rva=entry,dispatch_rvas=dispatch,macdrv_title=window,paint=paint,exit_trace=exits,expected=expected.hex(),output=data.hex() if data is not None else None,prefix_fresh=True,xtajit_sha256=digest(sy/'xtajit64.dll'),sidecar_sha256=digest(build/'dlls/xtajit64/xtajit64.so') if mode!='no-sidecar' else None,events=[l for l in lines if 'Throttle' in l or '0xc0000135' in l][-25:])
if __name__=='__main__':
    ap=argparse.ArgumentParser(); ap.add_argument('case',choices=CASES); ap.add_argument('mode',choices=['positive','off','no-sidecar','stock']); ap.add_argument('--dll',type=Path); ap.add_argument('--dll-sha256',default=REFERENCE_HASH); ap.add_argument('--prefix',type=Path); a=ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='throttle-gui-v2-') as t: result=test(a.case,a.mode,Path(t),scratch(a.dll,a.dll_sha256),prefix(a.prefix))
    print(json.dumps(result,indent=2)); sys.exit(0 if result['passed'] else 1)
