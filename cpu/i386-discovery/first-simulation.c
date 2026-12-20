/* This diagnostic observes Wine's own pre-instruction state, not a guest entry. */
#include <windows.h>
#include <stddef.h>
__declspec(dllimport) LONG WINAPI NtAllocateVirtualMemory(HANDLE,void **,ULONG_PTR,SIZE_T *,ULONG,ULONG);
__declspec(dllimport) LONG WINAPI NtProtectVirtualMemory(HANDLE,void **,SIZE_T *,ULONG,ULONG *);
__declspec(dllimport) LONG WINAPI NtTerminateProcess(HANDLE,LONG);
__declspec(dllimport) LONG __cdecl DbgPrint(const char *,...);
__declspec(dllimport) LONG WINAPI RtlWow64GetCurrentCpuArea(USHORT *,void **,void **);
__declspec(dllimport) LONG WINAPI RtlWow64GetThreadContext(HANDLE,WOW64_CONTEXT *);
__declspec(dllimport) LONG WINAPI RtlWow64SetThreadContext(HANDLE,WOW64_CONTEXT *);
#define EXP __declspec(dllexport)
static void stop(int code) { NtTerminateProcess((HANDLE)-1,code); __builtin_trap(); }
static void bad(const char *where,LONG status) {
    DbgPrint("THROTTLE_WOW32_FIRST:failed %s status=%08lx\n",where,(unsigned long)status);
    stop(96);
}
/* Native mapping in the pinned Darwin guest window; Wine truncates these
 * validated pointers when filling its i386 dispatch slots. */
#define GUEST_BASE ((ULONG_PTR)0x10000000000ULL)
#define GUEST_SIZE ((ULONG_PTR)0x100000000ULL)
static unsigned char *bop;
EXP void BTCpuProcessInit(void) {
    void *ptr=(void *)(ULONG_PTR)0x34010000;
    SIZE_T size=0x4000;
    ULONG old=0;
    LONG s=NtAllocateVirtualMemory((HANDLE)-1,&ptr,0,&size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if (s<0) bad("bop-allocate",s);
    if ((ULONG_PTR)ptr<GUEST_BASE+0x10000 || (ULONG_PTR)ptr>GUEST_BASE+GUEST_SIZE-4)
        bad("bop-outside-guest-window",0);
    bop=ptr;
    bop[0]=0x0f; bop[1]=0x0b; bop[2]=0x0f; bop[3]=0x0b;
    s=NtProtectVirtualMemory((HANDLE)-1,&ptr,&size,PAGE_READONLY,&old);
    if (s<0) bad("bop-read-only",s);
    DbgPrint("THROTTLE_WOW32_FIRST:BTCpuProcessInit bop=%p guest=%08lx\n",bop,(ULONG)((ULONG_PTR)bop-GUEST_BASE));
}
EXP void *BTCpuGetBopCode(void) {return bop;}
EXP void *__wine_get_unix_opcode(void) {return bop+2;}
EXP LONG BTCpuGetContext(HANDLE thread,HANDLE process,void *unused,WOW64_CONTEXT *ctx) {
    LONG s=RtlWow64GetThreadContext(thread,ctx);
    if (s<0) bad("get-context",s);
    return s;
}
EXP LONG BTCpuSetContext(HANDLE thread,HANDLE process,void *unused,WOW64_CONTEXT *ctx) {
    LONG s=RtlWow64SetThreadContext(thread,ctx);
    if (s<0) bad("set-context",s);
    return s;
}
EXP LONG BTCpuResetToConsistentState(EXCEPTION_POINTERS *p) {bad("unexpected-native-exception",(LONG)p->ExceptionRecord->ExceptionCode);return 0;}
#ifdef LOADER_STEP
#include "loader-step.inc"
#endif
EXP void BTCpuSimulate(void) {
    USHORT machine=0; void *area=0;
    LONG s=RtlWow64GetCurrentCpuArea(&machine,&area,0);
    if (s<0 || machine!=IMAGE_FILE_MACHINE_I386 || !area) bad("cpu-area",s);
    const WOW64_CONTEXT *c=(const WOW64_CONTEXT *)area;
    DbgPrint("THROTTLE_WOW32_FIRST:BTCpuSimulate machine=%04x context=%p eip=%08lx esp=%08lx (no instruction executed)\n",
             machine,area,c->Eip,c->Esp);
#ifdef LOADER_STEP
    step_loader((WOW64_CONTEXT *)c);
#endif
    stop(95);
}
BOOL WINAPI loader_entry(HINSTANCE h,DWORD reason,void *unused){return TRUE;}
