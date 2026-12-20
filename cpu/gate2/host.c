#include <windows.h>
#include "wire.h"

typedef LONG (WINAPI *dispatch_t)(U64, unsigned, void *);
typedef LONG (WINAPI *query_t)(HANDLE, void *, int, void *, SIZE_T, SIZE_T *);
void entry(void) {
    HMODULE n=GetModuleHandleW(L"ntdll.dll"), module=LoadLibraryW(L"throttlegate.dll");
    if (!n || !module) ExitProcess(81);
    query_t query=(query_t)GetProcAddress(n,"NtQueryVirtualMemory");
    dispatch_t *dispatch=(dispatch_t*)GetProcAddress(n,"__wine_unix_call_dispatcher");
    U64 handle=0;
    struct gate_request req;
    req.operation=RUN; req.result=0; req.transferred=0;
    if (!query || !dispatch || !*dispatch) ExitProcess(82);
    if(query(GetCurrentProcess(),module,1000,&handle,sizeof(handle),0) || !handle) ExitProcess(83);
    for (;;) {
        if((*dispatch)(handle,0,&req)) ExitProcess(86);
        DWORD transferred=0;
        switch(req.operation) {
            case GET_STD_HANDLE: req.result=(U64)GetStdHandle(req.count); continue;
            case READ_FILE:
                if(req.count>sizeof req.bytes) ExitProcess(87);
                req.result=ReadFile((HANDLE)req.handle,req.bytes,req.count,&transferred,NULL);
                req.transferred=transferred; continue;
            case WRITE_FILE:
                if(req.count>sizeof req.bytes) ExitProcess(87);
                req.result=WriteFile((HANDLE)req.handle,req.bytes,req.count,&transferred,NULL);
                req.transferred=transferred; continue;
            case EXIT_PROCESS: ExitProcess(req.count);
            default: ExitProcess(87);
        }
    }
}
