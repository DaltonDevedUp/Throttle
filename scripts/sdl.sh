#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
mkdir -p .runtime/build
cd .runtime/build
src=SDL2-2.32.8
if [[ ! -f $src.tar.gz ]]; then
    curl -fsSL --retry 2 "https://github.com/libsdl-org/SDL/releases/download/release-2.32.8/$src.tar.gz" -o "$src.tar.gz.part"
    mv "$src.tar.gz.part" "$src.tar.gz"
fi
echo "0ca83e9c9b31e18288c7ec811108e58bac1f1bb5ec6577ad386830eac51c787e  $src.tar.gz" | shasum -a 256 -c -
tar -xzf "$src.tar.gz"
(cd "$src" && patch -p0 < "$root/patches/sdl2-identity.patch")
cmake -G Ninja -S "$src" -B sdl2-win -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86_64 -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres -DCMAKE_BUILD_TYPE=Release -DSDL_STATIC=OFF -DSDL_SHARED=ON -DSDL_TEST=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
cmake --build sdl2-win --target SDL2 -j6
