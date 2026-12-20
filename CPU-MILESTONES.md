# Throttle CPU milestones

Goal: run a standard x64 Windows executable using Throttle’s native Apple Silicon translator, with no silent Rosetta fallback. The supported launcher and the experimental CPU work remain separate.

| Gate | Acceptance test |
| --- | --- |
| 1. Initialized process | An owned ARM64 Windows console fixture loads under native ARM64 Wine, reaches its own entry point, then calls the Throttle JIT on a bounded x64 routine. macOS supplies fresh inputs, checks every output and exit status, identifies the live process as ARM64, and verifies the routine cannot silently fall back if the JIT path is blocked. |
| 2. Standard x64 PE | An unmodified x64 console fixture loads through Wine’s emulation interface with no Rosetta. Check Windows imports, the Win64 calling convention, alignment, register preservation, arguments and memory access. |
| 3. Compatibility | Add threads, synchronization, exception handling and unwinding, and executable-memory lifecycle tests. Fail cleanly on unsupported guest code. |
| 4. Graphics and inputs | Run an owned windowed Direct3D 11 test with correct pixel readback and presentation, verified audio output and controller input, save/reload, and a soak test. Confirm the whole tested process path remains native ARM64 on the host. |
| 5. Performance | Only after correctness, compare matched cold/warm scenarios with the Rosetta reference in [PLAN.md](PLAN.md). Report p99 frame time, startup, memory and regressions, not just average FPS. |

