#!/bin/sh
set -eu
root=$(CDPATH='' cd -- "$(dirname "$0")/../.." && pwd)
sdk="$root/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin"
out="$root/.runtime/owned-wow32-probe"
mkdir -p "$out"
[ "$(df -kP "$out" | tail -1 | awk '{print $4}')" -gt 4196352 ] || { echo '4 GiB reserve'; exit 1; }
"$sdk/aarch64-w64-mingw32-clang" -Wall -Os -nostdlib -shared -Wl,--entry,loader_entry,--no-insert-timestamp "$root/cpu/i386-discovery/xtajit.c" -lntdll -o "$out/xtajit.dll"
"$sdk/llvm-readobj" --file-headers --coff-imports --coff-exports "$out/xtajit.dll" >"$out/pe.txt"
mkdir -p "$out/first"
"$sdk/aarch64-w64-mingw32-clang" -Wall -Os -nostdlib -shared -Wl,--entry,loader_entry,--image-base,0x34000000,--no-insert-timestamp "$root/cpu/i386-discovery/first-simulation.c" -lntdll -o "$out/first/xtajit.dll"
"$sdk/llvm-readobj" --file-headers --coff-imports --coff-exports "$out/first/xtajit.dll" >"$out/first/pe.txt"
mkdir -p "$out/step"
"$sdk/aarch64-w64-mingw32-clang" -DLOADER_STEP -Wall -Os -nostdlib -shared -Wl,--entry,loader_entry,--image-base,0x34000000,--no-insert-timestamp "$root/cpu/i386-discovery/first-simulation.c" "$root/cpu/i386-core/i386.c" -lntdll -o "$out/step/xtajit.dll"
"$sdk/llvm-readobj" --file-headers --coff-imports --coff-exports "$out/step/xtajit.dll" >"$out/step/pe.txt"
