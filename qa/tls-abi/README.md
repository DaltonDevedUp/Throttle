# Native ABI audit: owned TLS fixture

Disassembled the linked AArch64 PE `xtajit64.dll` from the isolated
`verification.tls.rI5Ij8bp` prefix, not just generated source.
SHA-256: e04400c1b2a0656c42402ef4d08a34fd125be75f054e9ea58adceeb86cc7d67d.

Inspect this build with `xcrun llvm-objdump -p DLL` and
`xcrun llvm-objdump -d DLL`.

| Location | Observed behavior |
|---|---|
| ExitToX64 RVA 0x10110 | Subtracts 0x90 (144) from SP, maintaining 16-byte alignment. |
| RVA 0x10138 | Saves x9 and native LR x30, latter at SP+0x88. |
| RVAs 0x10140–0x1014c | Calls ec_exit, restores saved x30, adds exactly 0x90 to SP, and executes native RET. |
| ec_exit and ec_run | Tail-branches to ec_run; return epilogue unwinds the frame and restores x19–x22, x25–x27 and its x30. |

The wrapper uses the native saved LR, not a pointer returned by the guest VM.
This establishes static normal-return stack/link behavior of that binary only.
It does not measure preservation of all native/EC registers across downstream
calls, SIMD state, exception unwind, or callbacks with non-void return values.
For those, use an owned native caller fixture that seeds ABI-preserved register
sentinels and checks them alongside exact pre/post SP, then verify ordered
callback markers before the owned x64 entry point from outside Wine.
