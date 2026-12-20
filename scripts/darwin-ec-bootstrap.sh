#!/bin/bash
# Isolated, experimental ARM64X build. No sudo, installer, existing prefix or Rosetta.
# Requires the cached llvm-mingw & bison already used by scripts/arm-pe.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
dir="$root/.runtime/ec-darwin-r1"
rev=0cc8848b607572cfeacf3e550ef696bd63a43955
overlay=594266db80eced9e06f6eb54d75886b9fe176330
sdk="$root/.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin"
bison="$root/.runtime/build/bison/3.8.2"
[[ -x "$sdk/arm64ec-w64-mingw32-clang" && -x "$bison/bin/bison" ]] || { echo 'Missing cached ARM64EC toolchain or bison' >&2; exit 1; }
mkdir -p "$dir"; cd "$dir"
(( $(df -kP . | tail -1 | awk '{print $4}') >= 3145728 )) || { echo 'Need 3 GiB free for isolated build' >&2; exit 1; }
export PATH="$sdk:$bison/bin:$PATH" BISON_PKGDATADIR="$bison/share/bison"
src="$dir/wine-macos-arm64-$rev"
if [[ ! -f "$src/configure" ]]; then
    stage="$(mktemp -d "$dir/download.XXXXXX")"
    curl -fsSL --retry 2 "https://codeload.github.com/citi94/wine-macos-arm64/tar.gz/$rev" | tar xz -C "$stage"
    mv "$stage/wine-macos-arm64-$rev" "$src"; rmdir "$stage"
fi
[[ -s darwin-ec.patch ]] || curl -fsSL --retry 2 "https://raw.githubusercontent.com/Irz-Z/wine-macos-native/$overlay/patches/wine/0001-macos-native-arm64-tsd-teb-arm64ec.patch" -o darwin-ec.patch
echo '359899b93253287c0298afc5c028f6519548dc911f038e07ea8edcd64aeaaf52  darwin-ec.patch' | shasum -a 256 -c -
if ! grep -q WINEARM64ECEMU "$src/server/registry.c"; then
    (cd "$src"; patch --dry-run -p1 < ../darwin-ec.patch >/dev/null; patch -p1 < ../darwin-ec.patch > ../patch.log)
fi
mkdir -p build; cd build
[[ -s Makefile ]] || CC=/usr/bin/clang CFLAGS='-O1 -g0' OBJCFLAGS='-O1 -g0' ac_cv_func_pipe2=no "$src/configure" --enable-win64 --enable-archs=aarch64,arm64ec --disable-tests --without-x --without-freetype --without-vulkan > ../configure.out 2>&1
modules=(ntdll kernel32 kernelbase apisetschema xtajit64)
targets=()
for module in "${modules[@]}"; do targets+=("dlls/$module/aarch64-windows/$module.dll"); done
make -j"${JOBS:-6}" loader/wine server/wineserver dlls/ntdll/ntdll.so nls/all "${targets[@]}" > ../build-final.out 2>&1 || { tail -20 ../build-final.out; exit 1; }
echo "Built Darwin ARM64 loader and ARM64X modules at $dir/build (not a translator acceptance pass)"
