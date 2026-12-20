#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
./throttle-cpu --rows > .runtime/cpu/arm.txt
./throttle run verify .runtime/cpu/oracle.exe | tr -d '\r' > .runtime/cpu/windows.txt
cmp .runtime/cpu/arm.txt .runtime/cpu/windows.txt
echo "PASS  Windows x64 and translated results match across $(wc -l < .runtime/cpu/arm.txt) rows"
