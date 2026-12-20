#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=.runtime/cpu
mkdir -p "$dir"
prefix=x86_64-w64-mingw32
for k in motion bounce score samples step nested recur preserve bridge; do
    "$prefix-gcc" -O2 -ffp-contract=off -ffreestanding -fno-optimize-sibling-calls -fno-reorder-functions -falign-functions=1 -fno-tree-vectorize -falign-jumps=1 -falign-labels=1 -falign-loops=1 -fno-asynchronous-unwind-tables -c "cpu/$k.c" -o "$dir/$k.o"
    "$prefix-objcopy" -O binary -j .text "$dir/$k.o" "$dir/$k.bin"
    clang -arch arm64 -ffp-contract=off -O2 -c "cpu/$k.c" -o "$dir/$k.arm.o"
done
"$prefix-gcc" -O2 -static cpu/oracle.c "$dir"/{motion,bounce,score,samples,step,nested,recur,preserve,bridge}.o -o "$dir/oracle.exe"
"$prefix-objdump" -d "$dir/oracle.exe" > "$dir/oracle.asm"
python3 cpu/extract.py
