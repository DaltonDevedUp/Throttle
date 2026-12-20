#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
key=$(shasum -a 256 scripts/{sdl,stage-sdl,game}.sh patches/sdl2-identity.patch bench/rotation.cpp | shasum -a 256 | cut -d' ' -f1)
stamp=".runtime/game11-$key.sha256"
if [[ -f "$stamp" ]] && shasum -a 256 -c "$stamp" >/dev/null; then exit 0; fi
bash scripts/sdl.sh
bash scripts/stage-sdl.sh
shasum -a 256 .runtime/game/rotation.exe .runtime/game11/{*.dll,*.exe} > "$stamp"
