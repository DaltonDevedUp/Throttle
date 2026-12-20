# Owned Windows x64 GUI fixture

Build in this directory:

    x86_64-w64-mingw32-gcc -Os -nostdlib -Wl,--entry,entry,--subsystem,windows,--no-insert-timestamp -s editor.c -o editor.exe -luser32 -lkernel32

From project root on macOS, with the test runtime installed:

    temp=$(mktemp -d "${TMPDIR%/}/throttle-gui.XXXXXXXX")
    cp -cR .prefixes/verify "$temp/prefix"
    export WINEPREFIX="$temp/prefix" WINEDEBUG=-all MVK_CONFIG_LOG_LEVEL=0
    test ! -e "$WINEPREFIX/drive_c/ThrottleGuiFixtureOutput.txt" || exit 1
    '.runtime/Wine Stable.app/Contents/Resources/wine/bin/wine' "$PWD/cpu/gui-fixture/editor.exe" && printf 'Throttle editor ready' | cmp - "$WINEPREFIX/drive_c/ThrottleGuiFixtureOutput.txt"
    '.runtime/Wine Stable.app/Contents/Resources/wine/bin/wineserver' -w

Remove only the disposable temp directory you just created after wineserver exits. The source prefix and installed app are not used to store test results. The constant output name uses CREATE_NEW, so existing files aren't overwritten.

Verified on this Mac: the reference x86-64 Wine returned 0, and macOS independently read back exactly the expected 21 bytes. The app waits for a real WM_PAINT, checks the window and EDIT control are visible with nonzero client area, appends text with EM_REPLACESEL, then exercises its save-command handler. It does not simulate physical keyboard/button input or validate visually accurate pixels.

This is **not** evidence of working VS Code or native translator UI. To pass this test natively, the translator must run this same PE with its real Win32 imports and bidirectional window callbacks, and the host-side check must pass with proof of native backend use. Do not replace missing APIs with successful stubs for this gate.
