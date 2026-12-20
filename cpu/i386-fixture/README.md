# i386 file-add7 guest

A standalone 32-bit Windows console program assembled from file-add7.S. No CRT, GUI, Steam code, or Throttle-specific calls. To regenerate with GNU MinGW-w64 i686 binutils and GCC installed, run `./build.sh`. GCC locates the standard Kernel32 import library. The image has a fixed preferred base of 0x400000 and no relocation table.

Run in a disposable working directory. Seed `throttle-in.bin` with a little-endian 32-bit unsigned integer. With no arguments, the program reads the first four bytes, adds 7 modulo 2^32 and creates or overwrites `throttle-out.bin` with the four-byte result. Extra input bytes are ignored. For example, input FD FF FF FF yields output 04 00 00 00. Exit code is 0 on success; missing/short input or a failed API operation exits 1. A failure after output creation may leave a partial file. Clear any output from earlier runs before checking a failure.

The PE imports CreateFileA, ReadFile, WriteFile, CloseHandle and ExitProcess via stdcall. This tests a narrow 32-bit guest path. It does not demonstrate arbitrary PE32 compatibility, direct Wine i386 entry, or Steam startup.

A second guest, `file-add7-c.exe`, is independently generated from `file-add7-c.c` by the 32-bit MinGW-w64 GCC compiler using the public Windows SDK-compatible headers. It has the identical file, import and exit-code contract, but different opcodes, call sites and section layout. The C peer uses a zero-initialized .bss for its two counters and compiler-selected register-indirect calls as well as IAT memory-indirect calls. Successful execution of one binary is not evidence the other ran.
