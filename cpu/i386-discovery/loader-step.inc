#include "../i386-core/i386.h"
__declspec(dllimport) LONG WINAPI NtQueryVirtualMemory(HANDLE,const void *,ULONG,void *,SIZE_T,SIZE_T *);
static BOOL mapped(const void *p,SIZE_T n,ULONG allowed) {
    MEMORY_BASIC_INFORMATION m;
    LONG s=NtQueryVirtualMemory((HANDLE)-1,p,0,&m,sizeof(m),0);
    if (s<0 || m.State!=MEM_COMMIT || (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)) ||
        !(m.Protect&allowed)) return FALSE;
    ULONG_PTR off=(ULONG_PTR)p-(ULONG_PTR)m.BaseAddress;
    return off<=m.RegionSize && n<=m.RegionSize-off;
}
static void step_loader(WOW64_CONTEXT *c) {
    /* Exact pinned loader prologue. Never allow arbitrary instructions to
     * address the enclosing view; only verified code and stack are touched. */
    static const unsigned char start[]={0x66,0x90,0x55,0x89,0xe5,0x56,0x83,0xec,0x18,
        0x8b,0x75,0x08,0x8d,0x86,0xb0,0,0,0,0x89,0x44,0x24,0x04,0x89,0x34,0x24};
    unsigned char *code=(void *)(GUEST_BASE+c->Eip);
    unsigned char *stack=(void *)(GUEST_BASE+c->Esp);
    if (c->Esp<0x10080 || c->Eip<=c->Esp || c->Eip>0xffffffd0 ||
        !mapped(code,sizeof(start)+1,PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY) ||
        !mapped(stack-128,144,PAGE_READWRITE))
        bad("step-memory",0);
    DbgPrint("THROTTLE_WOW32_STEP:input eip=%08lx esp=%08lx ebp=%08lx esi=%08lx eax=%08lx arg=%08lx\n",c->Eip,c->Esp,c->Ebp,c->Esi,c->Eax,
             (ULONG)stack[4]|((ULONG)stack[5]<<8)|((ULONG)stack[6]<<16)|((ULONG)stack[7]<<24));
    for (unsigned i=0;i<sizeof(start);i++) if (code[i]!=start[i]) {
        DbgPrint("THROTTLE_WOW32_STEP:unsupported eip=%08lx byte=%02x expected=%02x\n",c->Eip+i,code[i],start[i]);
        stop(98);
    }
    i386_cpu cpu={{c->Eax,c->Ecx,c->Edx,c->Ebx,c->Esp,c->Ebp,c->Esi,c->Edi},
        c->Eip+2,c->EFlags,stack-128,c->Esp-128,c->Eip-c->Esp+128+sizeof(start)};
    static const unsigned char offsets[]={2,3,5,6,9,12,18,22,25};
    DbgPrint("THROTTLE_WOW32_STEP:step 0 eip=%08lx bytes=6690 next=%08lx nop\n",c->Eip,cpu.eip);
    for (unsigned i=0;i<sizeof(offsets)-1;i++) {
        unsigned pc=cpu.eip;
        int s=i386_step(&cpu);
        if(s || cpu.eip!=c->Eip+offsets[i+1]) bad("bounded-step",s);
        DbgPrint("THROTTLE_WOW32_STEP:step %u eip=%08x opcode=%02x next=%08x esp=%08x ebp=%08x esi=%08x eax=%08x\n",
                 i+1,pc,code[offsets[i]],cpu.eip,cpu.r[4],cpu.r[5],cpu.r[6],cpu.r[0]);
    }
    DbgPrint("THROTTLE_WOW32_STEP:bounded-stop steps=9 eip=%08x next-byte=%02x (not app entry)\n",cpu.eip,code[25]);
    stop(97);
}
