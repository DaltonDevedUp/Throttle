#!/bin/sh
set -eu
cd "$(dirname "$0")"
# Strip symbols, omit timestamps; deterministic for the same toolchain.
i686-w64-mingw32-gcc -nostdlib -s -Wl,--entry,_throttle_entry,--subsystem,console,--image-base,0x400000,--no-insert-timestamp -o ThrottleExit73.exe exit73.S -lntdll
