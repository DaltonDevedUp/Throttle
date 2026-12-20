# Independent native GUI gate

From this checkout: `python3 qa/gui/verify_editor.py`. The script is deliberately scoped to the SHA-256-pinned x64 editor fixture, not general Windows executables. The Mac must have a graphical session and at least 4 GiB free; it starts the private Wine build only, in a new APFS-cloned disposable prefix, without touching app installations or existing prefixes. No keyboard or mouse automation required.

**Pass requires** macOS sysctl reporting ARM64 for the named direct child; actual guest entry and positive paint count reported by the custom bridge; a real successful exit; and exactly the expected 21 bytes in a previously nonexistent file. The editor itself checks its visible main and EDIT windows and client dimensions, uses the actual EDIT message to append text and reads it back before saving. This is programmatic UI behavior, not validation of human input latency, visual pixel fidelity or other applications. An ARM64 loader alone, a logged dispatch, a visible Explorer helper, or a stock/Rosetta reference is not a pass.

**Control:** `python3 qa/gui/verify_editor.py --arm-control` runs the same editor source compiled directly for Windows ARM64, under the same isolated GUI runtime. It does not count as an x64 pass. To rebuild:
```
.runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin/aarch64-w64-mingw32-clang -Os -nostdlib -Wl,--entry,entry,--subsystem,windows,--no-insert-timestamp -s cpu/gui-fixture/editor.c -o qa/gui/editor-native-control.exe -luser32 -lkernel32
```
