#!/bin/bash
# Rebuild the owned-fixture bridge and narrow GUI closure inside the private ARM Wine tree.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
st="$root/.runtime/ec-darwin-r1"
src="$st/wine-macos-arm64-0cc8848b607572cfeacf3e550ef696bd63a43955"
[[ -f "$st/stock-xtajit64.c" && -f "$st/build/Makefile" && -f "$root/.runtime/arm64ec-jit/profiles.inc" ]] || { echo 'Prepare the Darwin EC baseline first' >&2; exit 1; }
export PATH="$root/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin:$root/.runtime/build/bison/3.8.2/bin:$PATH"
export BISON_PKGDATADIR="$root/.runtime/build/bison/3.8.2/share/bison"
python3 cpu/arm64ec/make_xtajit.py "$st/stock-xtajit64.c" "$src/dlls/xtajit64/cpu.c" .runtime/arm64ec-jit/profiles.inc
make -C "$st/build" -j"${JOBS:-4}" dlls/xtajit64/aarch64-windows/xtajit64.dll dlls/winemac.drv/all programs/explorer/aarch64-windows/explorer.exe dlls/imm32/aarch64-windows/imm32.dll dlls/shlwapi/aarch64-windows/shlwapi.dll dlls/shcore/aarch64-windows/shcore.dll dlls/shell32/aarch64-windows/shell32.dll
python3 cpu/gui-fixture/build-gui-user32.py
cpu/gui-fixture/build-freetype.sh
python3 cpu/gui-fixture/build-gui-font.py
