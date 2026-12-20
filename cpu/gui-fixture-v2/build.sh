#!/bin/sh
set -eu
cd "$(dirname "$0")"
"${CC:-x86_64-w64-mingw32-gcc}" -Os -nostdlib -Wl,--entry,entry,--subsystem,windows,--no-insert-timestamp -s palette.c -o palette.exe -luser32 -lkernel32
