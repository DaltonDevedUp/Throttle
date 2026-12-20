# Independent two-fixture GUI verification

Run from repo root: `python3 qa/gui-v2/verify.py palette positive`. Replace positive with off or stock for failure controls, or no-sidecar to verify sidecar independence, or change palette to editor for the original regression. An interactive Mac login and at least 4 GiB free are required. The runner uses a fresh disposable cloned Wine prefix per invocation; no-sidecar removes the sidecar only in a separate disposable build clone. No arbitrary executable parameter.

A pass requires observing the named ARM64 native direct child, comparing the entry RVA in actual dispatch to that in the hash-pinned AMD64 PE, the expected window title reaching macdrv, real WM_PAINT and successful ExitProcess trace and a new file with exact independently specified expected bytes. No captured display pixels or user-input event are asserted. Negative controls require unsuccessful exits and no output, no paint and no window, not just a launch failure or timeout.

Before-stage JSON records describe the original runtime. Palette failed there as expected with status not supported. Use new results, not the old editor baseline on its own, to assess the revised build.

## Revised bridge, controls and reproduction

The GUI interpreter and whitelist live inside the ARM64EC PE DLL, so both GUI fixtures can run without the optional Unix sidecar. The no-sidecar mode therefore requires the full positive palette gate in a clone without that file. In contrast, translator-off and stock bridge are negative controls; neither may create the file, paint or publish the target title. TLS uses the Unix sidecar, tested independently via `PYTHONDONTWRITEBYTECODE=1 python3 qa/gui-v2/tls_regress.py`.

To run a fresh approved local build rather than the reference DLL:
```sh
DLL="$(python3 scripts/gui-v2-xtajit.py)"
SHA="$(shasum -a 256 "$DLL" | cut -d' ' -f1)"
python3 qa/gui-v2/verify.py palette positive --dll "$DLL" --dll-sha256 "$SHA"
```
The fresh build must be in the project's own gui-v2-xtajit-* scratch tree. Use `--prefix /.../.runtime/vscode-win-test/verification.*/prefix` (actual directory, no stars) to select an initialized local test prefix explicitly; default lookup uses the latest-independent.path pointer. The verifier clones both build and prefix, never modifies the source, and accepts no general game/app or user Wine prefix. TLS accepts the same DLL options but makes a minimal new prefix instead. GUI verification does not require sidecar mapping.

JSON receipts omit machine-specific temporary paths. Fresh reproduction requires a configured **private Darwin Wine test tree and initialized test prefix**, not just a Git clone.
