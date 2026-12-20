#!/bin/sh
set -eu
r=$(CDPATH='' cd -- "$(dirname "$0")/../.." && pwd)
sdk="$r/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin"
out="$r/.runtime/owned-wow32-probe/continue"
[ "$(df -kP "$r" | tail -1 | awk '{print $4}')" -gt 4196352 ] || { echo '4 GiB reserve'; exit 1; }
case "${THROTTLE_STARTUP_BUDGET:-4096}" in 4096|16384) budget="${THROTTLE_STARTUP_BUDGET:-4096}";; *) exit 2;; esac
case "${1-}" in
    '') set -- ;;
    --heap-service)
        set -- -DSTARTUP_ALLOW_HEAP_SERVICE "$r/.runtime/owned-wow32-r1/build/dlls/wow64/aarch64-windows/libwow64.a" ;;
    *) echo "usage: $0 [--heap-service]" >&2; exit 2 ;;
esac
mkdir -p "$out"
"$sdk/aarch64-w64-mingw32-clang" -DSTARTUP_BUDGET="$budget" -Wall -Os -ffreestanding -nostdlib -shared -Wl,--entry,loader_entry,--image-base,0x34000000,--no-insert-timestamp "$r/cpu/i386-startup/continue.c" "$r/cpu/i386-core/i386.c" "$@" -lntdll -o "$out/xtajit.dll"
