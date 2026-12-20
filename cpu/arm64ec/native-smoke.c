#include <windows.h>
typedef unsigned long long U;
typedef U (*block)(U,U,U,U,U,const void *,U,U *);
static const unsigned char code[]={
#include "block.inc"
};
void entry(void){
    void *buf=VirtualAlloc(NULL,sizeof(code),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if (!buf) ExitProcess(1);
    for(unsigned i=0;i<sizeof(code);i++) ((volatile unsigned char*)buf)[i]=code[i];
    DWORD prev;
    if(!VirtualProtect(buf,sizeof(code),PAGE_EXECUTE_READ,&prev) ||
       !FlushInstructionCache(GetCurrentProcess(),buf,sizeof(code))) ExitProcess(2);
    for(U i=0;i<11;i++){ U status=4096;
        if(((block)buf)(0,i,i+7,0,0,NULL,0,&status)!=2*i+7 || status) ExitProcess(3); }
    static const char msg[]="THROTTLE ARM64 PE / native JIT block / 11 results passed\n"; DWORD n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),msg,sizeof(msg)-1,&n,NULL); ExitProcess(0);
}
