#!/bin/bash
# Pinned upstream source, matched against Homebrew formula metadata when verified.
# Local build only. Never relink the host Homebrew or install system libraries.
set -euo pipefail
cd "$(dirname "$0")/../.."
wd="$PWD/.runtime/ec-darwin-r1/private/font-build"
mkdir -p "$wd"; cd "$wd"
version=2.15.0; tarball="freetype-$version.tar.xz"
if [[ ! -f "$tarball" ]]; then
  curl -fLsS --max-time 60 "https://downloads.sourceforge.net/project/freetype/freetype2/$version/$tarball" -o "$tarball.partial"
  mv "$tarball.partial" "$tarball"
fi
printf '%s  %s\n' 93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5 "$tarball" | shasum -a 256 -c -
[[ -f "freetype-$version/CMakeLists.txt" ]] || tar xf "$tarball"
cmake -S "freetype-$version" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DBUILD_SHARED_LIBS=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_BROTLI=ON -DFT_DISABLE_BZIP2=ON -DCMAKE_INSTALL_PREFIX="$wd/ft"
cmake --build build --parallel "${JOBS:-4}"
cmake --install build
