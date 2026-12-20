# TLS conformance receipts – local Apple Silicon, Wine ARM64

Run from project root: `python3 qa/tls/verify.py positive`, then separately with `short`, `off`, and `no-sidecar`. Each uses its own temporary prefix. The last trial APFS-clones the test build and omits its own copy of the companion. It does not alter the installed runtime; the source checkout is linked read-only by usage for NLS tables.

* `verified-positive-*.json`: two successful independent random-input trials, externally sampled ARM64 process and Unix companion mapped while the user entry waited in Win32 ReadFile. Both record the loader's TLS callback entry at RVA 0x1000, normal callback return observed, separate user entry at RVA 0x1014, exact nonce response, exit 73.
* `verified-short-*.json`: malformed length only (two bytes), actual main detects short stdin, no stdout, exit 75.
* `verified-off-*.json`: no emulation enabled, no callback/main, exit 53. `no-sidecar.json`: clean disposable build copy with companion absent, callback attempted, no main, no stdout, exit 87 at missing module status 0xc0000135.
* **Do not count either stock-prefix receipt as a negative control.** The built-in DLL wins over the swapped prefix DLL. The early stock.json happened to precede rebuild; the post-rebuild prefix swap ran the new translator positively despite the stock file.
* `vscode-retest.json`: separate disposable clone, genuine Code.exe SHA-256 687df4b5cb1ba3858099dbeabe15e1b2b564ceae2b9533c59fcc709aa5b6806f. Latest bridge correctly declined a different callback at VA 0x140B9BEF0. Exit 87; no native-translator editor GUI or edit/save success.
* Project-owned linker-emitted fixture only. This proves a narrow callback return path, not arbitrary x64 Win64 TLS, VS Code, broad binary compatibility, or performance.

## Two ordered callbacks
Canonical v2 (`--v2`) uses image base 0x140000000 and shifted callbacks 0x2000 then 0x2014, followed by actual entry 0x2033. Both host-observed positives require independently randomized nonce output and genuine callback return log/state 11 then 23. The v1 regression is kept separately. Initial base 0x180000000 is not proven: Wine mapped it at 0x10000110000 then looked for start.exe without reaching the translator. That original PE remains frozen for reproduction using `--initial-base`, plus the loader trace in v2-load-debug.json.
