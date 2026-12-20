#!/usr/bin/env python3
"""Build only statically imported Wine DLLs for an isolated Windows Code.exe.
This does not establish execution, graphics, delay-load or x64 translation support.
"""
import argparse, os, pathlib, re, shutil, signal, subprocess, time
P = pathlib.Path
root = P(__file__).resolve().parents[1]
base = root / '.runtime/ec-darwin-r1'
build = base / 'build'
sdk = root / '.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin'
bison = root / '.runtime/build/bison/3.8.2'
exe = root / '.runtime/vscode-win-test/app/Code.exe'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', action='store_true', help='incrementally build missing PE libraries')
a = parser.parse_args()
env = dict(os.environ, PATH=f"{sdk}:{bison}/bin:{os.environ['PATH']}", BISON_PKGDATADIR=str(bison/'share/bison'))
def inventory():
    queue = [exe]; visited = set(); needed = set(); other = set()
    while queue:
        f = queue.pop()
        if f in visited: continue
        visited.add(f)
        report = subprocess.check_output([sdk/'llvm-readobj','--coff-imports',f], text=True)
        for dll in re.findall(r'^Import \{\n  Name: ([^\n]+)', report, re.M):
            name = dll.lower()
            if not re.fullmatch(r'[a-z0-9_.-]+\.dll',name): raise ValueError(name)
            if name.startswith(('api-ms-', 'ext-ms-')): continue # API contracts aren't separate PE DLL targets
            n = name[:-4]
            local = exe.parent/name
            module = build/'dlls'/n/'aarch64-windows'/name
            if local.is_file(): queue.append(local)
            elif module.is_file(): queue.append(module)
            elif module.parent.parent.is_dir(): needed.add(module.relative_to(build))
            else: other.add(name)
    return visited, needed, other
for wave in range(10):
    visiting, needed, other = inventory()
    print(f'Eager non-API-set PE imports: {len(visiting)} resolved; missing:', *sorted(map(str,needed)), 'unmapped:', *sorted(other), flush=True)
    if not needed or not a.build: raise SystemExit(int(bool(needed or other)))
    if shutil.disk_usage(build).free < int(4.6*2**30): raise SystemExit('disk reserve; no build launched')
    with (base/f'vscode-closure-auto-{wave}.log').open('a') as log:
        process = subprocess.Popen(['make','-j4',*sorted(map(str,needed))], env=env, cwd=build, stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        while process.poll() is None:
            if shutil.disk_usage(build).free < int(4.4*2**30):
                os.killpg(process.pid,signal.SIGTERM); process.wait(); raise SystemExit('disk reserve')
            time.sleep(1)
        if process.returncode: raise SystemExit(f'make failed ({log.name})')
raise SystemExit('depth bound')
