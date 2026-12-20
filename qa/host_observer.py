"""Read-only host evidence for test-owned Win32 processes, never attach a debugger.

Call after the fixture has announced readiness and before sending its next input.
The exact controlled subprocess is required (not an arbitrary PID).
"""
from pathlib import Path
import os
import re
import subprocess
import tempfile

def observe(process, expected_exe):
    if process.poll() is not None:
        raise RuntimeError("fixture exited before observation")
    pid = process.pid
    ps = subprocess.check_output(["/bin/ps", "-p", str(pid), "-o", "ppid=,comm="], text=True)
    parent, name = ps.strip().split(None, 1)
    if int(parent) != os.getpid() or Path(name).name.casefold() != expected_exe.casefold():
        raise RuntimeError("not the expected direct child fixture: " + ps.strip())
    with tempfile.TemporaryDirectory(prefix="throttle-fixture-observation-") as folder:
        f = Path(folder)/"sample.txt"
        subprocess.run(["/usr/bin/sample", str(pid), "1", "20", "-file", str(f)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=True, timeout=15)
        lines = f.read_text(errors="replace").splitlines()
    if process.poll() is not None:
        raise RuntimeError("fixture did not stay alive throughout observation")
    headers = {k.strip():v.strip() for l in lines[:30] if ":" in l
               for k,v in [l.split(":",1)]}
    if (headers.get("Code Type") not in ("ARM64", "ARM-64","ARM64 (Native)") or
        headers.get("Target Type") != "live task" or
        headers.get("Process","").casefold() not in (f"{expected_exe} [{pid}]".casefold(), f"wine [{pid}]")):
        raise RuntimeError("unexpected process, architecture or snapshot type: " + str(headers))
    return {"macos_pid":pid, "parent_pid":int(parent),"macos_process":headers["Process"], "ps_executable_name":Path(name).name,
            "code_type":headers["Code Type"],"target_type":headers["Target Type"],
            "os_version":headers.get("OS Version"),"captured_at":headers.get("Date/Time"),
            "waiting_in_win32_read":any("NtReadFile" in l and "ntdll.so" in l for l in lines),
            "throttle_mappings":[l.strip() for l in lines if (' - ' in l and re.search(r'throttle[^/ ]*\.(?:dylib|so)', l, re.I))],
            "xtajit_mappings":[l.strip() for l in lines if (" - " in l and re.search(r"xtajit64[^/ ]*\.(?:dylib|so)", l, re.I))],
            "method":"macOS ps verifies direct child; macOS sample on that child only, while the input pipe is open"}
