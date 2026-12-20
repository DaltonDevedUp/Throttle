#!/bin/bash
# Build only the Unix side of Wine. Keep all changes in an isolated tree.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
dir="$root/.runtime/armwine"
mkdir -p "$dir"
archive="$dir/wine.tar.xz"
if [[ ! -f "$archive" ]]; then
    curl -fsSL --retry 2 https://dl.winehq.org/wine/source/11.0/wine-11.0.tar.xz -o "$archive.part"
    mv "$archive.part" "$archive"
fi
echo "c07a6857933c1fc60dff5448d79f39c92481c1e9db5aa628db9d0358446e0701  $archive" | shasum -a 256 -c -
bison="$root/.runtime/build/bison/3.8.2"
if [[ -x "$bison/bin/bison" ]]; then
    export PATH="$bison/bin:$PATH" BISON_PKGDATADIR="$bison/share/bison"
elif command -v brew >/dev/null; then
    export PATH="$(brew --prefix bison)/bin:$PATH"
fi
key=$(shasum -a 256 scripts/armwine.sh patches/wine11-arm-probe.patch | shasum -a 256 | cut -c1-16)
work="$dir/$key"
mkdir -p "$work/build"
cd "$work"
if [[ ! -f configured ]]; then
    tar xf "$archive"
    patch -d wine-11.0 -p1 < "$root/patches/wine11-arm-probe.patch"
    # Let the native linker choose the segment alignment and page zero.
    sed -i '' '/^    WINELOADER_LDFLAGS="-Wl,-segalign,0x1000,-pagezero_size,0x1000,/s/-segalign,0x1000,-pagezero_size,0x1000,//' wine-11.0/configure
    cd build
    CFLAGS='-O1 -g0' OBJCFLAGS='-O1 -g0' ../wine-11.0/configure --enable-win64 \
        --disable-tests --without-x --without-freetype --without-vulkan --enable-archs=none \
        > ../config.log 2>&1 || { tail -25 ../config.log; exit 1; }
    touch ../configured
fi
cd "$work/build"
make -j6 loader/wine server/wineserver dlls/ntdll/ntdll.so > ../build.log 2>&1 || { tail -25 ../build.log; exit 1; }
clang++ -arch arm64 -O2 -std=c++17 -Wall -Wextra -Werror -I"$root/.runtime/cpu" -dynamiclib \
    "$root/cpu/translator.cpp" "$root/cpu/wine-probe.cpp" -o loader/throttle-probe.dylib
for f in loader/wine server/wineserver dlls/ntdll/ntdll.so loader/throttle-probe.dylib; do
    test "$(lipo -archs "$f")" = arm64
done
unset WINELOADERNOEXEC WINEDLLPATH WINESERVER WINELOADER WINEARCH
export WINEPREFIX="$work/prefix"
./server/wineserver --version
./loader/wine --version
./loader/wine --throttle-probe
