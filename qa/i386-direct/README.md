# Direct PE32 WoW64 acceptance gates

The exact executable argument to Wine is an owned PE32, not an ARM64 PE hosting
an embedded image. Each test gets a fresh prefix and HOME. Only a C: drive
mapping is created by the harness. The reader independently asks the macOS
kernel for the architecture of the launched PID (sysctl.proc_cputype).
CPU_TYPE_ARM64 is 0x0100000c; recording a loader's fat/thin file type by itself
is not enough. Receipts also pin all three native runtime binaries by SHA-256.

Build the isolated runtime and diagnostic modules as described in
`cpu/i386-runtime` and `cpu/i386-discovery`. Rebuild the tiny fixture with
`qa/i386-direct/build.sh`; then run `python3 qa/i386-direct/check.py`.
At least 4 GiB must remain free. No installed runtime, user prefix,
third-party application or Steam client is used.

- **Native control**: the existing owned ARM64 smoke PE receives an 8-byte
  input, returns the expected independently computed 8 bytes, exits 73.
- **Missing module**: the i386 PE and guest ntdll map, Wine reports missing
  xtajit.dll, produces no stdout and exits 53. Generic startup errors do not
  pass this negative control.
- **Discovery**: normal Wine WoW64 loads the native probe and calls its actual
  BTCpuProcessInit. Its marker plus exit 93 is a discovery pass only.
- **First simulation callback**: a different diagnostic can report its observed
  i386 context before any instruction executes. Requires that marker and exit
  95. A native-side guard failure is recorded as a failure, not success.
- **Bounded guest loader instructions**: the step probe runs eight shared-decoder
  operations after an explicitly handled operand-size NOP. QA reads the raw
  guest ntdll PE .text bytes by mapping-derived RVA and verifies EIP and register
  transitions, including ESI from the initial stack argument. It stops at the
  first loader CALL with diagnostic exit 97.
- **Application guest execution**: none of these diagnostics establishes this.
  The fixture's i386 entry at 0x00401000 computes 37+36 and calls its actual
  ntdll!NtTerminateProcess import. A future normal WoW64 translator must show
  guest entry, genuine guest syscall dispatch and exit 73. Neither a native
  process exiting with this value nor the mapped guest image suffices.

The native minimal prefix lacks wineboot.exe; both native data I/O and WoW64
discovery are checked independently. Full logs and structured receipts are
overwritten on each run. A failing diagnostic makes the overall suite nonzero.
