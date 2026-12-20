#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/file-add7.o"; rmdir "$tmp"' EXIT
i686-w64-mingw32-as -o "$tmp/file-add7.o" file-add7.S
i686-w64-mingw32-ld --no-insert-timestamp --disable-reloc-section --disable-dynamicbase --image-base 0x400000 --subsystem console -s -e _start -o file-add7.exe "$tmp/file-add7.o" "$(i686-w64-mingw32-gcc -print-file-name=libkernel32.a)"
i686-w64-mingw32-gcc -Os -march=i386 -ffreestanding -fno-asynchronous-unwind-tables -fno-ident -fomit-frame-pointer -mpreferred-stack-boundary=2 -fno-stack-protector -nostdlib -s -Wl,--no-insert-timestamp,--disable-reloc-section,--disable-dynamicbase,--image-base,0x400000,--subsystem,console,-e,_start -o file-add7-c.exe file-add7-c.c -lkernel32
