#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=.runtime/imageview; mkdir -p "$d"
clang -target x86_64-pc-windows-msvc -Oz -ffreestanding -fno-asynchronous-unwind-tables -falign-functions=1 -c cpu/imageview/fixture.c -o "$d/image.obj"
x86_64-w64-mingw32-ld -s -e entry --subsystem console "$d/image.obj" -o "$d/image.exe"
python3 - "$d" <<'PY'
import struct,sys,pathlib
p=pathlib.Path(sys.argv[1]); s=(p/'image.exe').read_bytes()
pe=struct.unpack_from('<I',s,60)[0]; assert s[pe:pe+4]==b'PE\0\0'
machine,n=struct.unpack_from('<HH',s,pe+4); assert machine==0x8664
opt=pe+24; entry=struct.unpack_from('<I',s,opt+16)[0]; sec=opt+struct.unpack_from('<H',s,pe+20)[0]
records={}
for i in range(n):
 h=sec+i*40; name=s[h:h+8].rstrip(b'\0')
 length,rva,_,raw=struct.unpack_from('<IIII',s,h+8)
 flags=struct.unpack_from('<I',s,h+36)[0]; assert raw+length<=len(s)
 if name in (b'.text',b'.rdata'):
  records[name]=(rva,s[raw:raw+length],flags)
crva,code,cf=records[b'.text']; drva,data,df=records[b'.rdata']
assert cf & 0x20000000 and df & 0x40000000 and not df & 0xa0000000
# Remove complete linker padding only; leave linked instructions unchanged.
for nop in (b'\x0f\x1f\x00',b'\x66\x90',b'\x90'):
 if code.endswith(b'\xc3'+nop): code=code[:-len(nop)]; break
assert code.endswith(b'\xc3') and 0<=entry-crva<len(code)
(p/'code.bin').write_bytes(code); (p/'data.bin').write_bytes(data)
(p/'args').write_text(f'{entry-crva} {crva} {drva}')
PY
clang++ -arch arm64 -O2 -std=c++17 -Wall -Wextra -Werror cpu/imageview/check.cpp cpu/translator.cpp -o "$d/check"
"$d/check" "$d/code.bin" "$d/data.bin" $(cat "$d/args")
