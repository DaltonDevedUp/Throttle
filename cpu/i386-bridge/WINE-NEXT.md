# i386 PE32: from hosted fixture to ordinary Wine launch

## What exists

The pinned Darwin baseline in `scripts/darwin-ec-bootstrap.sh` uses
`--enable-archs=aarch64,arm64ec`. It provides a native ARM64 Wine loader
and wineserver, but no i386 guest build. In that source tree,
`dlls/wow64/syscall.c` (`get_cpu_dll_name`) selects **xtajit.dll** for an
i386 guest on ARM64. The adjacent **xtajit64.dll** is for AMD64 guest
execution and cannot substitute for it. The **wow64cpu.dll** choice is
for i386 on the non-ARM64 host path. The pinned source has no xtajit
implementation directory.

WOW64 process initialization loads the native CPU module and
`wow64win.dll`, calls `BTCpuProcessInit`, and installs the i386 ntdll
dispatch addresses using `BTCpuGetBopCode` and
`__wine_get_unix_opcode`. The CPU implementation also has to honor
Wine's context and simulation entry points, not simply run an
executable's entry bytes.

A hosted bridge that maps an on-disk PE32 and dispatches its stdcall
imports to host shims can prove that the fixture's instructions and
import ABI work. It does **not** boot guest ntdll, initialize a Wine
TEB32/PEB32, use normal Wine PE imports or dispatch WOW64 syscalls.
Reuse the ARM64 loader/wineserver and isolated testing pattern, and
reuse `cpu/i386-fixture/file-add7.exe` for later real Win32 I/O coverage;
do not carry the hosted file shims into the normal Wine gate.

## First isolated gates

1. Create a separate build and disposable fresh prefix, with i386 guest
   ntdll and the native WOW64 modules. Verify a native ARM64 xtajit module
   is selected and that Wine reaches its `BTCpuProcessInit`. A probe
   that stops here is a module-discovery result only.
2. Launch an owned no-CRT PE32 as the executable argument to plain Wine.
   Require distinct evidence of translated guest entry and a known guest
   exit status through the regular WOW64 syscall path. Once this passes,
   run the owned file-add7 fixture with actual Wine imports; verify its
   output bytes, guest exit status, and missing-input failure.
3. Negative control: omit or disable xtajit in a second isolated build
   configuration, run the same PE32, and require no guest entry, no
   success marker or output file, and a nonzero exit. Run a native ARM64
   control to distinguish missing i386 support from broken Wine startup.

Keep all runs separate from existing prefixes, installed applications,
and account data. These are owned-fixture gates only, not claims about
third-party application, installer, or updater compatibility.
