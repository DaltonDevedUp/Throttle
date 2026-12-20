#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
expect_status() {
    local expected=$1 actual=0
    shift
    ./throttle "$@" 2>/dev/null || actual=$?
    [[ "$actual" == "$expected" ]] || { echo "Expected $expected, got $actual"; exit 1; }
}
./throttle version
expect_status 64 run ../escape bench/smoke.exe
expect_status 66 run verify bench/missing.exe
./throttle run verify bench/smoke.exe 'Throttle test'
expect_status 10 run verify bench/smoke.exe bad
./throttle run verify bench/probe.exe
expect_status 64 demo unknown
for mode in lazy prewarm; do
    ./throttle run verify bench/scene.exe "$mode" 36
done | python3 -c '
import sys,json
rows = [json.loads(line) for line in sys.stdin]
assert [r["mode"] for r in rows]==["lazy","prewarm"]
assert rows[0]["image"] == rows[1]["image"]
assert all(len(r["intervals_ms"])==36 for r in rows)
print("PASS: both swap-chain modes, 12 matching validation renders", rows[0]["image"])
'
expect_status 64 play unknown
expect_status 64 gpu extra
