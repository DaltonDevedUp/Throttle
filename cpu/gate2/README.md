# Bounded whole-PE experiment (not Wine ARM64EC)

Run `make cpu-gate2-fixture` on the native ARM64 Mac. The target needs the
existing private AArch64 Wine 11 bootstrap and the MinGW GCC toolchain for a
clean build of the audited console fixture. No installed app or prefix changes.

The launcher passes an unchanged disk PE (AMD64 PE32+, regular 4 KiB sections,
512-byte file alignment) to a private ARM64 Wine host. A bundled native unixlib
parses and maps the PE into guest-only storage, reads its normal import table,
and begins decoding at the PE header's entry RVA. It executes limited x64
control flow, stack and memory operations in software and lowers generic
decoded integer XOR, multiply and add operations through Throttle's existing
ARM64 JIT. No fixture arithmetic constants or algorithm are duplicated in
the loader. Resolved KERNEL32 stdio/exit imports yield to actual Wine ARM64
Win32 calls in the same native process. The original test PE is not rewritten,
and no guest machine code is executed as host x86 code.

The controlled fixture accepts one eight-byte little-endian input, writes one
eight-byte output, exits 73, and exits 75 on a short read. The external verifier
checks file identity, architecture/module mappings and a Windows ReadFile wait,
normal and counterfactual arithmetic (changes a real x64 immediate in a separate
copy), and failed execution without the native translator. Wine may log that
wineboot.exe is absent: this intentionally minimal and separate prefix does not
have the normal service/bootstrap payload.

This does NOT register the AMD64 PE as Wine's main process image, use
ARM64EC callbacks or implement/generalize the Windows loader. The fixtures
use no CRT/TLS, unwinding, guest native DLLs, threads, general function calls,
exceptions, SIMD, GUI or graphics. Decoding covers selected MOV, LEA, PUSH,
ADD/SUB/CMP, TEST, XOR, IMUL-immediate, short JE/JNE/JMP and indirect
IAT CALL forms; it does not implement the complete encodings or flags. Only four named KERNEL32 imports and
bounded synchronous stdio are supported. Invalid/unsupported configurations
must fail rather than switching to Rosetta or another emulator. Never run
arbitrary executables using this experiment; its file reader and decoder are
not a security sandbox.

`scripts/gate2.sh stock-wine` invokes the pinned test Wine directly on the
same x64 PE; the ARM64-only build cannot load it. Upstream Wine 11's
`dlls/xtajit64/cpu.c` contains stub implementations of BeginSimulation,
DispatchJump, RetToEntryThunk and ExitToX64; the ARM64EC path itself is a
separate workstream. This experiment does not make ordinary Wine x64 launch or
retail games pass.

## Remaining ARM64EC work

A normal launch requires an isolated Wine aarch64/ARM64EC runtime that can map
PE sections with Darwin's page granularity, a native ARM64EC-aware loader
and ntdll/kernelbase stack/TEB transitions, and a real xtajit64 implementation.
The existing JIT only accepts bounded integer blocks; it needs resumable guest
register/flag/memory state and ABI-correct x64↔ARM64EC transitions. First prove
Win32 calls and exception/re-entry behavior on this fixture via the standard
Wine launcher, then advance to independent application and graphics fixtures.
Keep standard launch rejection as the baseline until those checks pass.
