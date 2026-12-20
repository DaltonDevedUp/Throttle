# Throttle palette fixture

An owned, freestanding, ordinary Windows x64 GUI executable, independent of the editor fixture. Build with ./build.sh (MinGW-w64 GCC). Entry registers a stack-initialized WNDCLASSA and opens a top-level window; the exported procedure symbol identifies the ordinary Win32 window callback for inspection.

WM_PAINT requests a theme-highlight swatch using BeginPaint, GetSysColorBrush, FillRect, and EndPaint. A real WM_TIMER checks for a successful fill, window visibility, and sufficient client area before saving a 12-byte result using CREATE_NEW. The literal palette:blue is the swatch's logical label, not an assertion about the monitor color. This workload does not validate pixel fidelity, physical input, or support for arbitrary apps.

Independent host oracle: start with a disposable prefix without drive_c/ThrottlePaletteOutput.txt. Require process exit 0 and compare that new file byte-for-byte against the ASCII literal palette:blue (no newline).

Expected SHA-256 of the supplied PE: b951c44e087904fb38fde37003c83de28692f00b8e530c889d4a821fabaad24f.
