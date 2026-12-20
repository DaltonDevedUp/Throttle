#!/usr/bin/env python3
"""Build only the isolated native ARM64/i386 Wine gate. No downloads or install."""
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time

root = Path(__file__).resolve().parents[2]
cache = root / '.runtime'
stage = cache / 'owned-wow32-r1'
build = stage / 'build'
src = cache / 'ec-darwin-r1/wine-macos-arm64-0cc8848b607572cfeacf3e550ef696bd63a43955'
sdk = cache / 'armwine/llvm-mingw-20261215-ucrt-macos-universal/bin'
bison = cache / 'build/bison/3.8.2'
env = {k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
env.update(PATH=f"{sdk}:{bison}/bin:{env['PATH']}", BISON_PKGDATADIR=str(bison/'share/bison'),
           CC='/usr/bin/clang', CFLAGS='-O1 -g0', OBJCFLAGS='-O1 -g0', ac_cv_func_pipe2='no')

def guard():
    if shutil.disk_usage(root).free < 4600000 * 1024:
        raise RuntimeError("Stopping early to preserve 4 GiB free.")

def run(args, name):
    guard()
    with (stage / name).open('wb') as out:
        p = subprocess.Popen(args,cwd=build,env=env,stdout=out,stderr=subprocess.STDOUT,start_new_session=True)
        try:
            while p.poll() is None:
                time.sleep(.5)
                guard()
            if p.returncode: raise SystemExit(f"Failed; see {out.name}")
        finally:
            if p.poll() is None:
                os.killpg(p.pid,signal.SIGTERM)
                p.wait()

def main():
    if os.uname().sysname!='Darwin' or os.uname().machine!='arm64':
        raise SystemExit("Needs native ARM64 Darwin")
    for f in [src/'configure',sdk/'i686-w64-mingw32-clang',bison/'bin/bison']:
        if not f.is_file(): raise SystemExit(f"Missing cached dependency: {f}")
    if 'WINEWOW64EMU' not in (src/'server/registry.c').read_text(): raise SystemExit("Missing Darwin WoW64 overlay")
    guard()
    build.mkdir(exist_ok=True,parents=True)
    if not (build/'Makefile').is_file():
        run([src/'configure','--enable-win64','--enable-archs=aarch64,i386','--disable-tests',
             '--without-x','--without-freetype','--without-vulkan'],'configure.log')
    # Keep the checked-out Wine source untouched; substitute one build input.
    # Only the exact canonical PE32 mapping in the Darwin guest window is
    # equivalent to the preferred guest address. Real relocations stay errors.
    source = src/'server/mapping.c'
    staged = stage/'mapping.c'
    old = "        if (view->base != (mapping->image.map_addr ? mapping->image.map_addr : mapping->image.base) + req->offset)"
    new = """        const client_ptr_t expected = (mapping->image.map_addr ? mapping->image.map_addr : mapping->image.base) + req->offset;
        if (view->base != expected
#if defined(__APPLE__) && defined(__aarch64__)
            && !(req->machine == IMAGE_FILE_MACHINE_I386 && mapping->image.machine == IMAGE_FILE_MACHINE_I386 &&
                 expected <= 0xffffffffu && view->base == 0x10000000000ull + expected)
#endif
           )"""
    content = source.read_text()
    if content.count(old)!=1: raise SystemExit('Unexpected pinned mapping comparison')
    patched = content.replace(old,new)
    if not staged.exists() or staged.read_text()!=patched: staged.write_text(patched)
    mk = build/'Makefile'
    text = mk.read_text()
    if str(source) in text: mk.write_text(text.replace(str(source),str(staged)))
    elif str(staged) not in text: raise SystemExit("Cannot confirm mapping.c build path")
    targets=['loader/wine','server/wineserver','dlls/ntdll/ntdll.so','nls/all','dlls/win32u/win32u.so']
    for arch,modules in [('aarch64','ntdll kernel32 kernelbase apisetschema wow64 wow64win win32u'),
                         ('i386','ntdll kernel32 kernelbase')]:
        targets.extend(f'dlls/{m}/{arch}-windows/{m}.dll' for m in modules.split())
    run(['make','-j6',*targets],'rebuild.log')

if __name__=='__main__': main()
