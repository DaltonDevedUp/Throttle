# RIP-relative image reads

Run `cpu/imageview/test.sh` on Apple Silicon. Clang and MinGW's linker produce a freestanding AMD64 console PE with two linked 64-bit reads from static `.rdata`. The harness extracts the real entry RVA and verifies the data section is readable, not writable, and not executable. Throttle compiles the code and takes only that explicit read-only view at runtime. The 2,048 input vectors and negative checks for missing, shortened and misplaced data are checked by the native ARM64 harness.

This prototype supports MOV r64,[RIP+disp32] only, with checked arithmetic based on the next guest instruction address. It doesn't map a guest process, implement writes or relocations, mix legacy guest memory with image mode, or launch an app through Wine. Its own fixture loader is test-only.
