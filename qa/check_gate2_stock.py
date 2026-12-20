"""Capture the direct native Wine result for the frozen x64 console fixture."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from check_gate2_host import ROOT, EXPECTED_SHA256
from inspect_gate2_pe import inspect

fixture = ROOT/".runtime/cpu/x64-standard.exe"
assert inspect(fixture)["sha256"] == EXPECTED_SHA256
key = hashlib.sha256((ROOT/"scripts/arm-pe.sh").read_bytes() +
                     (ROOT/"patches/wine11-arm-pe.patch").read_bytes()).hexdigest()[:16]
base = ROOT/f".runtime/armwine/pe-{key}/build"
with tempfile.TemporaryDirectory(prefix="throttle-stock-gate2-") as t:
    prefix = Path(t)/"prefix"
    sys = prefix/"drive_c/windows/system32"
    sys.mkdir(parents=True)
    for d in ("ntdll", "kernelbase", "kernel32", "apisetschema"):
        shutil.copyfile(base/f"dlls/{d}/aarch64-windows/{d}.dll", sys/f"{d}.dll")
    loader = base/"loader/wine"
    arch = subprocess.check_output(["/usr/bin/lipo", "-archs", str(loader)], text=True).strip()
    assert arch == "arm64"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("WINE", "CX_", "DYLD_"))}
    env.update(WINEPREFIX=str(prefix), WINEDEBUG="-all,err+all")
    try:
        result = subprocess.run([loader, fixture], input=struct.pack("<Q", 7), env=env,
                                capture_output=True, timeout=15)
    finally:
        subprocess.run([base/"server/wineserver", "-k"], env=env, capture_output=True, timeout=5)
    assert inspect(fixture)["sha256"] == EXPECTED_SHA256
    receipt = {"fixture": inspect(fixture), "loader_arch": arch, "exit": result.returncode,
               "stdout_hex": result.stdout.hex(), "stderr": result.stderr.decode(errors="replace"),
               "scope": "This exact isolated native ARM64 Wine build only."}
    print(json.dumps(receipt, indent=2))
    (ROOT/"qa/gate2-stock-evidence.json").write_text(json.dumps(receipt, indent=2) + "\n")
