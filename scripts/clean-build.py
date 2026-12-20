"""Remove only Throttle's reproducible build intermediates and download archives."""
from pathlib import Path
import shutil
root=Path(__file__).resolve().parents[1]
runtime=root/'.runtime'
if runtime.is_symlink() or not (runtime/'Wine Stable.app').is_dir():
    raise SystemExit('Unexpected runtime location')
build=runtime/'build'
if build.is_symlink() or (runtime/'game').is_symlink():
    raise SystemExit('Unexpected symlink')
for folder,marker in [('compiler','wine-11.0/dlls/d3dcompiler_43/throttle-cache.h'),('SDL2-2.32.8','include/SDL.h'),('sdl2-win','CMakeCache.txt'),
                      ('SDL3-3.2.20','include/SDL3/SDL.h'),('sdl-win','CMakeCache.txt')]:
    p=build/folder
    if not p.is_symlink() and (p/marker).is_file():
        shutil.rmtree(p)
for name in ['build/SDL3-3.2.20.tar.gz','build/SDL2-2.32.8.tar.gz','build/wine.tar.xz',
             'game/game.zip','game/data.zip']:
    (runtime/name).unlink(missing_ok=True)
