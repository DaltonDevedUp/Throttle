# Windows x64 process-attach fixture

Build on a host with MinGW-w64 GCC using `./build.sh`. With the project's toolchain, repeated builds have SHA-256 `49d8a14b60df718f0371d65724ef7ef0e148b254cf5c32bde9546e4ceaacb179`. This is normal program initialization; TLS stands for thread-local storage.

The linker populated the PE TLS data directory pointing at `_tls_used` and a null-terminated callback list. On process attach, the sole callback increments an initially zero writable marker by 11. Entry verifies that the marker is exactly 11, so skipping the callback, using the wrong reason or calling it twice causes exit 76. The callback is not called explicitly from entry, and it does not read/write stdout or invoke any Windows APIs.

Success consumes 8 little-endian bytes on stdin, produces a little-endian uint64 `((input ^ 0x5448524f54544c45) * 37 + marker) mod 2^64` on stdout, and exits **73**, not zero. Short input exits 75, write failure 74. No filename, expected output or marker should be special-cased by a translator. Only the four ordinary KERNEL32 imports are present.

Use `x86_64-w64-mingw32-objdump -p tls-check.exe` to inspect the TLS directory (index 9, RVA 0x2000, size 40), imports, unwind tables and relocations. In the deterministic build: callback RVA 0x1000, entry RVA 0x1014, callback list RVA 0x2080, marker RVA 0x5000. These addresses describe this particular compiler output; they are not part of the Windows ABI. This test does not cover arbitrary PE initialization, TLS slots, multi-thread notifications or VS Code.
