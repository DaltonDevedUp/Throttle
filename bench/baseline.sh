#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
make -s
backend=${1:-dxmt}
case "$backend" in dxmt|d3dmetal) ;; *) exit 2 ;; esac
cx=/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
bottle="Throttle-Probe-$(uuidgen)"
"$cx/cxbottle" --bottle "$bottle" --create --template win10_64 --param EnvironmentVariables:CX_GRAPHICS_BACKEND="$backend"
trap '"$cx/cxbottle" --bottle "$bottle" --delete --force' EXIT
for i in 1 2 3 4 5; do
    "$cx/wine" --bottle "$bottle" --wait "$PWD/bench/probe.exe"
done
