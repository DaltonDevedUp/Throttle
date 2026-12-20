// Freestanding ARM64 PE. Avoid a CRT dependency during Wine bring-up.
#include <windows.h>
#ifndef __aarch64__
#error Expected Windows ARM64
#endif

void entry(void) {
    unsigned long long input;
    DWORD n = 0;
    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), &input, sizeof(input), &n, NULL)
        || n != sizeof(input)) ExitProcess(75);
    unsigned long long result = (input ^ 0x5448524f54544c45ULL) * 37 + 11;
    if (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), &result, sizeof(result), &n, NULL)
        || n != sizeof(result)) ExitProcess(74);
    ExitProcess(73);
}
