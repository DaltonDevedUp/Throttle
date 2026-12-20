#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static DWORD value, count;

__attribute__((noreturn)) void start(void) {
    HANDLE h = CreateFileA("throttle-in.bin", GENERIC_READ, 0, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !ReadFile(h, &value, sizeof(value), &count, NULL) ||
        count != sizeof(value) || !CloseHandle(h))
        ExitProcess(1);

    value += 7;
    h = CreateFileA("throttle-out.bin", GENERIC_WRITE, 0, NULL,
                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE ||
        !WriteFile(h, &value, sizeof(value), &count, NULL) ||
        count != sizeof(value) || !CloseHandle(h))
        ExitProcess(1);
    ExitProcess(0);
}
