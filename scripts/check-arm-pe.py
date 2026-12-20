"""Verify the staged images and challenge the console process over Windows handles."""
import os
from pathlib import Path
import struct
import subprocess

system = Path(os.environ["WINEPREFIX"]) / "drive_c/windows/system32"
for image in [Path("smoke.exe"), *(system / f"{dll}.dll" for dll in
                                   ("ntdll", "kernelbase", "kernel32", "apisetschema"))]:
    data = image.read_bytes()
    pe, = struct.unpack_from("<I", data, 0x3c)
    if data[:2] != b"MZ" or data[pe:pe+6] != b"PE\0\0\x64\xaa":
        raise SystemExit(f"Expected ARM64 PE image in {image}")
    if struct.unpack_from("<H", data, pe+24)[0] != 0x20b:
        raise SystemExit(f"Expected PE32+ in {image}")

values = [0, 2**64-1, 1<<63, int.from_bytes(os.urandom(8), "little")]
with open("startup.log", "wb") as log:
    for value in values:
        p = subprocess.run(["build/loader/wine", str(Path("smoke.exe").resolve())],
                           input=struct.pack("<Q", value), stdout=subprocess.PIPE,
                           stderr=log, timeout=20)
        expected = ((value ^ 0x5448524f54544c45)*37 + 11) % 2**64
        if p.returncode != 73 or p.stdout != struct.pack("<Q", expected):
            raise SystemExit(f"PE test failed with exit {p.returncode} and output {p.stdout!r}. "
                             f"Inspect {Path('startup.log').resolve()}")
print(f"PASS  {len(values)} ARM64 Windows console runs, exact ReadFile/WriteFile results and exit 73")
print(f"Startup diagnostics in {Path('startup.log').resolve()}")
