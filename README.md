# Throttle 0.5

Native Apple silicon launcher for trusted x64 Windows executables. The local runtime combines Wine 11.0, Rosetta and DXMT 0.81 for Direct3D 11. Only the separate reference benchmark needs CrossOver.

## Run

From this directory on the development Mac, the launcher and dependencies are already built.

```sh
./throttle version
./throttle demo
./throttle run verify bench/smoke.exe "Throttle test"
./throttle run verify bench/probe.exe
./throttle run mygame "/absolute/path/to/Game.exe"
```

Use the same profile for an installer and its game. Profiles live in .prefixes/PROFILE, including saves, registry and drive_c. The first launch creates Windows files and may take several seconds. Programs start in their own directory. Arguments after the executable pass through unchanged. Set THROTTLE_DEBUG=+loaddll for loader diagnostics.

Only run trusted software. Profiles separate settings but Windows programs can access host files with your permissions. Each new profile uses roughly 340 MB here before installing apps.

## Rebuild

Requires macOS on Apple silicon with working x86-64 translation, Swift command line tools, Homebrew (Bison 3.8.2), Python 3, make and x86_64-w64-mingw32-g++. Run `make setup` then `make test`. Setup downloads pinned [Wine](https://github.com/Gcenx/macOS_Wine_builds/releases/tag/11.0_1) and [DXMT](https://github.com/3Shain/dxmt/releases/tag/v0.81) archives, verifies SHA-256 checksums on download and stages the x64 DLLs and Unix bridge inside the local Wine tree. Existing installations are reused. This modified tree is for local development only.

The tests cover profile validation, missing files, argument passing, guest exit status, synchronization, Windows file I/O and D3D11 pixel readback. The optional game benchmark covers a single Windows timedemo.

[Engineering plan](PLAN.md) · [Probe source](bench/probe.cpp) · [Throttle results](bench/throttle.jsonl)

## Windowed rendering

Run `./throttle demo` for a 360-frame 960×540 D3D11 scene with a rotating 3D mesh, depth testing, twelve pixel shaders and sync interval 1. Use `./throttle demo prewarm` to prepare all variants before playback. Both commands print raw JSON. Escape or closing the window aborts a trial.

The [driver build](scripts/driver.sh) takes the [Wine 11 source](https://dl.winehq.org/wine/source/11.0/), applies the [Throttle patch](patches/wine11-dxmt.patch), then compiles and locally signs the Mac window driver. The patch exports five entry points and creates a Metal-compatible view for top-level windows on demand. Its structure layout is specific to Wine 11.0 and DXMT 0.81. Revalidate before upgrading either. Child windows, fullscreen switching, resizing and commercial games remain unverified.

Run `python3 scripts/frames.py` to summarize the [recorded trials](bench/frames.jsonl). Use `make frames` to repeat ten windowed runs and replace the data after validation. The benchmark measures CPU-side time between Present returns. Display scanout, GPU time and input latency require separate instrumentation.

## Windows game test

The optional `make game` target installs the [Chocolate Doom 3.1.1 Windows x64 release](https://github.com/chocolate-doom/chocolate-doom/releases/tag/chocolate-doom-3.1.1) and [Freedoom 0.13.0](https://github.com/freedoom/freedoom/releases/tag/v0.13.0) in .runtime/game. The setup script verifies the archive hashes before extraction. The game data hash pins the initial download. Both packages retain their own licenses.

Run `./throttle play freedoom` for interactive play in a 960 × 720 window. The [profile](profiles/freedoom.json) requests SDL's Direct3D 9 renderer because DXMT 0.81 rejects SDL's SetRotation call on this Mac. The game uses CPU rendering and SDL presentation. It does not exercise a modern D3D11 game engine.

For another game, add profiles/NAME.json and use `./throttle run NAME /path/to/Game.exe`. The filename must match the profile's executable. Arguments in the JSON array precede command-line arguments. Optional sdlRenderer values are direct3d, direct3d11, opengl or software. Games that do not use SDL may ignore this setting.

Run `make compare` with CrossOver installed for the automated comparison. This creates and removes a dedicated Windows 10 x64 bottle, runs a warmup and three alternating pairs and replaces bench/game.jsonl after a successful run. The timedemo disables sound and mouse input. Its FPS measures replay throughput. Each result must contain the expected 2,664 game ticks because the engine reports a successful timedemo through its error exit path.

## GPU timing

Run `make gpu` for a 90-frame presentation pass followed by a separate offscreen pass. The second pass uses D3D11 timestamp pairs around the render commands, checks the frequency and disjoint flag, and collects results after readback. Results are saved to bench/gpu.json. Timing includes driver and synchronization effects. It cannot establish hardware occupancy or display latency.

## Throttle 0.4 desktop

Open ~/Applications/Throttle/Throttle.app on this development Mac. Keep the launcher inside its folder with throttle, profiles, bench and .runtime. The installed copy uses its own .prefixes and writes the most recent launch output to .runtime/desktop.log. Closing or moving a running game is independent of the launcher window. Choose only trusted executables. A new profile creates a Windows drive that may use about 340 MB.

The source build lives separately in Documents. Use `make desktop` to build there. On this Mac, launching the CLI from the GUI in Documents stalled, so use the installed copy. The launcher is signed locally for development only. A later build must be deployed separately and preserve .prefixes and game saves.

Use `./throttle play freedoom dx11` for experimental Metal presentation and `./throttle play freedoom` for the faster Direct3D 9 default. The two modes share the Wine prefix, but the game can write files relative to its separate installation directories. The DX11 copy uses [SDL 2.32.8](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.8) with the [identity rotation workaround](patches/sdl2-identity.patch). No global renderer changes are applied to other games.

`make check11` needs CMake, Ninja and MinGW-w64. It checks that the original SDL renderer fails at SetRotation, then requires the patched renderer to present at two sizes and complete the replay with D3D11 and WineMetal loaded. The expected E_NOTIMPL diagnostic remains in the log. See [results](bench/rotation.json). Run `make clean-build` after compiling to clear expendable archives and SDL compiler directories. This keeps the installed games, profiles, source patches and results. Rebuilding can require downloads.

## Throttle 0.5 shader cache and 1080p stress test

The installed desktop launcher has a Benchmark button. The Shader cache switch applies to that workload. Run it twice to see a warm cache. The first run compiles and stores shaders and can take longer. The CLI equivalent is `./throttle stress on` or `./throttle stress off`. Each interactive run captures 360 intervals. Turn caching on for a tested executable by adding `"shaderCache": true` to its profile. Other applications keep caching off by default.

[The compiler patch](patches/throttle-cache.h) is built into Wine 11's x64 d3dcompiler_47.dll. It caches successful warning-free D3DCompile calls with unnamed sources, a main entry point, no macros, include callbacks or directives, shader model 5 vertex or pixel targets, error and result output pointers, and only optimization-level flags. Ineligible calls take Wine's regular path. This does not affect precompiled game assets, D3DCompile2 callers or Metal pipeline compilation. Each prefix uses at most 1,024 main records of 64 KiB plus headers under drive_c/Throttle-HLSL-wine11-v1. Input keys include source bytes, flags and stage. Bytecode checksums detect corruption. Cache data shares the trust boundary of the Windows profile. Bump the cache namespace if the underlying compiler changes.

Run `make test` for core regression checks and `make stress` for five alternating pairs after warmups. The optional `python3 scripts/stress.py --crossover` includes a temporary CrossOver DXMT bottle on a Mac with a working CrossOver launch configuration. The stress scene renders 288 animated meshes to a 1920 × 1080 backbuffer in a 1152 × 648 window. Present uses interval zero. The displayed rate counts returned Present calls, which may exceed visible frame rate. The p99 measures host intervals. Shader setup includes the vertex shader, input layout and twelve pixel shader compilations.

The app in ~/Applications/Throttle was updated in place with the previous binaries retained under .runtime/previous-0.4. Both versions use the same installed profiles. The source workspace has separate test profiles.

## Native CPU translation experiment

Run `./throttle cpu` after `make cpu` or use `~/Applications/Throttle/throttle cpu` on the development Mac. This exercises a separate x64-to-ARM64 translator against nine compiled workloads, including nested calls, register preservation, recursion and a native callback. Normal Windows game launches still use Rosetta. See the [CPU implementation, test coverage and timings](cpu/README.md).

Run `make cpu-wine` to build and test the isolated ARM64 Wine loader. It calls Wine’s native time function from translated x64 code before Windows initialization. The installed launcher stays separate.

Run `make cpu-pe` to compile and launch a purpose-built ARM64 Windows console program in a separate minimal Wine prefix. It reads and writes binary data through Windows handles. The [test limitations](cpu/README.md#arm64-windows-console-test) matter for third-party binaries.
