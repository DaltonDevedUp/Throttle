# Owned-fixture ARM64EC adapter

The emulator prototype is restricted to two frozen, freestanding x64 console tests and standard process handles. It does not support general Windows executables. All other projects and apps are untouched.

- `make_xtajit.py STOCK_CPU_C OUTPUT_C` generates a copy of Wine's stock module with a BeginSimulation CPU-area adapter and an ExitToX64 register capture. The adapter reads the loader's mapped code and resolved slot addresses from the primary image, verifies the exact audited entry bytes and handles only its bounded instruction/API subset. Defined guest memory access uses a private shadow stack, not the native process stack. It does not implement resuming another arbitrary guest PC, general x64 callbacks, unwind, or other guest DLLs. Keep x28 reserved in the Darwin build.
- The Unix library receives the actual bytes/entry/registers, not a fixture path. `live_vm.py` reuses Gate 2's instruction engine, generated against hash-pinned fixtures. No game process, external process attachment or changed guest file is involved.
- `build-components.sh native-smoke` builds the Wine Unix module, exercises synthetic context acceptance/rejection (not a Wine direct launch), and runs an independent native ARM64 PE test that executes a word-for-word Throttle JIT block inside Wine with W^X code pages. The latter is not AMD64 Wine dispatch.
- Optional `pejit.py` + `smoke.cpp`: full translator cross-compiled experiment, not part of direct bridge. The minimal Wine test installation lacks the ARM64 UCRT; building this executable did not verify runtime support.


## Owned process-attach callback

The second fixture at `cpu/tls-fixture/tls-check.exe` contains a 20-byte x64 loader callback and a 198-byte guest entry. An exact 218-byte code match is required on every fresh dispatch, and the bridge refuses any other starting RVA. The sidecar runs the callback's decrement, branch, load, addition, store and return instructions on real ARM64EC input register values and a private guest stack. At its RET the saved x64 return slot must still match the native link register. The adapter commits only the fixture's four-byte marker to its mapped data and returns via the original native SP and LR. The callback has void return type and no floating-point or nonvolatile-register effects. BeginSimulation never uses this callback return route. Main reads its marker from the mapped image; entry without the attach effect returns 76. This is not generalized TLS support for foreign applications. Independent evidence belongs in `qa/tls/`; `probe_tls_vm.py` is synthetic only.

## Different layout and two loader callbacks

The build now generates matching C and C++ profile tables from three hash-pinned PE files. It reads each PE's entry, image size, text and IAT offsets, and walks the TLS callback array. Only the test marker location and the exact audited code range length are explicit. The third fixture moves code to RVA 0x2000, the marker to 0xa000, and exercises loader entry at 0x2000, 0x2014, then 0x2033. Its second callback only advances the marker if the first callback's update is visible. No additional callback sequencing code exists in the adapter: Wine still invokes each callback.
