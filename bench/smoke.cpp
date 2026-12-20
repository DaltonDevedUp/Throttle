#include <windows.h>
#include <cstdio>
#include <cstring>
static DWORD WINAPI worker(void *p) {
    InterlockedIncrement(static_cast<volatile LONG*>(p));
    return 0;
}
int main(int argc,char **argv) {
    if(argc!=2 || strcmp(argv[1],"Throttle test")) return 10;
    LONG result=0;
    HANDLE thread=CreateThread(nullptr,0,worker,&result,0,nullptr);
    if(!thread || WaitForSingleObject(thread,5000)!=WAIT_OBJECT_0) return 11;
    CloseHandle(thread);
    if(result!=1) return 12;
    HANDLE file=CreateFileA("C:\\throttle-test.tmp",GENERIC_READ|GENERIC_WRITE,0,nullptr,
                            CREATE_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(file==INVALID_HANDLE_VALUE) return 13;
    DWORD count;
    LONG data=0;
    if(!WriteFile(file,&result,sizeof result,&count,nullptr) || count!=sizeof result ||
       SetFilePointer(file,0,nullptr,FILE_BEGIN)!=0 ||
       !ReadFile(file,&data,sizeof data,&count,nullptr) || count!=sizeof data || data!=1) return 14;
    CloseHandle(file);
    puts("PASS: Windows x64 arguments, thread, synchronization and C: file I/O");
    return 0;
}
