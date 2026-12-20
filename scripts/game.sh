#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .runtime/game
cd .runtime/game
fetch() {
    local archive=$1 url=$2 hash=$3
    if [[ ! -f $archive ]]; then
        curl -fsSL --retry 2 "$url" -o "$archive.part"
        mv "$archive.part" "$archive"
    fi
    echo "$hash  $archive" | shasum -a 256 -c -
    unzip -qo "$archive"
}
fetch game.zip https://github.com/chocolate-doom/chocolate-doom/releases/download/chocolate-doom-3.1.1/chocolate-doom-3.1.1-win64.zip 58c34c61ae954493fce5ff01fd553898240a0de25658aa97b43ac9510c49581f
fetch data.zip https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip 3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59
