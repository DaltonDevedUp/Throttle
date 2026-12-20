#!/bin/bash
# Apply the owned-fixture backend only within the disposable Darwin Wine build.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
stage="$root/.runtime/ec-darwin-r1"
src="$stage/wine-macos-arm64-0cc8848b607572cfeacf3e550ef696bd63a43955"
[[ -s "$src/dlls/xtajit64/cpu.c" ]] || scripts/darwin-ec-bootstrap.sh
[[ -s "$stage/stock-xtajit64.c" ]] || cp "$src/dlls/xtajit64/cpu.c" "$stage/stock-xtajit64.c"
out="$root/.runtime/arm64ec-jit"
[[ -s "$out/xtajit64.so" ]] || { echo 'Build owned cpu/arm64ec/build-components.sh backend first' >&2; exit 1; }
python3 cpu/arm64ec/make_xtajit.py "$stage/stock-xtajit64.c" "$src/dlls/xtajit64/cpu.c" "$out/profiles.inc"
mkdir -p "$stage/private/aarch64-unix" "$stage/build/dlls/xtajit64"
cp "$out/xtajit64.so" "$stage/private/aarch64-unix/"
cp "$out/xtajit64.so" "$stage/build/dlls/xtajit64/"
scripts/darwin-ec-bootstrap.sh
