#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
key=$(shasum -a 256 scripts/compiler-build.sh scripts/patch-compiler.py patches/throttle-cache.h | shasum -a 256 | cut -d' ' -f1)
stamp="$root/.runtime/compiler-$key.sha256"
if [[ -f "$stamp" ]] && shasum -a 256 -c "$stamp" >/dev/null; then exit 0; fi
mkdir -p .runtime/build
cd .runtime/build
if [[ ! -f wine.tar.xz ]]; then
    curl -fsSL --retry 2 https://dl.winehq.org/wine/source/11.0/wine-11.0.tar.xz -o wine.tar.xz.part
    mv wine.tar.xz.part wine.tar.xz
fi
echo 'c07a6857933c1fc60dff5448d79f39c92481c1e9db5aa628db9d0358446e0701  wine.tar.xz' | shasum -a 256 -c -
if [[ ! -x bison/3.8.2/bin/bison ]]; then
    HOMEBREW_NO_AUTO_UPDATE=1 brew fetch bison
    tar -xf "$(brew --cache bison)"
fi
export PATH="$PWD/bison/3.8.2/bin:$PATH" BISON_PKGDATADIR="$PWD/bison/3.8.2/share/bison"
mkdir -p compiler
cd compiler
if [[ ! -f wine-11.0/Makefile ]]; then
    tar -xf ../wine.tar.xz
    cd wine-11.0
    CFLAGS=-O2 CC='clang -arch x86_64' ./configure --build=x86_64-apple-darwin --enable-win64 --without-x --without-freetype --disable-tests > ../../compiler-config.log 2>&1
else
    cd wine-11.0
fi
python3 "$root/scripts/patch-compiler.py" "$root"
./tools/makedep
make -j6 dlls/d3dcompiler_47/x86_64-windows/d3dcompiler_47.dll > ../../compiler-make.log 2>&1
lib="$root/.runtime/Wine Stable.app/Contents/Resources/wine/lib/wine/x86_64-windows"
dll=d3dcompiler_47.dll
if [[ ! -f "$root/.runtime/stock-$dll" ]]; then cp "$lib/$dll" "$root/.runtime/stock-$dll"; fi
x86_64-w64-mingw32-strip --strip-debug "dlls/d3dcompiler_47/x86_64-windows/$dll" -o "$lib/$dll.new"
mv "$lib/$dll.new" "$lib/$dll"
shasum -a 256 "$lib/$dll" > "$stamp"
