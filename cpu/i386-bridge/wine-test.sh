#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
guard() { [[ $(df -Pk "$root" | awk 'NR==2{print $4}') -ge 4194304 ]]; }
guard || { echo "Needs at least 4 GiB free" >&2; exit 77; }
cc=(.runtime/armwine/llvm-mingw*/bin/aarch64-w64-mingw32-clang)
wine=(.runtime/armwine/pe-*/build/loader/wine)
[[ ${#cc[@]} == 1 && -x ${cc[0]} && ${#wine[@]} == 1 && -x ${wine[0]} ]]
loader_arch=$(/usr/bin/lipo -archs "${wine[0]}")
[[ "$loader_arch" == arm64 ]]
echo "Wine loader arch=$loader_arch"
server="${wine[0]%/loader/wine}/server/wineserver"
scratch=$(mktemp -d "$root/.runtime/i386-wine.XXXXXXXX")
cleanup() {
  if [[ -n "${WINEPREFIX:-}" && "$WINEPREFIX" == "$scratch/prefix" ]]; then
    env WINEPREFIX="$WINEPREFIX" "$server" -k || :
    env WINEPREFIX="$WINEPREFIX" "$server" -w || :
  fi
  [[ "$scratch" == "$root"/.runtime/i386-wine.* ]] && rm -rf "$scratch"
}
trap cleanup EXIT
cp -RP .runtime/gate2/prefix "$scratch/prefix"
export WINEPREFIX="$scratch/prefix" WINEDEBUG=-all PYTHONDONTWRITEBYTECODE=1
for fixture in file-add7 file-add7-c; do
guard || exit 77
python3 - "$fixture" "$scratch/guest.inc" <<'PY'
import sys, hashlib
from pathlib import Path
sys.path.insert(0,'cpu/i386-bridge')
from prove import PINS, prove
name,output=sys.argv[1:]
im=Path(f'cpu/i386-fixture/{name}.exe').read_bytes()
if hashlib.sha256(im).hexdigest()!=PINS[name]: raise SystemExit('fixture digest mismatch')
data,entry,ranges,traps=prove(None,im,None,None,mapped=True)
with open(output,'w') as f:
    f.write(f'#define GUEST_ENTRY {entry}\n')
    for addr,api in traps.items(): f.write(f'#define {api}_TRAP {addr}\n')
    f.write('static const uint32_t code_ranges[][2] = {'+','.join('{%d,%d}'%r for r in ranges)+'};\n')
    f.write('static const unsigned char guest[] = {\n')
    data=data.rstrip(bytes(1))
    for i in range(0,len(data),32): f.write(','.join(map(str,data[i:i+32]))+',\n')
    f.write('};\n')
PY
"${cc[0]}" -O2 -ffixed-x28 -nostdlib -fno-builtin -I"$scratch" -Icpu/i386-core \
  -Wl,--entry,entry,--subsystem,console,--section-alignment,65536,--file-alignment,65536 \
  cpu/i386-bridge/wine.c cpu/i386-core/i386.c -lkernel32 -o "$scratch/host.exe"
python3 - "$scratch/host.exe" <<'PYHOST'
import pathlib, struct, sys
image=pathlib.Path(sys.argv[1]).read_bytes()
p=struct.unpack_from('<I',image,0x3c)[0]
m=struct.unpack_from('<H',image,p+4)[0]
o=struct.unpack_from('<H',image,p+24)[0]
if image[:2]!=b'MZ' or image[p:p+4]!=b'PE\0\0' or (m,o)!=(0xaa64,0x20b):
    raise SystemExit('expected native ARM64 PE32+ host')
print(f'host PE machine={m:#06x} optional_magic={o:#05x}')
PYHOST
for seed in 0 4294967295 2161125891; do
  dir="$scratch/$fixture-$seed"; mkdir "$dir"
  python3 -c 'import pathlib,struct,sys; pathlib.Path(sys.argv[1]).write_bytes(struct.pack("<I",int(sys.argv[2])))' "$dir/throttle-in.bin" "$seed"
  (cd "$dir"; "$root/${wine[0]}" "$scratch/host.exe")
  python3 -c 'import pathlib,struct,sys; v=(int(sys.argv[2])+7)&0xffffffff; assert pathlib.Path(sys.argv[1]).read_bytes()==struct.pack("<I",v); print(f"input={sys.argv[2]} output={v}")' "$dir/throttle-out.bin" "$seed"
done
dir="$scratch/$fixture-missing"; mkdir "$dir"
set +e
(cd "$dir"; "$root/${wine[0]}" "$scratch/host.exe")
rc=$?
set -e
[[ "$rc" == 1 && ! -e "$dir/throttle-out.bin" ]]
echo "input=missing exit=$rc output=absent"
echo "ARM64 Wine host + i386 interpreter + real Win32 imports: $fixture passed"
done
