#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=.runtime/game11
mkdir -p "$dir"
cp .runtime/game/{chocolate-doom.exe,*.dll} "$dir/"
cp .runtime/build/sdl2-win/SDL2.dll "$dir/"
cp .runtime/build/SDL2-2.32.8/LICENSE.txt "$dir/SDL2-LICENSE.txt"
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Werror -static -I.runtime/build/SDL2-2.32.8/include bench/rotation.cpp .runtime/build/sdl2-win/libSDL2.dll.a -o "$dir/rotation.exe"
cp "$dir/rotation.exe" .runtime/game/rotation.exe
