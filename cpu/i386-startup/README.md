# Isolated Wine i386 startup continuation

Build the private ARM64 CPU module with `cpu/i386-startup/build-continue.sh`,
then run `PYTHONDONTWRITEBYTECODE=1 python3 qa/i386-startup/check.py` from the
project root. The harness pins the project-owned test executable and guest
ntdll, creates a temporary prefix, and checks free disk space. The build target
is separate from all prior discovery modules and from the installed launcher.

The engine reads Wine's current WOW64_CONTEXT, follows actual mapped guest
instructions, and resolves FS using Wine's current 32-bit TEB. Each memory span
is checked; no native memory protection is changed to emulate an instruction.
Scalar and vector register state persist across instructions. Every transition
is bounded and unknown instructions fail closed. A loader call is independently
verified against the relocated ntdll bytes and the guest stack's return address.
By default the diagnostic stops at the first gateway. The optional build
argument `--heap-service` enables a narrowly scoped test-only
NtAllocateVirtualMemory path through Wine, with in-frame argument constraints
and native backing-region checks. A handled service does not count as a guest
instruction. Other gateways remain fail-closed. This diagnostic does not
fall back to Rosetta, skip loader initialization, dispatch arbitrary services,
or claim application compatibility.
