#!/bin/bash
# Owned console fixture only. No installed games, normal Wine or prefixes affected.
set -euo pipefail
cd "$(dirname "$0")/.."; root="$PWD"
key=$(cat scripts/arm-pe.sh patches/wine11-arm-pe.patch | shasum -a 256 | cut -c1-16)
base="$root/.runtime/armwine/pe-$key"
out="$root/.runtime/gate2"
mods="$out/modules"
case "${1:-}" in
build)
  [[ -x "$base/build/loader/wine" ]] || bash scripts/arm-pe.sh
  cc="$root/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin/aarch64-w64-mingw32-clang"
  flags=(-ffixed-x28 -O2 -nostdlib -Wl,--subsystem,console,--section-alignment,65536,--file-alignment,65536)
  mkdir -p "$mods/aarch64-windows" "$mods/aarch64-unix" "$out/no-translator/aarch64-windows"
  if [[ ! -f "$root/.runtime/cpu/x64-standard.exe" ]]; then
    mkdir -p "$root/.runtime/cpu"
    xcc="$(command -v x86_64-w64-mingw32-gcc)" || {
      echo "x86_64-w64-mingw32-gcc is needed to reproduce the audited PE fixture" >&2; exit 1;
    }
    "$xcc" -O2 -nostdlib -Wl,--entry,entry,--subsystem,console,--no-insert-timestamp \
      cpu/x64-standard.c -lkernel32 -o "$root/.runtime/cpu/x64-standard.exe"
  fi
  expected=4eb49bce4c89a75aa25beadba3b15ba51e0f0cd218eb3b9758789d2dcdc36951
  actual="$(shasum -a 256 "$root/.runtime/cpu/x64-standard.exe")"
  if [[ "${actual%% *}" != "$expected" ]]; then
    echo "Frozen AMD64 fixture hash mismatch; original file not overwritten" >&2; exit 1
  fi
  "$cc" "${flags[@]}" -Wl,--entry,entry cpu/gate2/host.c -lkernel32 -o "$out/throttle-gate2-host.exe"
  "$cc" -shared "${flags[@]}" -Wl,--entry,enter cpu/postinit/module.c -o "$mods/aarch64-windows/throttlegate.dll"
  "$base/build/tools/winebuild/winebuild" --builtin "$mods/aarch64-windows/throttlegate.dll"
  clang++ -arch arm64 -std=c++17 -O2 -Wall -Wextra -dynamiclib cpu/translator.cpp cpu/gate2/loader.cpp -o "$mods/aarch64-unix/throttlegate.so"
  mkdir -p "$out/prefix/drive_c/windows/system32"; s="$out/prefix/drive_c/windows/system32"
  for d in ntdll kernelbase kernel32 apisetschema; do cp "$base/build/dlls/$d/aarch64-windows/$d.dll" "$s"; done
  cp "$mods/aarch64-windows/throttlegate.dll" "$s/"
  cp "$mods/aarch64-windows/throttlegate.dll" "$out/no-translator/aarch64-windows/"
  ;;
run|without-translator|stock-wine)
  unset WINELOADERNOEXEC WINELOADER WINEARCH WINESERVER WINEPRELOADRESERVE WINEDLLOVERRIDES
  export WINEDLLPATH="$mods" WINEPREFIX="$out/prefix" WINEDEBUG=-all
  export THROTTLE_GATE2_PE="${2:-$root/.runtime/cpu/x64-standard.exe}"
  if [[ "$1" == stock-wine ]]; then exec "$base/build/loader/wine" "$THROTTLE_GATE2_PE"; fi
  if [[ "$1" == without-translator ]]; then export WINEDLLPATH="$out/no-translator"; fi
  exec "$base/build/loader/wine" "$out/throttle-gate2-host.exe"
  ;;
*) echo "Usage: $0 {build|run|without-translator|stock-wine} [owned-fixture.exe]" >&2; exit 2;;
esac
