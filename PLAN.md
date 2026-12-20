# Throttle — Windows games on Apple silicon
Research and engineering plan · 19 December 2026

**Decision.** Build a Wine-based runtime with changes inside the Direct3D 11 to Metal path. Start with offline, 64-bit Windows games on an M4 with 16 GB. The first product promise is smoother play through scenes that usually stutter. Keep the project experimental until we can demonstrate an advantage over a tuned CrossOver installation.

## What we can reuse

| Finding | Engineering consequence |
|---|---|
| [Whisky](https://github.com/Whisky-App/Whisky) is an archived SwiftUI wrapper. | Build a thin native client after validating the runtime. Maintain reproducible engine builds independently. |
| [Wine 11](https://www.winehq.org/news/2026011301) completed the new WoW64 architecture. | Pin Wine for Win32, files, registry, threads, input and audio. Start with x64. Test 32-bit helper processes separately before supporting launchers. |
| [CrossOver 26](https://support.codeweavers.com/miscellanous/advanced-settings-in-crossover-mac-26) already selects graphics engines by game and offers MSync. | Compare against Auto and the best stable manual configuration. Backend selection alone provides no credible performance advantage. |
| [Apple](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment/) limits general-purpose Rosetta availability to macOS 27. [CodeWeavers](https://www.codeweavers.com/blog/mjohnson/2026/7/31/crossover-preview-the-right-to-bear-arm64-on-mac) demonstrated custom FEX on macOS in July. [Upstream FEX](https://github.com/FEX-Emu/FEX) targets Linux. | Use x86-64 Wine under Rosetta as a temporary reference. Investigate a reproducible Darwin CPU translator immediately. Do not assume CodeWeavers' build is available for reuse. |
| [DXMT](https://github.com/3Shain/dxmt) implements D3D10/11 on Metal and [requires specific Wine driver exports](https://github.com/3Shain/dxmt/wiki/Device-System-Runtime-Specifications). | Pin and test Wine and DXMT together. Verify driver symbols, architecture and device creation before game testing. |
| [Apple GPTK 4](https://developer.apple.com/games/game-porting-toolkit/) provides evaluation and profiling tools. | Use for comparison where permitted. Defer DX12 until a viable distribution path and test suite exist. |

## Build sequence

Effort estimates assume one experienced systems engineer. Each phase ends in a decision. The CPU port is unbounded until the feasibility test succeeds.

1. **Week 1, establish controls.** Run the included probe. Add a swap-chain scene with timestamped presents, a shader variant sweep and a draw-call stress test. Record image references. Select three legally available DX11 games with deterministic replays or built-in benchmarks before tuning. Aim for one CPU-heavy scene, one shader-heavy traversal and one bandwidth-heavy scene.
2. **Weeks 1–2, prove runtime feasibility.** Build a pinned x86-64 Wine and DXMT pair in a disposable prefix, separate from CrossOver. Record source commits, patches, build flags and checksums. Follow [DXMT build requirements](https://github.com/3Shain/dxmt/blob/main/docs/DEVELOPMENT.md). This Mac has MinGW and working x86-64 translation. The selected command line tools cannot locate the Metal compiler. Resolve that before building DXMT from source.
3. **Start the native path in week 1.** Identify available Darwin-compatible translator source and terms. Test ARM64 Wine with an ARM64 Windows CLI, then an x64 arithmetic and threading fixture through ARM64EC and a compatible emulation module. Validate exception unwinding, memory ordering, executable memory transitions, page sizes and translated-to-native callbacks. Require the graphics probe to pass with Rosetta absent from the process tree. If unavailable, keep the Rosetta build a research prototype and re-estimate the port before funding a consumer release.
4. **Weeks 3–5, optimize one measured bottleneck.** Trace CPU waits, pipeline creation, GPU occupancy and queue depth with Metal System Trace and runtime counters. Inspect existing DXMT caching before modifying it. If pipeline misses coincide with spikes, record reusable pipeline descriptions during play and precompile frequent variants on the next launch under a time and memory budget. Key by game build, shader content, pipeline state, runtime, OS and GPU. Invalidate on changes. Fall back to normal compilation on a miss. Never skip a draw. If waits dominate, test one change to submission batching while preserving fences and readback visibility. Require a trace showing why each patch works.
5. **Weeks 6–8, validation and private alpha decision.** Ship a local CLI first. Separate each game's prefix, saves and caches. Snapshot before updates, retain a known-good runtime, and test rollback against a copied save. Add a SwiftUI launcher only after a win. Show which profile was selected and why. Keep logs local by default. Treat prefixes as configuration separation, not a security boundary.

## How to judge a win

- Compare stock Wine + DXMT, our patched pair, CrossOver Auto and tuned CrossOver. Recheck against the current shipping release before publication. Compare with native ARM64 previews separately. Use independent tuning runs, freeze settings, then alternate order across five paired runs of at least 120 seconds each.
- Match game build, save, camera path, 1080p internal resolution, quality, power mode, display refresh and frame cap. Disable frame generation, dynamic resolution and upscaling. Separate first-run and warm-cache results. Log thermal state, memory pressure, swap and crashes. Repeat on a second Apple silicon tier before generalizing.
- Compute per-run p99 presented frame time, average FPS, frames over 50 ms, startup time and peak memory. Report all pairs and median changes. Compare screenshots at fixed checkpoints and verify input, audio, saves and a 30-minute soak.
- **Proposed go/no-go threshold** — at least 15% lower warm p99 frame time on two of three titles versus the fastest stable CrossOver profile, with four of five paired wins per qualifying title. No title may lose over 3% average FPS or regress over 5% in p99. Reject visual errors, new crashes and changes that hide stalls by increasing input latency. Publish losses too.
- If results only improve synthetic tests, stop feature work and profile real scenes again. If only one title wins, release a narrowly scoped profile. Defer subscriptions until repeatable benefit and ongoing compatibility support are demonstrated.

Before distribution, inventory dependencies, verify redistribution terms, package required notices and corresponding source where applicable, sign and notarize builds, and test on a clean Mac. Exclude kernel drivers, anti-cheat workarounds and DRM bypasses. No CrossOver components are part of the proposed package.

## Local baseline and reproduction

Apple M4, 16 GiB, macOS 27.4 build 26D5036g, CrossOver 26.2. Run from this directory with MinGW-w64 and CrossOver installed. Each script invocation creates and removes its own Windows 10 64-bit bottle.

```sh
make
bash bench/baseline.sh dxmt
bash bench/baseline.sh d3dmetal
```

The probe clears a 1920 × 1080 RGBA8 target, copies one changing pixel into a staging texture, blocks for CPU access and checks all four channels. Each run discards 100 warmups and measures 1,000 iterations. Both configurations passed five runs each. Values below are medians of the five per-run percentiles. Raw JSON lines are in bench/.

| Requested backend | p50 ms | p99 ms |
|---|---:|---:|
| DXMT | 0.3719 | 1.6133 |
| D3DMetal | 0.3355 | 1.6437 |

DXMT ran first, then D3DMetal. Settings were requested through CX_GRAPHICS_BACKEND. Loaded modules were not independently traced. This serialized workload excludes presentation, shader compilation and real gameplay. Do not convert it to FPS or use it to select a game profile. The local ClamAV scanner reported a missing signature database during launch. The self-built executable ran successfully, but the scan was unavailable.

## Throttle 0.1 implementation update

The Swift launcher and project-local Wine 11.0 + DXMT 0.81 runtime passed the x64 smoke test and D3D11 probe in a fresh profile. This is the Rosetta reference path. The [five runs](bench/throttle.jsonl) gave median p50 of 0.3814 ms and median p99 of 1.6269 ms, respectively 2.6% and 0.8% higher than the earlier CrossOver DXMT measurements. These were sequential sessions and such small differences may reflect run-to-run noise. Next test a visible swap chain, shader variants and draw calls, then profile game scenes before choosing an optimization.

## Throttle 0.2 windowed test

On the M4, the original Wine package passed offscreen tests but failed Metal view creation. A rebuild with exported symbols alone still failed because Wine 11 creates its client surface on demand. The new driver gives DXMT a dedicated view at the expected layout offset and manages that view with the Cocoa window. A fresh build passed make test and the 360-frame demo.

Five pairs of 180-frame runs alternated order using the same verify profile and existing caches. All twelve shaders were compiled to bytecode before playback in both modes. Lazy mode created each pixel shader at first use. Prewarm mode created and drew all variants and waited for readback before showing the window. A combined checksum of twelve post-run test images matched across all ten trials. No independent Windows reference image was used.

| Median across runs, ms | Lazy | Prewarm |
|---|---:|---:|
| Scene start to first Present return | 170.643 | 178.576 |
| p50 interval | 16.613 | 16.542 |
| p99 interval | 17.501 | 17.573 |
| Total CreatePixelShader CPU time | 1.263 | 0.509 |

Keep on-demand creation as the demo default. The lower CPU time inside CreatePixelShader did not translate into a p99 improvement. One prewarm run reached 55.4 ms. The driver rebuild overlapped the tail of the series, so repeat with a quiet system before attributing individual spikes. This experiment changes the test application's behavior only. Next compare identical gameplay traces against CrossOver and record GPU presentation timing before changing runtime defaults.

## Throttle 0.3 game and GPU results

Tested Chocolate Doom 3.1.1 Windows x64 with Freedoom 0.13.0 Phase 2 demo1, 960 × 720 window, no sound or mouse, M4, macOS 27.4, CrossOver 26.2. The comparison ran against the patched 0.2 runtime during 0.3 development. The 0.3 CLI adds profile defaults and keeps the same Wine and DXMT binaries. The new freedoom profile also completed the replay in its own prefix.

The first D3D11 attempt logged an unimplemented DXGISwapChain1::SetRotation and fell back to D3D9. The comparison requested SDL direct3d on both sides. Throttle's loader trace and CrossOver's mapped modules showed D3D9 and WineD3D. The CrossOver bottle was temporary. The local ClamAV scanner reported a missing signature database. Archive hashes were checked independently of that scanner.

| Replay throughput in engine-reported FPS | Throttle | CrossOver |
|---|---:|---:|
| Warmup, excluded | 817.89 | 888.00 |
| Pair 1 | 896.54 | 896.54 |
| Pair 2 | 896.54 | 914.12 |
| Pair 3 | 923.17 | 914.12 |
| Median | 896.54 | 914.12 |

[Raw trials](bench/game.jsonl). All runs completed 2,664 game ticks. The median gap was 1.92% in CrossOver's favor, equivalent to two timer ticks. Each runtime won once and tied once. This short replay cannot establish a reliable winner. A DX11 title with repeatable traversal, GPU load and actual presentation measurements is still needed.

[Separate GPU pass](bench/gpu.json). The windowed timing experiment included display waits. Offscreen D3D11 timestamp queries remove that dependency. One early attempt returned incomplete data. The profiler now counts unusable samples, retains null entries and rejects more than 5% missing. The recorded run had 90/90 valid pairs, 0.0826 ms median and 0.3405 ms p95 on the synthetic mesh. These are DXMT-reported intervals, with no independent Metal System Trace because xctrace is unavailable.

Next isolate the identity-rotation case in a swap-chain regression test, then validate a source-level DXMT change against SDL. Keep other rotation modes explicit and test resizing and orientation before changing the profile.

## Throttle 0.5 measurements

The M4 ran one warmup per setting followed by five alternating pairs, each with 30 unmeasured frames and 180 measured frames. The benchmark submits 288 draw calls and 2,654,208 triangles per frame. All twelve runs gave the same combined image checksum (13ef596b). [Recorded intervals and setup times](bench/stress.jsonl)

| Median per run | Disabled | Warm shader cache |
|---|---:|---:|
| Shader setup | 25.120 ms | 5.697 ms |
| Process entry to end of warmup | 353.427 ms | 328.205 ms |
| Present returns per second | 191.762 | 191.597 |
| P99 host interval | 20.423 ms | 19.507 ms |

Shader setup fell 77.3%. Throughput was effectively flat. The small p99 difference is inconclusive on short runs. The first cache fill pays extra file writes. Repeated compilation, distinct source inputs, invalid shader handling and recovery after deliberately corrupting one test entry were checked. The installed app also completed the 360-frame path.

Two CrossOver 26.2 attempts timed out before a valid scene result. A separate noninteractive launch stopped during the antivirus scan with the ClamAV database missing. No security settings were changed. Both temporary bottles were removed. No competitive claim follows from the Throttle-only A/B test. A longer real game trace with a working external control remains necessary.

## CPU translation prototype

The first ARM64 JIT translates nine x64 workloads, including nested calls, register preservation and recursion on a bounded guest stack. It passes 36,864 return-value checks against native builds and the same number against the Windows executable. The [CPU notes](cpu/README.md) record the boundaries and performance results. The standalone helper also passes 4,096 comparisons with two native ARM64 calls per input. The isolated ARM64 Wine loader passed 8,192 native time queries from translated x64 code during startup. The isolated ARM64 Windows console test now runs a specially rebuilt PE image and checks binary input, output and exit status. Next connect the translator after Windows process initialization and test standard register and memory conventions. Do not route normal applications through this prototype.

### Post-initialization CPU bridge

The owned ARM64 Windows console fixture passed the post-initialization x64 JIT milestone. See [CPU milestones](CPU-MILESTONES.md) for reproduction, independent macOS evidence, and the next gate. This path is still test-only; it does not launch normal x64 executables.
