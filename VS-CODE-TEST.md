# Windows VS Code on Throttle

Tested 2026-12-20 on the M4 Mac using Microsoft’s Windows x64 desktop ZIP, version 1.151.1. The downloaded archive matched the Microsoft release SHA-256 (`4e6ab3d7468ea9c0aeb743c81a38af44031605be9e410f62d6f830ed5e46d75a`). The portable app is at `.runtime/vscode-win-test/app/Code.exe`, with its own profile and temporary directory. No native Mac VS Code settings or installed Throttle binaries were changed.

- **Experimental native ARM64EC path, no Rosetta:** did not start the editor. Wine returned 53 after a missing-DLL error (VERSION, WINMM, WS2_32, CRYPT32, DWrite). Independently, the CPU adapter still accepts only the frozen console fixture, so adding DLLs alone would not make VS Code work.
- **Regular Throttle Wine path, with Rosetta:** started Windows Electron and got to a window titled `throttle-smoke.txt - Visual Studio Code`. Renderer and extension-host logs confirm the workbench initialized. Default DXMT logged an unsupported cross-process swap chain.
- **Software-rendering retry:** `--disable-gpu` removed that swap-chain error from the test log and reached the same document window. The window-only capture API still returned black. This is not proof the physical display was black, and visible rendering was not independently verified. Edit/save did pass: the scoped Win32 input probe changed the test document in VS Code, sent Ctrl+S, and macOS independently read back the exact saved text. No Electron sandbox settings were changed.

The project-local `vscode-test` profile now supplies `--disable-gpu` for Code.exe. To reproduce the successful edit-and-save setup from the project root:

```sh
./throttle run vscode-test "$PWD/.runtime/vscode-win-test/app/Code.exe" \
  "$PWD/.runtime/vscode-win-test/throttle-smoke.txt"
```

Detailed logs are in `.runtime/vscode-win-test/`. This is a verified edit-and-save smoke test on the Rosetta-backed runtime, not a full compatibility pass or a native translator pass.

## Native translator follow-up

The isolated Darwin Wine build now includes the ordinary startup import closure (20 additional ARM64X DLLs and four native helper libraries). In a fresh isolated profile, the unchanged Windows x64 Code.exe 1.151.1 resolved its startup imports and forwarders. Wine reached Throttle at image RVA `0xB9BEF0`. Inspection of the PE TLS directory confirmed this is the first of seven startup callbacks, not the main entry at `0x3240C60`. Throttle remains fixture-limited and rejected this callback with `STATUS_NOT_SUPPORTED` (`0xc00000bb`), exit 87. No editor window opened. See [independent native result](qa/native-app/native-vscode-independent.json).

Separate ARM64 translator tests now cover fifth/sixth nested Win64 arguments and bounded RIP-relative image-data reads. Both independently compiled fixtures passed 2,048 comparisons each. Reproduce with `bash cpu/interop2/test.sh` and `bash cpu/imageview/test.sh`. These were translator harness tests, not app launches or proof that the Wine callback bridge exercises the new behavior. The previous direct native console fixture also passed independently. The working Rosetta profile and installed Throttle were not changed.

**Next gate:** prove that an ordinary x64 program's TLS callback can run and return to Wine, then reach its main entry. Verify the callback's effect and the exit code from macOS. Do not skip the callbacks or test around the exact Microsoft executable.
