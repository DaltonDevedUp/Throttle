# Darwin ARM64X bootstrap — development only

Run `scripts/darwin-ec-bootstrap.sh` with the existing pinned llvm-mingw and bison cache; it builds a native ARM64 Mach-O Wine loader/server and ARM64X user-mode DLLs under `.runtime/ec-darwin-r1` only. No binaries, settings or game prefixes outside this project are modified. No FEX, CrossOver, or Rosetta hybrid is used. This is a diagnostic bootstrap, not a game runtime.

Source: [Darwin Wine 11.10 fork](https://github.com/citi94/wine-macos-arm64/tree/0cc8848b607572cfeacf3e550ef696bd63a43955), [native ARM64EC overlay](https://github.com/Irz-Z/wine-macos-native/tree/594266db80eced9e06f6eb54d75886b9fe176330). Remaining runtime is Wine's LGPL code and retains notices.

Observed comparison, prior to adding a Throttle backend:

| Directly launched PE | ARM64EC accepted by server | Observation |
|---|---|---|
| Native ARM64 test (normal 4 KiB PE section alignment) | Yes | Exit 73 and correct `160c2f3077e5732e` for input 42 |
| Pinned AMD64 console test | No | Exit 53, no output, no x64 backend |
| Same AMD64 bytes | Yes | Wine mapped the main module at 0x140000000 and loaded ntdll, xtajit64, kernelbase and kernel32. Stock xtajit64 called **ExitToX64** and stopped with exit 1 |

The missing wineboot/start diagnostics are expected for the narrow private bootstrap; don't use it to create a general application prefix. This demonstrates direct loading, **not successful x64 execution**. For true acceptance require translator-enabled randomized stdin/stdout, short input, and a fails-closed negative control. Direct launcher experiment: `.runtime/ec-darwin-r1/probe.py` (local snapshots), with distinct prefixes per control.

## Integrated fixture positive

The stock status above is deliberately preserved for comparison. On the same host, adding the owned entry-only Throttle backend via `cpu/arm64ec/build-components.sh` then `scripts/darwin-ec-integrate.sh` subsequently produced the following NEW result: direct original AMD64 PE launch with `WINEARM64ECEMU=1`; input 42, eight stdout bytes `160c2f3077e5732e`, exit 73. The backend observed Wine's actual target x9 = 0x140001000, verified mapped fixture instructions, and reported four ARM64 JIT ALU calls. With support disabled the same file produced no output, exit 53. No existing game/prefix touched.

The plugin accepts just that frozen entry sequence, uses a shadow guest stack and handles only the known imports. This is neither a generic ABI bridge nor game compatibility. Full control logs are saved under `.runtime/ec-darwin-r1/{on.pass.stderr,off.pass.stderr}`.
