/* Test-only continuation. Leave the earlier ABI and nine-step gates intact. */
#define BTCpuSimulate BTCpuLegacyDiagnostic
#include "../i386-discovery/first-simulation.c"
#undef BTCpuSimulate
#include "../i386-core/i386.h"
#include "../i386-discovery/startup-map.h"

#ifndef STARTUP_BUDGET
#define STARTUP_BUDGET 4096u
#endif
#ifdef STARTUP_ALLOW_HEAP_SERVICE
#include "wine-gate.h"
#endif
static uint32_t rd32(const unsigned char *p){
    return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
EXP void BTCpuSimulate(void) {
    USHORT machine=0;
    void *area=0;
    LONG status=RtlWow64GetCurrentCpuArea(&machine,&area,0);
    if(status<0 || machine!=IMAGE_FILE_MACHINE_I386 || !area) bad("continue-context",status);
    WOW64_CONTEXT *c=area;
    i386_cpu cpu={{c->Eax,c->Ecx,c->Edx,c->Ebx,c->Esp,c->Ebp,c->Esi,c->Edi},c->Eip,c->EFlags,0,0,0};
    /* Wine supplies i386 FXSAVE state in WOW64_CONTEXT. The first XMM
     * register begins at byte 160 (the saved x87 register array precedes it).
     * This bounded engine discards its local state only on terminal diagnostics. */
    i386_xstate x;
    for(unsigned reg=0;reg<8;reg++) for(unsigned j=0;j<16;j++)
        x.xmm[reg][j]=c->ExtendedRegisters[160+16*reg+j];
    /* Pinned guest ntdll RVAs, as independently verified by the harness. */
    uint32_t ntdll_base=c->Eip-0x4de60;
    i386_bus bus={0,startup_map,startup_fs()};
    static const unsigned char expected[]={0x66,0x90,0x55,0x89,0xe5,0x56,0x83,0xec,0x18,0x8b,0x75,0x08,0x8d,0x86,0xb0,0,0,0,0x89,0x44,0x24,0x04,0x89,0x34,0x24,0xe8};
    unsigned char *start=bus.map(bus.ctx,cpu.eip,sizeof(expected),I386_EXEC);
    if(!start) bad("continue-unmapped-start",0);
    for(unsigned i=0;i<sizeof(expected);++i) if(start[i]!=expected[i]) bad("unexpected-loader-start",0);
    DbgPrint("THROTTLE_WOW32_RUN:begin machine=%04x ip=%08x fs=%08x\n",machine,cpu.eip,bus.fs_base);
    for(unsigned n=0;n<STARTUP_BUDGET;n++) {
        /* Both BOP addresses are readonly tokens made by BTCpuProcessInit;
         * their marker bytes are not executable guest code. Never manufacture
         * a return when an unmapped gateway is reached. */
        uint32_t token=(uint32_t)((ULONG_PTR)bop-GUEST_BASE);
        if(cpu.eip==token || cpu.eip==token+2) {
            if(cpu.eip==token && cpu.r[0]==0x18) {
                const unsigned char *f=bus.map(bus.ctx,cpu.r[4],32,I386_READ);
                if(!f || rd32(f)!=ntdll_base+0x4c41c || cpu.r[2]!=ntdll_base+0x4d370)
                    bad("unexpected-allocation-stub",0);
                const unsigned char *base=bus.map(bus.ctx,rd32(f+12),4,I386_READ);
                const unsigned char *sz=bus.map(bus.ctx,rd32(f+20),4,I386_READ);
                if(!base || !sz) bad("allocation-in-out",0);
                DbgPrint("THROTTLE_WOW32_RUN:allocation-args handle=%08x baseptr=%08x base=%08x zerobits=%08x sizeptr=%08x size=%08x type=%08x protect=%08x\n",rd32(f+8),rd32(f+12),rd32(base),rd32(f+16),rd32(f+20),rd32(sz),rd32(f+24),rd32(f+28));
            }
#ifdef STARTUP_ALLOW_HEAP_SERVICE
            if(cpu.eip==token && cpu.r[0]==0x18){
                unsigned id=cpu.r[0];
                int gs=startup_wine_gate(&cpu,&bus,c);
                if(gs==1) {
                    DbgPrint("THROTTLE_WOW32_RUN:gateway-return n=%u id=%08x result=%08x ip=%08x sp=%08x\n",n,id,cpu.r[0],cpu.eip,cpu.r[4]);
                    --n; /* host service dispatch is not an x86 instruction */
                    continue;
                }
                DbgPrint("THROTTLE_WOW32_RUN:gateway-refused status=%d\n",gs);
            }
#endif
            DbgPrint("THROTTLE_WOW32_RUN:gateway-stop n=%u ip=%08x kind=%s id=%08x sp=%08x\n",n,cpu.eip,cpu.eip==token?"sys":"unix",cpu.r[0],cpu.r[4]);
            stop(100);
        }
        unsigned char *code=bus.map(bus.ctx,cpu.eip,1,I386_EXEC);
        if(!code) bad("continue-exec-map",0);
        DbgPrint("THROTTLE_WOW32_RUN:state n=%u ip=%08x sp=%08x bp=%08x ax=%08x si=%08x flags=%08x byte=%02x\n",n,cpu.eip,cpu.r[4],cpu.r[5],cpu.r[0],cpu.r[6],cpu.eflags,code[0]);
        if(cpu.eip==ntdll_base+0x214b3 && cpu.r[3]<=0xffffff90) {
            const unsigned char *mark=bus.map(bus.ctx,cpu.r[3]+0x6c,4,I386_READ);
            if(mark) DbgPrint("THROTTLE_WOW32_RUN:heap-readback base=%08x offset=0000006c value=%08x\n",cpu.r[3],rd32(mark));
        }
        uint32_t oldip=cpu.eip;
        int result=i386_step_ext(&cpu,&bus,&x);
        if(!result && n==9 && code[0]==0xe8) {
            unsigned char *top=bus.map(bus.ctx,cpu.r[4],4,I386_READ);
            if(!top) bad("call-readback",0);
            uint32_t stacked=top[0]|(uint32_t)top[1]<<8|(uint32_t)top[2]<<16|(uint32_t)top[3]<<24;
            DbgPrint("THROTTLE_WOW32_RUN:call src=%08x dst=%08x sp=%08x stacked=%08x\n",oldip,cpu.eip,cpu.r[4],stacked);
        }
        if(result) {
            DbgPrint("THROTTLE_WOW32_RUN:stop n=%u ip=%08x status=%d\n",n,cpu.eip,result);
            stop(98);
        }
    }
    DbgPrint("THROTTLE_WOW32_RUN:budget-stop n=%u ip=%08x\n",STARTUP_BUDGET,cpu.eip);
    stop(99);
}
