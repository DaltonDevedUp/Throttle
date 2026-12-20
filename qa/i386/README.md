# Independent i386 gate

From the repository root on Darwin arm64 with MinGW i686 tools and at least **4 GiB free**:

    PYTHONDONTWRITEBYTECODE=1 /usr/bin/python3 qa/i386/verify.py

Builds both fixtures from source in a temporary working directory, verifies fixed hashes, parses the machine, entry bytes and exact imports independently, and runs the existing native CPU baseline. For each guest the verifier pre-creates its own four-byte input, checks the native waiting interpreter process externally via ps and sysctl, and reads the actual file back from the host. Two random values and one wrapping value must match the independent oracle. For the same input with the engine disabled, exit 78 and absence of the output file are required. No personal prefix or Wine is used.

Only after every case passes does the verifier write receipt.json. The process being observed is the hosted interpreter, not Steam, an ordinary Wine launcher, or a native i386 process. This is functional evidence, not a timing comparison.

## Separate native Wine-hosted test

With the configured private ARM64 Wine baseline and an initialized Gate 2 test prefix, run `bash cpu/i386-bridge/wine-test.sh`. It builds a small ARM64 PE host, checks its architecture and the Mac loader, runs the same owned PE32 guest instruction streams, and routes restricted file operations to actual Wine Win32 functions. The test clones its own prefix and verifies six exact outputs and two guest error exits. See [the receipt](wine-host-receipt.json). This is not Wine booting an i386 process itself.
