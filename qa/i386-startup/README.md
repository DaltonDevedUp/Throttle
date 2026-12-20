Independent fresh-prefix checks for the project-owned ThrottleExit73.exe only.
baseline.json records an independent run of the five previous controls.
Run PYTHONDONTWRITEBYTECODE=1 python3 qa/i386-startup/check.py after the native
continuation module is built. Diagnostic stops are not application execution.

Acceptance for a subsequent application-exit gate requires the actual loaded
PE32 entry to be reached by normal guest startup, the raw entry operations to
execute (including computing 37+36 and pushing the result), the resolved import
to enter guest NtTerminateProcess, then real WoW64 syscall dispatch with handle
0xffffffff and status 73. Independently require the kernel-observed same ARM64
process to exit 73; an entry address in an argument, injected jump, host-side
exit marker, or process exit code alone does not qualify. Repeat in a fresh
prefix, including a separately built owned variant with a different exit value.

Pinned application oracle, inspected from raw machine code and import table:
entry RVA 0x1000; offsets +0/+5/+8/+9/+11 load 37, add 36, push EAX,
push -1 and CALL through IAT RVA 0x3030 (NTDLL.dll!NtTerminateProcess).
The call must not return to +17 (which deliberately loads failure value 19).
Neither a loader syscall nor arrival at an undispatched gateway passes this test.

Receipts distinguish the diagnostic stop reason from the guest work before it:
- gateway-420: real loader reached its first WoW64 gateway. No service dispatch.
- reserve-435: the first genuine loader memory reservation returned to guest code.
- commit-463: reserve and commit for the same 64 KiB succeeded. Both native
  backing queries and guest RET 24 cleanup are checked separately. The process
  stopped in loader code, not in the application's entrypoint.

The CPU module is optional; build cpu/i386-startup/build-continue.sh without
arguments to recheck the no-service control, or with --heap-service to enable
the bounded single-service adapter. The harness always launches the pinned
owned PE in a fresh temporary prefix. Neither mode runs Steam.

- [loader-5919](loader-5919.json): guarded longer run, three genuine private memory-service returns, then fail-closed at `IMUL` in guest Wine `memset`. Rebuild with `THROTTLE_STARTUP_BUDGET=16384 bash cpu/i386-startup/build-continue.sh --heap-service` in the prepared test checkout before the same Python checker. The default instruction budget is unchanged.