References: [Wine’s ARM64EC loader](https://github.com/wine-mirror/wine/blob/wine-11.0/dlls/ntdll/signal_arm64ec.c), [Microsoft ARM64EC ABI](https://learn.microsoft.com/en-us/windows/arm/arm64ec-abi), [Apple Silicon JIT guidance](https://developer.apple.com/documentation/apple-silicon/porting-just-in-time-compilers-to-apple-silicon).

Update this file with observed evidence and exact commands when a gate passes. A mixed ARM64 Windows fixture with an embedded x64 routine is not an unmodified x64 executable; its pass closes only gate 1.

## 2026-12-20: Gate 1 passed

The project-owned ARM64 Windows console process calls a Wine Unix test module from its own entry point. That module runs one embedded x64 motion routine through Throttle’s ARM64 JIT. A macOS program generated the inputs and independently checked 1,028 outputs, including 1,024 random cases. macOS sampled the live process as ARM64 with the translator module mapped and the process waiting for Windows input. Both controls (disabled bridge and missing native translator) exited without producing a result.

Run `make cpu-postinit` to build and repeat the external verification. See [the host evidence](qa/postinit-host-evidence.json). This is an isolated console fixture with a minimal Wine runtime, not a general x64 loader. The installed desktop launcher is unchanged.

## 2026-12-20: Gate 2 fixture passed; normal Wine x64 launch remains open

A narrow loader hosted by native ARM64 Wine ran the unchanged MinGW x64 Windows console EXE from its real PE entry, resolving its four console imports to Wine’s Win32 APIs. The bounded decoder handles control flow and the Throttle JIT handles selected arithmetic. Host QA verified the live ARM64 process, input/output and exit status, and confirmed both the no-translator test and an arithmetic counterfactual using a separate fixture copy.

Reproduce with `make cpu-gate2-fixture`. See [fixture evidence](qa/gate2-fixture-evidence.json), [direct Wine baseline](qa/gate2-stock-evidence.json), and [loader scope](cpu/gate2/README.md). The same PE passes the Rosetta reference but fails when passed directly to this native Wine build. The installed launcher and working Rosetta path were not changed.

**Blocker at this checkpoint:** implement the Wine ARM64EC emulation integration, then retest direct Wine launch with the same frozen fixture. The test-only loader is not that interface.

## 2026-12-20: Gate 2 direct-launch fixture passed

The isolated Darwin Wine 11.10 ARM64X build launches the unchanged AMD64 PE as its primary image. Wine hands the mapped entry to Throttle through ExitToX64, and Throttle's bounded decoder and ARM64 JIT execute the fixture's arithmetic. The host supplied fresh input and compared exact bytes and exit status. macOS independently sampled that x64-named process as native ARM64 with the Throttle sidecar mapped while it waited for Windows input.

See [four independently observed direct launches](qa/ec-direct-darwin-positives.json), [emulation-off control](qa/ec-direct-darwin-off.json), [missing-sidecar control](qa/ec-direct-darwin-hook-no-sidecar.json), and [bridge scope](cpu/arm64ec/BRIDGE.md). The bootstrap and integration are under `scripts/darwin-ec-bootstrap.sh` and `scripts/darwin-ec-integrate.sh`. The production launcher was not changed.

This closes the direct-launch smoke test for one known binary. It does not establish the full Win64 ABI or ordinary x64 app support: the adapter verifies this fixture's entry bytes and supports only its bounded instructions and standard handles. Next, test a second independently compiled x64 fixture and validate the calling convention beyond the first entry point before attempting threads, exceptions, or games.

### Native VS Code readiness checkpoint

The actual Windows app now loads its ordinary startup imports and reaches the native emulator at its first TLS startup callback. It does not reach main. See [VS Code native follow-up](VS-CODE-TEST.md#native-translator-follow-up) for evidence and the next compatibility test.

### Second executable: TLS callback returned to Wine

The independent AMD64 fixture in `cpu/tls-fixture/` has a linker-registered process-attach callback and a separate main entry. Throttle decoded and executed the callback, updated the shared marker, returned to Wine, and then executed main. Two fresh randomized positive runs produced the exact output and exit 73. macOS sampled the live process as native ARM64 with the emulator mapped. Short input exited 75 and the emulation-off control exited 53. See `qa/tls/verified-positive-*.json` and `qa/tls/verify.py`.

The [fresh VS Code retest](qa/tls/vscode-retest.json) still failed before main with exit 87 at the first startup callback. The new implementation supports the owned fixture, not arbitrary callbacks or the full Win64 ABI. Next generalize callback entry/return across compiler output and multiple linked callbacks, then verify a real GUI workload with no fallback. The near-native quality bar is defined in [PERFORMANCE-GATES.md](PERFORMANCE-GATES.md).

### Third executable: ordered callbacks with shifted PE layout

The isolated native Wine bridge now derives the text, image, import table, callback and entry layout from audited PE manifests for the three project-owned fixtures. The reproducible canonical v2 PE uses callbacks at RVAs 0x2000 and 0x2014, then main at 0x2033. Independent host tests observed both returns in order (marker 11, then 23), the native ARM64 macOS process, exact output for two random inputs, and exit 73. Original v1 passed on the same rebuilt runtime. With emulation off, no callback ran; with the isolated sidecar removed, the first callback did not complete and main did not run. See [QA receipts](qa/tls/README.md).

A valid v2 build with preferred base 0x180000000 still stops in the Darwin Wine loader before translation. The canonical test passed at preferred base 0x140000000; this does not establish arbitrary-base image loading, general TLS support or app compatibility.

The [small GUI fixture](cpu/gui-fixture/README.md) paints a Win32 editor window, edits an EDIT control, saves, and checks the exact file from macOS. Its x64 Wine/Rosetta reference passed. Its native translator acceptance test remains separate.

The native GUI diagnostic first failed on missing USER32 in its minimal prefix. With the already-built GUI libraries staged privately, Wine reached the GUI fixture's actual x64 entry at VA 0x14000124B. The experimental translator rejected it with `STATUS_NOT_SUPPORTED` (exit 87) before any window or save. The next gate is enough generalized Win64 import and callback support for this owned GUI fixture, not just removing its current eligibility check.

### First native GUI fixture passed

On the M4, the unchanged project-owned Windows x64 editor ran in Throttle's experimental ARM64 Wine runtime without Rosetta. The bounded interpreter executed its guest code, verified 25 real Wine imports, received a real WM_PAINT callback through Wine and the macOS driver, edited the Win32 control, and saved. Two independent runs observed a live native ARM64 editor process, exit 0, and the exact 21 bytes `Throttle editor ready` via macOS file readback.

[Reproduction and scope](cpu/gui-fixture/NATIVE-BRIDGE.md), [first QA receipt](qa/gui/ft-x64.json), [repeat QA receipt](qa/gui/ft-x64-repeat.json). The shipped app and working Rosetta setup remain unchanged. This is one small editor running on the interpreter, not a GUI JIT performance claim, coverage of arbitrary Win32 callbacks, or a pass for VS Code or games.

### Second native GUI fixture passed

The separate [Palette fixture](cpu/gui-fixture-v2/README.md) is a conventional MinGW x64 PE with a different entry point, callback layout, and import set from the editor. The experimental bridge now derives both pinned fixtures’ entry/callback bounds and IAT layout from the PE metadata. It verifies the mapped code/data and Wine import targets before dispatch. No guest RVAs specific to Palette are handwritten into the bridge.

Two fresh runs and one independent rebuild/run observed a named live ARM64 child, the expected window title at the macOS driver, a real paint callback, 22 verified Wine imports, exit zero, and exact 12-byte host readback of `palette:blue`. The same binary previously failed on the old bridge without paint or output; stock and emulation-off controls also produced no result. The editor and ordered thread-local-storage callback regression still pass. The GUI interpreter is inside the PE bridge, not dependent on the optional Unix sidecar.

[Evidence and local reproduction](qa/gui-v2/README.md) · [Run A](qa/gui-v2/palette-a.json) · [Run B](qa/gui-v2/palette-b.json) · [Fresh rebuild](qa/gui-v2/palette-rebuilt.json). This is two owned hash-pinned GUI fixtures, not arbitrary Win32 executables, a visual pixel or physical input test, a GUI JIT, or a performance pass. The installed Throttle app and baseline runtime remain unchanged.

### First 32-bit x86 hosted fixtures

The first two [owned i386 PE32 executables](cpu/i386-fixture/README.md), one assembled and one C-compiled, executed their actual guest instruction bytes in the new bounded interpreter on native Darwin ARM64, with no Rosetta. Both passed six harness checks: four exact file results (including wraparound), and short/missing-input runs that wrote no output. The decoder also passed 2,400 arithmetic and flag comparisons and 1,024 branch comparisons. These are test harness results, not a general PE loader, performance measurement, or a pass for Steam.

The host currently supplies five Win32-style import shims backed by local file operations. It does not boot the guest through Wine or exercise normal WoW64 syscalls. After clearing disk space, [independent QA](qa/i386/receipt.json) passed six exact-file comparisons and two engine-disabled controls. The host was observed live as native ARM64 in all eight runs; both controls produced no output. The next [Wine gate](cpu/i386-bridge/WINE-NEXT.md) is to launch an owned i386 PE through Wine's normal 32-bit startup path and independently verify guest entry and exit. The installed app was not changed.

### Hosted i386 with real Win32 calls

The native ARM64 Wine loader now runs a small **ARM64 Windows host** that embeds the pinned i386 guest image. The shared interpreter executes the 32-bit instructions; the host dispatches five imports to real Wine Win32 APIs. Both PE32 fixtures passed three exact file cases and one missing-input control each. See the [Wine-hosted evidence](qa/i386/wine-host-receipt.json) and [test command](cpu/i386-bridge/wine-test.sh). Wine still launches the ARM64 host rather than the i386 guest directly: this does not close the [normal WoW64 gate](cpu/i386-bridge/WINE-NEXT.md) or run Steam.

### Direct i386 startup reaches the translator

An [isolated ARM64 Wine + WoW64 build](cpu/i386-runtime/build.py) now takes the owned, unchanged i386 PE32 directly as Wine's executable argument. In the pinned Darwin runtime, an i386 mapping at the executable's preferred guest address lives inside a separate host address window. The isolated server fix compares that exact mapping correctly and still reports other address mismatches.

The native control returned expected bytes and exit 73. A launch without the CPU module failed at missing `xtajit.dll`; with the module, Wine reached genuine `BTCpuProcessInit`. A second diagnostic independently reached `BTCpuSimulate` and read Wine's actual i386 startup context before any guest instruction. macOS identified all four live processes as ARM64. [Verification commands and scope](qa/i386-direct/README.md) · [Normalized receipts](qa/i386-direct/receipt.json).

A third diagnostic advances through nine actual i386 instructions in Wine’s `LdrInitializeThunk` prologue, using the shared decoder for eight instructions and explicit NOP handling for one. Independent QA checks the pinned loader bytes, instruction pointers, stack and frame pointers, and data-register transitions. It deliberately stops before the first `CALL loader_init` with exit 97. It has not reached the i386 application's entry point or exercised a guest syscall. Steam does not start on this path.


### Native i386 loader calls through Wine

In the guarded diagnostic, the exact owned PE32 entered Wine's normal i386 loader, executed 5,919 genuine guest instructions on a live ARM64 macOS process, and resumed guest code after three real `NtAllocateVirtualMemory` calls. The first two reserved and committed the same private 64 KiB heap region; the third committed a separate 24 KiB private region. Host queries validated real read/write backing, and QA verified the actual guest `RET 24` after each return. No executable allocation, fallback, or fabricated syscall result was used.

[Normalized run receipt](qa/i386-startup/loader-5919.json) · [Independent checker and test limits](qa/i386-startup/README.md). The current instruction boundary is `IMUL` inside the guest Wine `memset` routine, before the application's entry point. This is still an isolated startup diagnostic, not a Steam test or an i386 application exit.
