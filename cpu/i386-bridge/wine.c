/* Native ARM64 PE host for one generated project-owned guest map. */
#include <windows.h>
#include "i386.h"
#include "guest.inc"
static unsigned char mem[0x100000];
static i386_cpu c={.eflags=2,.mem=mem,.base=0x400000,.size=sizeof mem};
static HANDLE in, out;
static unsigned char *ptr(uint32_t a,uint32_t n){
    if(a<c.base || n>c.size || a-c.base>c.size-n) ExitProcess(81);
    return mem+a-c.base;
}
static uint32_t word(uint32_t a){
    unsigned char *p=ptr(a,4);
    return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void store(uint32_t a,DWORD v){
    unsigned char *p=ptr(a,4);
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));
}
static int equal(const unsigned char *a, const char *b){
    while(*b && *a==(unsigned char)*b){a++;b++;}
    return !*a && !*b;
}
void entry(void){
    for(unsigned i=0;i<sizeof guest;i++)mem[i]=guest[i];
    c.eip=GUEST_ENTRY;c.r[4]=0x4ff000;
    for(unsigned step=0;step<4096;step++){
        uint32_t sp=c.r[4], a[7]={0}, v=0, n=0;
        HANDLE h;
        DWORD done=0;
        switch(c.eip){
        case ExitProcess_TRAP:
            v=word(sp+4); if(v>1)ExitProcess(82); ExitProcess(v);
        case CreateFileA_TRAP:{
            n=7;for(unsigned i=0;i<n;i++)a[i]=word(sp+4+i*4);
            if(a[2] || a[3] || a[5]!=128 || a[6])ExitProcess(83);
            const unsigned char *s=ptr(a[0],sizeof "throttle-out.bin");
            if(equal(s,"throttle-in.bin") && a[1]==GENERIC_READ && a[4]==OPEN_EXISTING){
                in=CreateFileA("throttle-in.bin",GENERIC_READ,0,0,OPEN_EXISTING,128,0);
                v=in==INVALID_HANDLE_VALUE ? UINT32_MAX:101;
            }else if(equal(s,"throttle-out.bin") && a[1]==GENERIC_WRITE && a[4]==CREATE_ALWAYS){
                out=CreateFileA("throttle-out.bin",GENERIC_WRITE,0,0,CREATE_NEW,128,0);
                v=out==INVALID_HANDLE_VALUE ? UINT32_MAX:102;
            }else ExitProcess(84);
            break;}
        case ReadFile_TRAP: case WriteFile_TRAP:
            n=5;for(unsigned i=0;i<n;i++)a[i]=word(sp+4+i*4);
            if(a[2]!=4 || a[4])ExitProcess(85);
            if(c.eip==ReadFile_TRAP && a[0]==101 && in && in!=INVALID_HANDLE_VALUE) v=ReadFile(in,ptr(a[1],4),4,&done,0);
            else if(c.eip==WriteFile_TRAP && a[0]==102 && out && out!=INVALID_HANDLE_VALUE) v=WriteFile(out,ptr(a[1],4),4,&done,0);
            else ExitProcess(86);
            store(a[3],done);
            break;
        case CloseHandle_TRAP:
            n=1;a[0]=word(sp+4);
            if(a[0]==101){h=in;in=0;}else if(a[0]==102){h=out;out=0;}else ExitProcess(87);
            if(!h || h==INVALID_HANDLE_VALUE)ExitProcess(88);
            v=CloseHandle(h);break;
        default:{
            int code=0;
            for(unsigned i=0;i<sizeof code_ranges/sizeof code_ranges[0];i++) if(c.eip>=code_ranges[i][0] && c.eip<code_ranges[i][1])code=1;
            if(!code || i386_step(&c))ExitProcess(89);
            continue;}
        }
        c.eip=word(sp);c.r[0]=v;c.r[4]=sp+4*(n+1);
    }
    ExitProcess(90);
}
