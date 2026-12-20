#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=.runtime/interop2
mkdir -p "$d"
for f in entry callee; do
 clang -target x86_64-pc-windows-msvc -Oz -fno-optimize-sibling-calls -ffreestanding -fno-asynchronous-unwind-tables -falign-functions=1 -c "cpu/interop2/$f.c" -o "$d/$f.obj"
done
x86_64-w64-mingw32-ld -s -e entry --subsystem console "$d/entry.obj" "$d/callee.obj" -o "$d/second.exe"
python3 - "$d" <<'PY'
import struct,sys,pathlib
p=pathlib.Path(sys.argv[1]); s=(p/'second.exe').read_bytes()
pe=struct.unpack_from('<I',s,60)[0]; assert s[pe:pe+4]==b'PE\0\0'; machine,n=struct.unpack_from('<HH',s,pe+4); assert machine==0x8664
opt=pe+24; entry=struct.unpack_from('<I',s,opt+16)[0]; sec=opt+struct.unpack_from('<H',s,pe+20)[0]
for i in range(n):
 h=sec+i*40
 if s[h:h+8].rstrip(b'\0')!=b'.text':continue
 length,rva,_,raw=struct.unpack_from('<IIII',s,h+8); body=s[raw:raw+length]
 # GNU PE linker aligns .text to four bytes. Recognize complete alignment NOP only.
 if body.endswith(b'\xc3\x66\x90'):body=body[:-2]
 assert body.endswith(b'\xc3') and rva<=entry<rva+len(body)
 (p/'code.bin').write_bytes(body);(p/'entry-offset').write_text(str(entry-rva));break
else: raise SystemExit('missing .text')
PY
clang++ -arch arm64 -O2 -std=c++17 cpu/interop2/check.cpp cpu/translator.cpp -o "$d/check"
"$d/check" "$d/code.bin" "$(cat "$d/entry-offset")"
