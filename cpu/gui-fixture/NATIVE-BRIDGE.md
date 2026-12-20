# Throttle native GUI bridge (owned fixture)
`build-native.sh` builds the ARM64EC xtajit64 DLL and GUI driver dependencies in
the existing, private Darwin Wine build. No global Wine, app, system path or
security settings are changed. The project-owned editor.exe is pinned by SHA-256.
On entry, the bridge compares live .text and .rdata byte for byte, checks the real
IAT against 25 named Wine exports, and uses a bounds-checked x64 interpreter for
the entry point and window procedure. Real Wine API calls handle starting the
desktop, registering the class, creating controls, painting, querying visibility
and geometry, message delivery, file creation, writing and quitting. The one
registered procedure is translated on Wine callback, including nested callbacks;
this is not a host reimplementation of the guest's logic. No generic user app
compatibility or near-native performance is implied by this fixture.

The Cocoa window driver is built from the same isolated Wine checkout. Explorer
must be staged at C:\windows\system32\explorer.exe, not the Windows directory,
in the disposable prefix. Staging an incomplete shell can cause repeated delay
load resolution and an eventual stack overflow. Use qa/gui/verify_editor.py
for host-side verification; read its latest receipt before declaring a pass.

The isolated USER32 uses normal eager linkage to IMM32; otherwise the stock
ARM64X delay helper for ImmGetContext itself requires still-unsupported x64
code. Fonts are actual Wine TTFs and ARM64 FreeType 2.15.0. Without a font
engine Wine gave the tiny editor a zero-height client area; the fixture
properly failed rather than reporting a false paint or save.

The first working native run used a 372 × 133 client area, delivered WM_PAINT,
and quit normally after 52 calls, with the exact 21 output bytes verified by
macOS. The 52 calls and paint count can vary by event timing. This demonstrates
the owned transport test, not native-speed UI or VS Code compatibility.
