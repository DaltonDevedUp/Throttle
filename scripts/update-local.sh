#!/bin/bash
# Local update from 0.4. Only replace binaries. Retain user profiles and games.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$HOME/Applications/Throttle"
dll='.runtime/Wine Stable.app/Contents/Resources/wine/lib/wine/x86_64-windows/d3dcompiler_47.dll'
test -f "$dest/$dll"
codesign --verify --strict Throttle.app
if ps -axo comm | grep -Fq "$dest/"; then
    echo "Close Throttle and its programs before installing." >&2
    exit 1
fi
backup="$dest/.runtime/previous-0.4"
mkdir -p "$backup"
for f in throttle bench/scene.exe "$dll" Throttle.app; do
    test -e "$f" && test -e "$dest/$f" && test ! -e "$backup/${f##*/}" || exit 1
    cp -cR "$f" "$dest/$f.new"
done
for f in throttle bench/scene.exe "$dll" Throttle.app; do
    mv "$dest/$f" "$backup/"
    mv "$dest/$f.new" "$dest/$f"
done
codesign --verify --strict "$dest/Throttle.app"
"$dest/throttle" version
