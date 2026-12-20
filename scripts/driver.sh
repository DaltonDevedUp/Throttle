#!/bin/bash
# Rebuild only the Mac window driver against Throttle's exact Wine libraries.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
lib="$root/.runtime/Wine Stable.app/Contents/Resources/wine/lib/wine/x86_64-unix"
key=$(shasum -a 256 patches/wine11-dxmt.patch scripts/driver.sh | shasum -a 256 | cut -d' ' -f1)
stamp=".runtime/driver-$key.sha256"
if [[ -f "$stamp" ]] && shasum -a 256 --check "$stamp" >/dev/null; then exit 0; fi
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
work=$(mktemp -d "$PWD/driver.XXXXXXXX")
trap 'trash "$work"' EXIT
tar -xf wine.tar.xz -C "$work"
cd "$work/wine-11.0"
patch -p0 < "$root/patches/wine11-dxmt.patch"
CC='clang -arch x86_64' ./configure --build=x86_64-apple-darwin --enable-win64 --without-x --without-freetype --disable-tests > "$root/.runtime/build/configure.log" 2>&1
for n in ntdll win32u; do ln -s "$lib/$n.so" "dlls/$n/$n.so"; done
make -j6 -o dlls/ntdll/ntdll.so -o dlls/win32u/win32u.so dlls/winemac.drv/winemac.so > "$root/.runtime/build/driver.log" 2>&1
drv=dlls/winemac.drv/winemac.so
install_name_tool -change ntdll.so @rpath/ntdll.so -change win32u.so @rpath/win32u.so "$drv"
codesign -s - -f "$drv"
nm -gU "$drv" | grep ' T _get_win_data$'
if [[ ! -f "$root/.runtime/stock-winemac.so" ]]; then
    cp "$lib/winemac.so" "$root/.runtime/stock-winemac.so"
fi
cp "$drv" "$lib/winemac.new"
mv "$lib/winemac.new" "$lib/winemac.so"
cd "$root"
shasum -a 256 ".runtime/Wine Stable.app/Contents/Resources/wine/lib/wine/x86_64-unix/winemac.so" > "$stamp"
