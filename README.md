# Throttle

![Throttle in Broadway ASCII lettering](docs/images/throttle-broadway-clean.png)

**A Windows x64 launcher for Apple silicon, and a lab for building a native CPU translator.** These are two separate execution paths. The regular launcher runs trusted Windows programs through Wine and Rosetta, with DXMT for Direct3D 11. The experimental path translates or interprets a small set of x64 programs on ARM64 without Rosetta.

The native backend now runs two small, project-owned Windows x64 GUI apps without Rosetta. The first is a tiny Windows editor. Its x64 code opened a Win32 window, handled a paint message, changed the text and saved it. On two runs, macOS independently identified the live process as ARM64 and read back exactly `Throttle editor ready`. [How the bridge works](cpu/gui-fixture/NATIVE-BRIDGE.md) · [First run](qa/gui/ft-x64.json) · [Repeat run](qa/gui/ft-x64-repeat.json)

The second app, [Palette](cpu/gui-fixture-v2/README.md), exercised a different GUI entry point, a paint callback and a Win32 timer, then wrote the exact expected 12 bytes. macOS identified it as an ARM64 process in [two separate runs](qa/gui-v2/README.md) and on a [fresh bridge rebuild](qa/gui-v2/palette-rebuilt.json).

## Development snapshots

![Throttle 0.5 desktop launcher with a completed 1080p stress test](docs/images/throttle-stress-test.jpg)

**Actual 1080p stress run on an Apple M4.** This is the Wine + Rosetta launcher with DXMT and the shader cache enabled, not the native CPU experiment. The panel reports 147.7 Present calls/s, a 17.51 ms p99 interval, and 9.71 ms of shader setup for this run. Present calls are not displayed FPS or input latency. [Raw sample](qa/readme-desktop-stress.json) · [Launcher before testing](docs/images/throttle-launcher.png) · [Workload](bench/scene.cpp)

## Compatibility status

| Workload | Execution path | Observed result |
| --- | --- | --- |
| [Small Win32 editor](cpu/gui-fixture/NATIVE-BRIDGE.md) | Native ARM64 Wine + bounded interpreter | Painted, edited and saved using 25 verified Wine imports. This is not a GUI JIT speed test. |
| [Palette swatch](cpu/gui-fixture-v2/README.md) | Native ARM64 Wine + same bounded interpreter | Verified 22 Wine imports, native window and paint callbacks, and exact host file readback. |
| [Console and startup fixtures](CPU-MILESTONES.md) | Experimental native CPU path | Executed project-owned x64 fixtures, including two ordered startup callbacks before the program entry point. Arbitrary executables and image layouts are not supported. |
| [Windows VS Code](VS-CODE-TEST.md) | Regular launcher, Rosetta, software rendering | An edit and save were verified from macOS. Visible rendering was **not** independently verified. On the native translator, the first startup callback still stops before the editor opens. |
| [Freedoom / Chocolate Doom](bench/game.jsonl) | Regular launcher, Rosetta | Completed the Windows timedemo. The default path uses CPU rendering with SDL Direct3D 9 presentation, not a modern D3D11 game engine. |
| [Windowed 3D scene](bench/scene.cpp) | Regular launcher, DXMT | Rotating geometry, depth testing and twelve shader variants. [Frame records](bench/frames.jsonl) track returned Present calls, not monitor scanout or input latency. |

## How the two paths fit together

```text
Launcher        Windows x64 -> Wine + Rosetta -> macOS
                            -> DXMT for D3D11 -> Metal

CPU experiment  Windows x64 -> ARM64 Wine loader -> Throttle CPU backend
                              <- Win32 imports and callbacks ->
```

Wine supplies the Windows APIs on both paths. The CPU backend handles guest instructions and transfers control across the x64/ARM64 boundary. The small editor test covers both directions: the editor calls Wine to create its window, and Wine calls back into the editor to handle window messages. See [the loader bridge](cpu/arm64ec/BRIDGE.md) for the entry point and [the GUI test gate](qa/gui/README.md) for exactly what counts as a pass.

Next for x64: generalize startup callback execution across independently built programs. VS Code still does not start on the native path.

**32-bit Windows track:** Two [owned i386 executables](cpu/i386-fixture/README.md) now pass in a small native ARM64 host with file-operation shims. An [isolated normal Wine launch](qa/i386-direct/README.md) also reached the native CPU module with the real 32-bit startup context. A [bounded diagnostic](qa/i386-startup/loader-5919.json) executed 5,919 guest loader instructions and completed three real memory-service calls before stopping in initialization. Windows Steam does not run on our native backend yet. Graphics compatibility and near-native frame times are separate milestones.

## Start from source

On an Apple silicon Mac, start in the repository root. The quickest experiment needs Apple command-line developer tools (Clang and make), Python 3 and MinGW-w64 on PATH. With Homebrew, `brew install mingw-w64` supplies the cross-compiler. No Windows installation, Wine download or Rosetta is required for this first test:

```sh
make cpu
```

This compiles nine x64 workloads and ARM64 reference objects and runs the [translator harness](cpu/README.md). It does **not** launch a Windows app. The checked-in source passed 36,864 native comparisons, 4,096 bridge comparisons, 26 rejection checks, and 139 execution checks on an M4 Mac mini.

For the Rosetta-backed launcher, also have working Rosetta, Swift, Homebrew, the Bison 3.8.2 bottle expected by the build scripts, and the `trash` command available. Setup downloads checksum-pinned Wine 11.0 and DXMT 0.81, then builds the local patches. This is a development build, not a bundled or notarized release.

```sh
make setup
make test
./throttle demo
```

For a playable example, run `make game` and then `./throttle play freedoom`. For your own trusted executable, use `./throttle run myapp "/absolute/path/to/App.exe"`. Reuse the same profile name for installation and launch. Profiles keep drives and settings separate; they **do not sandbox host files**. CrossOver is optional and used only as a comparison runtime.

## Inside the project

- [Launcher](Sources/main.swift) and [profiles](profiles/): executable selection, per-app options and isolated settings.
- [Runtime patches](patches/): Wine window integration for DXMT, an optional cache for eligible shader compilations and an SDL presentation workaround.
- [CPU translator](cpu/) and [host-side checks](qa/): instruction handling, Windows calling conventions, startup callbacks, and independent readback or failure controls.
- [Original development guide](https://github.com/DaltonDevedUp/Throttle/blob/f6c4daf436deae6aecc9ab30653e22bfc452560c/README.md): desktop launcher, render paths, and benchmark commands from the initial snapshot.
- [Measurements](PLAN.md) and [performance gates](PERFORMANCE-GATES.md): what each benchmark actually measures, and what evidence would justify a near-native claim. No such claim is made for general applications or games.
