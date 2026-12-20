#!/bin/bash
# Narrow ARM64 console test. Never install these private-ABI DLLs into a game prefix.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
dir="$root/.runtime/armwine"
mkdir -p "$dir"
cd "$dir"
fetch() {
    local url=$1 path=$2 digest=$3
    if [[ ! -f "$path" ]]; then
        curl -fsSL --retry 2 "$url" -o "$path.part"
        mv "$path.part" "$path"
    fi
    echo "$digest  $path" | shasum -a 256 -c -
}
tools=llvm-mingw-20261215-ucrt-macos-universal
fetch https://dl.winehq.org/wine/source/11.0/wine-11.0.tar.xz wine.tar.xz \
    c07a6857933c1fc60dff5448d79f39c92481c1e9db5aa628db9d0358446e0701
fetch "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$tools.tar.xz" llvm.tar.xz \
    b4351e7d29b9b0a706802a29e9006b0c617e06608d8d781d521d463c783bf46c
if [[ ! -f "$tools/.extracted" ]]; then
    tar xf llvm.tar.xz
    touch "$tools/.extracted"
fi
bison="$root/.runtime/build/bison/3.8.2"
if [[ -x "$bison/bin/bison" ]]; then
    export PATH="$bison/bin:$PATH" BISON_PKGDATADIR="$bison/share/bison"
else
    export PATH="$(brew --prefix bison)/bin:$PATH"
fi
export PATH="$dir/$tools/bin:$PATH"
patchfile="$root/patches/wine11-arm-pe.patch"
key=$(cat "$root/scripts/arm-pe.sh" "$patchfile" | shasum -a 256 | cut -c1-16)
work="$dir/pe-$key"
mkdir -p "$work/build"
cd "$work"
if [[ ! -f configured ]]; then
    tar xf ../wine.tar.xz
    patch -d wine-11.0 -p1 < "$patchfile"
    sed -i '' '/^    WINELOADER_LDFLAGS="-Wl,-segalign,0x1000,-pagezero_size,0x1000,/s/-segalign,0x1000,-pagezero_size,0x1000,//' wine-11.0/configure
    cd build
    CC=/usr/bin/clang CFLAGS='-O1 -g0' OBJCFLAGS='-O1 -g0' ../wine-11.0/configure \
        --enable-win64 --disable-tests --without-x --without-freetype --without-vulkan \
        --enable-archs=aarch64 > ../config.log 2>&1 || { tail -25 ../config.log; exit 1; }
    cd ..
    touch configured
fi
dlls=(ntdll kernelbase kernel32 apisetschema)
targets=()
for dll in "${dlls[@]}"; do targets+=("dlls/$dll/aarch64-windows/$dll.dll"); done
make -C build -j8 aarch64_CFLAGS='-O2 -ffixed-x28' loader/wine server/wineserver nls/all \
    dlls/ntdll/ntdll.so "${targets[@]}" > build.log 2>&1 || { tail -25 build.log; exit 1; }
for f in loader/wine server/wineserver dlls/ntdll/ntdll.so; do
    test "$(/usr/bin/lipo -archs "build/$f")" = arm64
done
aarch64-w64-mingw32-clang -ffixed-x28 -O2 -nostdlib -Wl,--entry,entry,--subsystem,console \
    -Wl,--section-alignment,65536,--file-alignment,65536 "$root/cpu/arm-smoke.c" -lkernel32 -o smoke.exe
unset WINELOADERNOEXEC WINEDLLPATH WINESERVER WINELOADER WINEARCH WINEPRELOADRESERVE
export WINEPREFIX="$work/prefix" WINEDEBUG=-all,err+all
system="$WINEPREFIX/drive_c/windows/system32"
mkdir -p "$system"
for f in "${targets[@]}"; do cp "build/$f" "$system/"; done
python3 "$root/scripts/check-arm-pe.py"
