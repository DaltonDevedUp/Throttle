"""Independently verify the narrow AMD64 PE path without claiming Wine ARM64EC support."""
import argparse
import json
import os
import secrets
import struct
import subprocess
import tempfile
import time
from pathlib import Path

from check_postinit_host import read_exact
from host_observer import observe
from inspect_gate2_pe import inspect

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_SHA256 = "4eb49bce4c89a75aa25beadba3b15ba51e0f0cd218eb3b9758789d2dcdc36951"
EXPECTED_IMPORTS = {"kernel32.dll": ["ExitProcess", "GetStdHandle", "ReadFile", "WriteFile"]}
MASK = (1 << 64) - 1


def oracle(value):
    return ((value ^ 0x5448524F54544C45) * 37 + 11) & MASK


def launch(command, fixture, host_name=None, mapping=None, value=7, partial_input=False):
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("WINE", "CX_", "DYLD_"))}
    with tempfile.TemporaryFile() as err, subprocess.Popen(
        [*command, str(fixture)], cwd=ROOT, env=env, stdin=subprocess.PIPE,
        stdout=subprocess.PIPE, stderr=err, bufsize=0,
    ) as p:
        evidence = None
        try:
            payload = struct.pack("<Q", value)[:4 if partial_input else 8]
            if host_name:
                deadline = time.monotonic() + 10
                while time.monotonic() < deadline and p.poll() is None:
                    ps = subprocess.run(["/bin/ps", "-p", str(p.pid), "-o", "comm="],
                                        capture_output=True, text=True)
                    if Path(ps.stdout.strip()).name.casefold() == host_name.casefold():
                        break
                    time.sleep(0.05)
                evidence = observe(p, host_name)
                if not evidence["waiting_in_win32_read"]:
                    raise RuntimeError("host sampler did not find live Win32 ReadFile wait")
                if not any(mapping in line for line in evidence["throttle_mappings"]):
                    raise RuntimeError("expected translator mapping not found in the controlled PID")
                p.stdin.write(payload)
                p.stdin.close()
                out = read_exact(p.stdout.fileno(), 8)
                p.wait(timeout=15)
                out += p.stdout.read()
            else:
                out, _ = p.communicate(payload, timeout=15)
            err.seek(0)
            diagnostics = err.read(65536).decode(errors="replace")
            return p.returncode, out, evidence, diagnostics
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", type=Path, default=ROOT/".runtime/cpu/x64-standard.exe")
    parser.add_argument("--host-exe", default="throttle-gate2-host.exe")
    parser.add_argument("--mapping", default="throttlegate.so")
    parser.add_argument("--absent-exit", required=True, type=int)
    parser.add_argument("--random-count", default=32, type=int)
    parser.add_argument("--counterfactual", action="store_true",
                        help="also exercise a separate known benign fixture with a different x64 immediate")
    parser.add_argument("--runner", default="scripts/gate2.sh")
    args = parser.parse_args()
    fixture = args.fixture.resolve(strict=True)
    static = inspect(fixture)
    if static["sha256"] != EXPECTED_SHA256 or static["imports"] != EXPECTED_IMPORTS:
        raise RuntimeError("not the frozen unmodified test-owned x64 PE")
    if (static["entry_rva"], static["section_alignment"], static["file_alignment"]) != ("0x1000", "0x1000", "0x200"):
        raise RuntimeError("unexpected PE entry or executable alignment")
    run = ["/bin/bash", args.runner, "run"]
    cases = [0, 1, MASK, 1 << 63, 0x5448524F54544C45]
    cases.extend(secrets.randbits(64) for _ in range(args.random_count))
    host_evidence = None
    loader_receipt = None
    for i, value in enumerate(cases):
        rc, out, ev, diagnostics = launch(run, fixture,
            host_name=args.host_exe if i == 0 else None, mapping=args.mapping, value=value)
        if rc != 73 or out != struct.pack("<Q", oracle(value)):
            raise RuntimeError(f"oracle check {i} failed: exit={rc}, output={out.hex()}, logs={diagnostics}")
        if ev is not None:
            host_evidence = ev
            loader_receipt = next((line for line in diagnostics.splitlines()
                if "mapped AMD64 PE" in line and f"entry RVA {static['entry_rva']}" in line
                and "ARM64 JIT enabled" in line), None)
            if loader_receipt is None:
                raise RuntimeError("loader did not corroborate observed native run and PE entry")

    rc, out, _, _ = launch(run, fixture, partial_input=True)
    if rc != 75 or out:
        raise RuntimeError(f"Windows short-read branch failed: {rc}, {len(out)} bytes")
    absent = ["/bin/bash", args.runner, "without-translator"]
    rc, out, _, _ = launch(absent, fixture)
    if rc != args.absent_exit or out:
        raise RuntimeError(f"disabled translator did not fail closed: {rc}, {len(out)} bytes")
    counterfactual = None
    if args.counterfactual:
        with tempfile.TemporaryDirectory(prefix="throttle-fixture-counterfactual-") as d:
            copy = Path(d)/"counterfactual.exe"
            data = bytearray(fixture.read_bytes())
            entry_offset = int(static["entry_file_offset"], 16)
            begin = entry_offset + 0x68
            if data[begin:begin+4] != bytes.fromhex("486bc025"):
                raise RuntimeError("unexpected x64 fixture before known benign immediate change")
            data[begin+3] = 41  # same instruction and length; only arithmetic multiplier changes
            copy.write_bytes(data)
            stimulus = 0xD71283FA5347523C
            expected = ((stimulus ^ 0x5448524F54544C45) * 41 + 11) & MASK
            alt_rc, alt_out, _, alt_diagnostics = launch(run, copy, value=stimulus)
            if alt_rc != 73 or alt_out != struct.pack("<Q", expected) or expected == oracle(stimulus):
                raise RuntimeError(f"decoded-immediate control failed: {alt_rc}, {alt_out.hex()}, {alt_diagnostics}")
            counterfactual = {"only_change": "x64 multiplication immediate 37 -> 41",
                              "fixture_sha256": inspect(copy)["sha256"], "verified": True}
    if inspect(fixture) != static:
        raise RuntimeError("input fixture changed during execution")
    result = {"status": "narrow fixture checks passed", "fixture": static,
              "host_evidence": host_evidence, "loader_receipt": loader_receipt,
              "verified_executions": len(cases),
              "random_executions": args.random_count,
              "short_read_exit": 75, "disabled_translator_exit": rc,
              "decoded_code_counterfactual": counterfactual,
              "scope": "Frozen x64 test PE only. Does not establish Wine’s standard x64 emulation interface or general Win64 coverage."}
    (ROOT/"qa/gate2-fixture-evidence.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
