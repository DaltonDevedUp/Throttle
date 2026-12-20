#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
o="$PWD/.runtime/arm64ec-jit"; mkdir -p "$o"
python3 cpu/arm64ec/profiles.py "$o/profiles.inc"
python3 cpu/arm64ec/live_vm.py "$o/ec-vm.cpp"
clang++ -std=c++17 -arch arm64 -O2 -Icpu/arm64ec -I"$o" -dynamiclib "$o/ec-vm.cpp" cpu/translator.cpp -o "$o/xtajit64.so"
for k in normal short badcode badrip badiat; do python3 cpu/arm64ec/probe_vm.py "$k"; done
python3 cpu/arm64ec/probe_tls_vm.py
clang++ -std=c++17 -arch arm64 -Icpu cpu/translator.cpp cpu/arm64ec/emit.cpp -o "$o/emit"
"$o/emit" > "$o/block.inc"
cc=(.runtime/armwine/llvm-mingw*/bin/aarch64-w64-mingw32-clang)
"${cc[0]}" -O2 -ffixed-x28 -I"$o" -nostdlib -Wl,--entry,entry,--subsystem,console,--section-alignment,65536,--file-alignment,65536 cpu/arm64ec/native-smoke.c -lkernel32 -o "$o/native-smoke.exe"
if [[ "${1:-}" == native-smoke ]]; then
 b=(.runtime/armwine/pe-*)
 WINEDEBUG=-all WINEPREFIX="$PWD/.runtime/gate2/prefix" "${b[0]}/build/loader/wine" "$o/native-smoke.exe"
fi
