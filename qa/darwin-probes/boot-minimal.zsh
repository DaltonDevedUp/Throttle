#!/bin/zsh
set -eu
cd "${0:A:h}"
export PATH="$PWD/../armwine/llvm-mingw-20261215-ucrt-macos-universal/bin:$PWD/../build/bison/3.8.2/bin:$PATH"
export BISON_PKGDATADIR="$PWD/../build/bison/3.8.2/share/bison"
until [[ -s build/Makefile && -f build/include/config.h && ! -e build/confdefs.h ]]; do sleep 1; done
cd build
make -j6 loader/wine server/wineserver dlls/ntdll/ntdll.so nls/all dlls/ntdll/aarch64-windows/ntdll.dll dlls/kernelbase/aarch64-windows/kernelbase.dll dlls/kernel32/aarch64-windows/kernel32.dll dlls/apisetschema/aarch64-windows/apisetschema.dll dlls/xtajit64/aarch64-windows/xtajit64.dll >../build.out 2>&1
