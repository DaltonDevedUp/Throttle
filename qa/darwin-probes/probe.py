"""Developer-only direct launch against this private build. Does not install anything."""
from pathlib import Path
import os,sys,struct,subprocess,hashlib,shutil
d=Path(__file__).resolve().parent
b=d/'build'
fixture=d.parent/'cpu/x64-standard.exe'
assert hashlib.sha256(fixture.read_bytes()).hexdigest()=='4eb49bce4c89a75aa25beadba3b15ba51e0f0cd218eb3b9758789d2dcdc36951'
for mode in ('off','on'):
    prefix=d/f'probe-{mode}'
    system=prefix/'drive_c/windows/system32'
    system.mkdir(parents=True,exist_ok=True)
    dos=prefix/'dosdevices'
    dos.mkdir(exist_ok=True)
    for name,dst in [('c:','../drive_c'),('z:','/')]:
        if not (dos/name).exists(): (dos/name).symlink_to(dst)
    for name in ['ntdll','kernel32','kernelbase','apisetschema','xtajit64']:
        candidates=list((b/'dlls'/name).glob('*/'+name+'.dll'))
        if not candidates: raise FileNotFoundError(name)
        shutil.copyfile(candidates[0], system/(name+'.dll'))
    e={k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
    e.update(WINEPREFIX=str(prefix),WINEDEBUG='-all,err+all,+loaddll')
    if mode=='on': e.update(WINEARM64ECEMU='1')
    with (d/f'{mode}.stderr').open('wb') as log:
        try:
            p=subprocess.run([b/'loader/wine',fixture],env=e,stdout=subprocess.PIPE,stderr=log,input=struct.pack('<Q',42),timeout=20)
            print(mode,p.returncode,p.stdout.hex(),flush=True)
        except subprocess.TimeoutExpired: print(mode,'timeout',flush=True)
