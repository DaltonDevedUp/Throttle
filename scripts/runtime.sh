#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .runtime
cd .runtime
if [[ -x 'Wine Stable.app/Contents/Resources/wine/bin/wine' ]]; then exit 0; fi
tmp=$(mktemp -d ./stage.XXXXXXXX)
trap 'trash "$tmp"' EXIT
curl -fsSL --retry 2 -o "$tmp/runtime.tar.xz" https://github.com/Gcenx/macOS_Wine_builds/releases/download/11.0_1/wine-stable-11.0_1-macos-x64.tar.xz
echo "b50dc50ec7f41d58b115a6b685d4d1315ba3c797bd3aa0f49213f2703cb82388  $tmp/runtime.tar.xz" | shasum -a 256 -c -
tar -xf "$tmp/runtime.tar.xz" -C "$tmp"
test -x "$tmp/Wine Stable.app/Contents/Resources/wine/bin/wine"
curl -fsSL --retry 2 -o "$tmp/dxmt.tar.gz" https://github.com/3Shain/dxmt/releases/download/v0.81/dxmt-v0.81.tar.gz
echo "476e59eccd974c3dc74510ea8a9d8d923684414ff1a67c3c76d919cc05eccbe3  $tmp/dxmt.tar.gz" | shasum -a 256 -c -
tar -xzf "$tmp/dxmt.tar.gz" -C "$tmp"
lib="$tmp/Wine Stable.app/Contents/Resources/wine/lib/wine"
cp "$tmp"/v0.81/x86_64-windows/{dxgi,d3d11,winemetal}.dll "$lib/x86_64-windows/"
cp "$tmp/v0.81/x86_64-unix/winemetal.so" "$lib/x86_64-unix/"
mv "$tmp/Wine Stable.app" .
