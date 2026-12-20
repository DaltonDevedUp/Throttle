/* Owned test image. This calls only our Wine builtin test module, after entry. */
#include <windows.h>
typedef unsigned long long U64;
typedef LONG (WINAPI *dispatch_t)(U64, unsigned, void *);
typedef LONG (WINAPI *query_t)(HANDLE, void *, int, void *, SIZE_T, SIZE_T *);
static int receive(void *ptr, DWORD need) {
    DWORD total=0, n=0;
    while (total<need) {
        if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE),(char *)ptr+total,need-total,&n,0))
            return !total && GetLastError()==ERROR_BROKEN_PIPE ? 0 : -1;
        if (!n) return total ? -1 : 0;
        total+=n;
    }
    return 1;
}
static int put(const void *data,DWORD count) {
    DWORD n; return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),data,count,&n,0) && n==count;
}
void entry(void) {
    HMODULE n=GetModuleHandleW(L"ntdll.dll"), module=LoadLibraryW(L"throttlepost.dll");
    if (!n || !module) ExitProcess(81);
    query_t query=(query_t)GetProcAddress(n,"NtQueryVirtualMemory");
    dispatch_t *dispatch=(dispatch_t*)GetProcAddress(n,"__wine_unix_call_dispatcher");
    U64 handle=0,args[5]={0};
    if (!query || !dispatch || !*dispatch) ExitProcess(82);
    if(query(GetCurrentProcess(),module,1000,&handle,sizeof(handle),0) || !handle) ExitProcess(83);
    if (!put("READY\n",6)) ExitProcess(84);
    for(;;) {
        int r=receive(args,32);
        if (!r) ExitProcess(73);
        if (r<0 || args[3]>16) ExitProcess(85);
        if((*dispatch)(handle,0,args)) ExitProcess(86);
        if(!put(args+4,8)) ExitProcess(87);
    }
}
