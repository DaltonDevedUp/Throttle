#!/bin/bash
# Native macOS Wine test runtime only. No installed games, standard Wine or desktop launcher affected.
set -euo pipefail
cd "$(dirname "$0")/.."; root="$PWD"
key=$(cat scripts/arm-pe.sh patches/wine11-arm-pe.patch | shasum -a 256 | cut -c1-16)
base="$root/.runtime/armwine/pe-$key"
out="$root/.runtime/postinit"
mods="$out/modules"
case "${1:-}" in
build)
  [[ -x "$base/build/loader/wine" ]] || bash scripts/arm-pe.sh
  [[ -s .runtime/cpu/fixtures.h ]] || bash cpu/fixtures.sh
  cc="$root/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin/aarch64-w64-mingw32-clang"
  flags=(-ffixed-x28 -O2 -nostdlib -Wl,--subsystem,console,--section-alignment,65536,--file-alignment,65536)
  mkdir -p "$mods/aarch64-windows" "$mods/aarch64-unix"
  "$cc" "${flags[@]}" -Wl,--entry,entry cpu/postinit/pe.c -lkernel32 -o "$out/throttle-postinit.exe"
  "$cc" -shared "${flags[@]}" -Wl,--entry,enter cpu/postinit/module.c -o "$mods/aarch64-windows/throttlepost.dll"
  "$base/build/tools/winebuild/winebuild" --builtin "$mods/aarch64-windows/throttlepost.dll"
  clang++ -arch arm64 -std=c++17 -O2 -dynamiclib -I.runtime/cpu cpu/translator.cpp cpu/postinit/module.cpp -o "$mods/aarch64-unix/throttlepost.so"
  # Wine locates this named builtin via a system32 placeholder inside our private fixture prefix.
  mkdir -p "$out/prefix/drive_c/windows/system32"; s="$out/prefix/drive_c/windows/system32"
  for d in ntdll kernelbase kernel32 apisetschema; do cp "$base/build/dlls/$d/aarch64-windows/$d.dll" "$s"; done
  cp "$mods/aarch64-windows/throttlepost.dll" "$s/"
  mkdir -p "$out/no-translator/aarch64-windows"
  cp "$mods/aarch64-windows/throttlepost.dll" "$out/no-translator/aarch64-windows/"
  ;;
run|without-module|without-translator)
  unset WINELOADERNOEXEC WINELOADER WINEARCH WINESERVER WINEPRELOADRESERVE WINEDLLOVERRIDES
  export WINEDLLPATH="$mods" WINEPREFIX="$out/prefix" WINEDEBUG=-all
  if [[ "$1" == without-module ]]; then export WINEDLLOVERRIDES="throttlepost="; fi
  if [[ "$1" == without-translator ]]; then export WINEDLLPATH="$out/no-translator"; fi
  exec "$base/build/loader/wine" "$out/throttle-postinit.exe"
  ;;
*) echo "Usage: $0 {build|run|without-module|without-translator}" >&2; exit 2;;
esac
