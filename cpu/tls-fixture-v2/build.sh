#!/bin/sh
set -eu
cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -Os -fno-stack-protector -nostdlib -Wl,--entry,entry,--subsystem,console,--no-insert-timestamp,--image-base,"${TLS_IMAGE_BASE:-0x140000000}",--section-alignment,0x2000 -o tls-check.exe tls-check.c -lkernel32
