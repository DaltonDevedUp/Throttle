/* Ordinary freestanding x64 PE TLS startup conformance case. No CRT. */
#include <windows.h>
#ifndef __x86_64__
#error Windows x86_64 required
#endif
/* Marker is not thread-local: the callback, not thread storage, is under test. */
volatile DWORD marker;
static DWORD thread_index;
static unsigned char template_first __attribute__((used,section(".tls$A"))) = 0;
static unsigned char template_end __attribute__((used,section(".tls$Z"))) = 0;
static void NTAPI attach(PVOID image,DWORD reason,PVOID reserved) {
    (void)image;(void)reserved;
    if (reason == DLL_PROCESS_ATTACH) marker += 11;
}
static void NTAPI attach_second(PVOID image,DWORD reason,PVOID reserved) {
    (void)image;(void)reserved;
    if (reason == DLL_PROCESS_ATTACH && marker == 11) marker += 12;
}
static PIMAGE_TLS_CALLBACK const callbacks[] __attribute__((used,section(".CRT$XLB"))) = { attach, attach_second, NULL };
const IMAGE_TLS_DIRECTORY64 _tls_used __attribute__((used,section(".rdata$T"))) = {
    (ULONGLONG)&template_first, (ULONGLONG)&template_end,
    (ULONGLONG)&thread_index, (ULONGLONG)callbacks, 0, 0
};
void entry(void) {
    unsigned long long input; DWORD n=0;
    if(marker!=23) ExitProcess(76);
    if(!ReadFile(GetStdHandle(STD_INPUT_HANDLE),&input,sizeof(input),&n,NULL)||n!=sizeof(input)) ExitProcess(75);
    unsigned long long result=(input ^ 0x5448524f54544c45ULL)*37+marker;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),&result,sizeof(result),&n,NULL)||n!=sizeof(result)) ExitProcess(74);
    ExitProcess(73);
}
