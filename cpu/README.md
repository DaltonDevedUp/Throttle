# Throttle CPU prototype

The experimental executable translates nine small Windows x64 functions into ARM64 at runtime. It runs natively on Apple silicon. Throttle 0.5 continues to launch ordinary applications through Wine 11 and Rosetta. The prototype never receives user executables.

## Run and reproduce

- Run `~/Applications/Throttle/throttle cpu` for the installed native self-test.
- Run `make cpu` from the source tree to build the native translator and run the self-test. Building fixtures needs the macOS command line tools, Python 3 and x86_64-w64-mingw32 GCC and binutils. Executing the compiled helper alone needs neither Wine nor Rosetta.
- Run `make cpu-test` to add a byte-for-byte comparison of all output rows against the Windows executable under the project's Wine runtime. Run `make setup` first on a fresh checkout.
- Run `make cpu-wine` to build the native Wine loader probe. It needs Bison 3, available from the project setup or Homebrew.
- Run `make cpu-bench` for the additional timing comparison. It updates [the measurements](../bench/cpu.json).

## How it works

1. [Build](fixtures.sh) the same nine C workloads with MinGW for Win64 and Clang for native ARM64. Link the x64 objects into a Windows PE executable. [Extract](extract.py) the known function bodies from the linked executable after checking their bytes against the objects. If a compiler update changes the layout or instruction selection, the build or decoder can reject it.
2. [Decode and emit](translator.cpp) a limited set of x86-64 instructions. Map guest integer registers other than RSP to ARM64 registers, validate branch destinations and emit native arithmetic, memory checks and relative branches. Direct calls and backward branches consume a shared execution budget. The optional guest memory argument is read-only. For the array function, the translated RCX value is a byte offset into that region.
3. Publish generated instructions using a single 1 MiB MAP_JIT arena with thread-local write protection and instruction cache invalidation. Exact input bytes, the entry offset and the optional native target offset key a process-local cache. Compiled entry points live only as long as the owning translator. See [Apple's JIT guidance](https://developer.apple.com/documentation/apple-silicon/porting-just-in-time-compilers-to-apple-silicon).
4. [Test](main.cpp) each function on 4,096 deterministic inputs. Compare return values with the native builds. The additional Windows test compares all 36,864 values with the actual x64 program. Neither test establishes correctness for arbitrary x86 programs.

## Scope

The nine workloads cover unsigned motion, reflection, scoring, a bounded array loop, a binary32 motion update, a three-function call chain, recursion, integer register preservation and native calls. Supported encodings include selected register moves, arithmetic, shifts, comparison, CMOVB, short branches, LEA, 32-bit loads, MOVD, MULSS and ADDSS. The translator tracks only the flags required by the accepted adjacent producer and consumer pairs. Floating-point tests cover finite inputs and signed zero with contraction disabled. There is no full MXCSR or SIMD state model. The helper assumes a single thread, a trusted host buffer and a function returning through RAX. It is not a sandbox.

Unsupported areas include general PE loading, arbitrary stack addressing, calls outside the translated region, non-stack guest stores, indirect control flow, system calls, exception dispatch, general host callbacks, self-modifying code, multithreaded memory ordering and AVX. The current Windows test uses Rosetta as a reference. Its translated counterpart does not.

## Calls and stack frames

Only blocks using stack instructions or calls allocate an 8 KiB guest stack. The supported subset includes immediate RSP adjustments, register PUSH and POP except RSP, aligned 64-bit MOV and IMUL with RSP-relative operands, direct CALL rel32 and RET. A call requires 16-byte alignment and 32 bytes of caller-provided home space. Locals and home slots are accessible within the checked frame. Return slots are reserved.

The translator stores a guest byte offset for each return and keeps a separate record of the expected offset and caller frame. RET checks both frame balance and the saved offset before dispatching to a validated continuation. Guest values never supply native branch addresses. Fault codes distinguish exhausted execution budget (1), input bounds (2), stack bounds or calling convention (3) and invalid returns (4).

The [nested test](nested.c) enters after two helper functions. The [recursive test](recur.c) uses 64 bytes per call with the current compiler. It completes 127 calls and reports stack exhaustion at 128. These are fixture-specific limits. The self-test also exercises malformed instructions, invalid entry points and fuel exhaustion.

## Integer register preservation

The translator maps RBX, RBP, RSI, RDI and R12–R15 to x19–x26. It saves only the host register pairs a block touches, initializes the mapped guest registers to zero once per entry and restores the host pairs on every exit. Guest functions execute their own save and restore instructions. RSP remains a checked offset. Nonvolatile XMM state and general frame-pointer addressing remain unsupported under the [Win64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170).

The [Windows test](preserve.c) keeps eight values live across a helper that clears every mapped register between compiler-generated saves and restores. The [ARM64 probe](hostcheck.S) seeds host registers with distinct values and checks preservation after normal execution and budget exhaustion.

## Native callback test

The host can bind one in-region direct CALL destination per block by passing its byte offset to compile and a trusted function to run. The callback receives four unsigned 64-bit arguments and returns one unsigned 64-bit result. It must not throw. The host function pointer stays in private per-run state. Compiled blocks can be reused with a different function. Missing or unexpected bindings fail before guest execution.

The [bridge workload](bridge.c) calls the same helper twice, feeding the first result into the second. For each of 4,096 inputs we compare ordinary translation with a run that calls native ARM64 code twice. The stub saves guest registers and execution state, moves arguments into x0 through x3 and returns through the checked guest dispatcher. Each call consumes one budget unit. A separate assembly callback clears temporary registers to exercise the restoration path.

This test runs inside the standalone helper. It does not load Wine, resolve imports, pass guest pointers or support exceptions across the boundary. The execution budget cannot interrupt a running native callback.

## ARM64 Wine loader probe

[The build script](../scripts/armwine.sh) verifies the Wine 11.0 source archive and builds the Unix loader, server and ntdll for ARM64 in a separate directory under .runtime/armwine. It uses the native linker's segment and page-zero defaults. The low-address settings in the original loader caused macOS to terminate it at launch on this Mac. The resulting default 4 GiB page-zero reservation needs review before loading Windows images.

[The test patch](../patches/wine11-arm-probe.patch) adds a build-only command to Wine's Unix ntdll. During command-line handling it loads [the probe](wine-probe.cpp) from the build tree. The probe checks that macOS reports native execution and runs the translated x64 bridge 4,096 times. Wine calls its Unix implementation of NtQuerySystemTime twice per iteration. The test verifies each argument, the first return value passed to the second call, the final result including the caller's saved local, and the total of 8,192 calls.

The command exits before Wine initializes Windows memory, starts a Windows thread or loads a PE executable. The server is checked for architecture and version only. This experiment uses no Windows prefix from the launcher. It validates native callbacks during loader startup. Game compatibility, Windows system call dispatch and ARM64EC integration remain untested.

## ARM64 Windows console test

Run `make cpu-pe` from the project root. The [build script](../scripts/arm-pe.sh) downloads and verifies Wine 11.0 and the macOS LLVM-MinGW toolchain, then builds native ARM64 loader and server binaries, Unix ntdll, NLS tables and four ARM64 Windows DLLs. It needs the macOS command line tools, Python 3 and Bison 3. Keep about 2 GiB free for the first build. Outputs are cached under `.runtime/armwine/pe-*` with a dedicated prefix.

The [console fixture](arm-smoke.c) is a freestanding PE32+ image with a Windows entry point. The [checker](../scripts/check-arm-pe.py) verifies the PE machine types, launches four separate processes and checks each eight-byte response and exit code 73. Three inputs exercise integer boundaries and one is random. The code runs through ReadFile, WriteFile and ExitProcess. This program uses ARM64 instructions directly. The x64 translator is still tested separately.

The [Wine patch](../patches/wine11-arm-pe.patch) is specific to these rebuilt components.

- The Apple loader keeps its default low-address reservation. The test moves Wine shared data to `0x707ffe0000` and lets Wine place the first thread block above 4 GiB. Code expecting shared data at `0x7ffe0000` will need a compatibility solution.
- The test reserves x28 for the Windows thread environment block after observing x18 become zero on this Mac. All Windows test components must be compiled with `-ffixed-x28`. Ordinary Windows ARM64 programs can use x28 for other purposes.
- A wrapper adapts the ninth and tenth arguments of NtMapViewOfSection to Darwin stack packing. Other system calls with stack arguments need independent checks.
- The executable uses 64 KiB section and file alignment. LLD warns about custom alignment. Ordinary 4 KiB sections previously caused a protection error on this 16 KiB host.
- The test stages only the required DLLs. Wine reports a missing wineboot.exe and a failed memory placement attempt before continuing. Inspect startup.log in the build directory. A complete Wine prefix, general Windows ABI compatibility, multiple threads and graphics remain outside this test.

## First performance measurement

These measurements predate stack support and cover only the array loop.

The same 64-element array stays hot in memory. Each trial calls the function 100,000 times, passing the previous result into the next call. There is one warmup and seven measured trials per path. The ARM64 tests alternate order. Windows runs separately and times calls inside the Windows process. Startup and translation are excluded. Native Clang can vectorize, while the x64 input is intentionally scalar. The JIT includes bounds and loop checks. These workloads do not predict game FPS.

| Path | Median ns per call |
|---|---:|
| Native Clang ARM64 | 7.22 |
| Windows x64 through Wine and Rosetta | 17.98 |
| Throttle ARM64 JIT | 25.30 |

[Initial JIT median](../bench/cpu-before.json) was 33.10 ns. Moving the exclusive read limit to the prologue and sharing a guard at the loop head reduced it by 23.6%. The checksum remained c4e9ec279f414760. The optimized JIT still takes about 41% longer than the Windows reference on this test.

## Integration gates

Next move the x64 callback test into an initialized Windows process. General flags, exception state and explicit code invalidation remain open. Wine 11 [loads an emulator module](https://github.com/wine-mirror/wine/blob/wine-11.0/dlls/ntdll/loader.c) and [binds simulation, memory, process and thread callbacks](https://github.com/wine-mirror/wine/blob/wine-11.0/dlls/ntdll/signal_arm64ec.c). The helper does not implement that interface. Follow the [ARM64EC ABI](https://learn.microsoft.com/en-us/windows/arm/arm64ec-abi) for interoperation. Keep the current launcher independent until these tests pass.
