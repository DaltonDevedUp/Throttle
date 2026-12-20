/* Diagnostic only: Wine WOW64 calls this AFTER selecting its ARM64 CPU DLL.
 * Fail closed before BOP installation, context manipulation or simulation.
 * No DllMain marker: file mapping is NOT proof the WOW64 ABI was reached. */
__declspec(dllimport) int NtTerminateProcess(void *,int);
__declspec(dllimport) unsigned long DbgPrint(const char *,...);
#define EXP __declspec(dllexport)
static void stop(int n) {
    NtTerminateProcess((void *)-1LL,n);
    __builtin_trap();
}
EXP void BTCpuProcessInit(void) {
    DbgPrint("THROTTLE_WOW32_DISCOVERY:BTCpuProcessInit:probe-only\n");
    stop(93);
}
EXP void *BTCpuGetBopCode(void) {stop(94);return 0;}
EXP void *__wine_get_unix_opcode(void) {stop(94);return 0;}
EXP void BTCpuSimulate(void) {stop(94);}
EXP int BTCpuGetContext(void *a,void *b,void *c,void *d){return (int)0xc0000002;}
EXP int BTCpuSetContext(void *a,void *b,void *c,void *d){return (int)0xc0000002;}
int loader_entry(void *instance,unsigned long reason,void *reserved){return 1;}
