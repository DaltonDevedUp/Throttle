/* Pinned Wine 11.10 / owned i386 startup only. The separately allocated
 * read-only BOP is a token: address equality, not opcode bytes, identifies it.
 * Mirrors wow64cpu/cpu.c syscall_32to64; no Unix call or synthetic NTSTATUS. */
#ifndef THROTTLE_STARTUP_WINE_GATE_H
#define THROTTLE_STARTUP_WINE_GATE_H
__declspec(dllimport) LONG WINAPI Wow64SystemServiceEx(UINT,UINT *);
__declspec(dllimport) LONG WINAPI NtQueryVirtualMemory(HANDLE,const void *,ULONG,void *,SIZE_T,SIZE_T *);
static unsigned gate_word(const unsigned char *v) {
    return (unsigned)v[0]|((unsigned)v[1]<<8)|((unsigned)v[2]<<16)|((unsigned)v[3]<<24);
}
static int startup_wine_gate(i386_cpu *p,const i386_bus *bus,WOW64_CONTEXT *c) {
    unsigned tok=(unsigned)(ULONG_PTR)bop, sp=p->r[4], id=p->r[0];
    if(!bop || (p->eip!=tok && p->eip!=tok+2)) return 0;
    if(p->eip!=tok || id!=0x18) return -2; /* Pinned NtAllocateVirtualMemory only. */
    static unsigned permits;
    static struct { unsigned base, len, state; } regions[8];
    if(permits>=8) return -2;
    if(sp>0xffffffe0U || (sp&3)) return -1;
    unsigned char *frame=bus->map(bus->ctx,sp,32,I386_READ);
    if(!frame) return -1;
    unsigned next=gate_word(frame);
    unsigned basep=gate_word(frame+12), sizep=gate_word(frame+20), type=gate_word(frame+24);
    if(gate_word(frame+8)!=0xffffffffU || gate_word(frame+16) ||
       (type!=MEM_RESERVE && type!=(MEM_RESERVE|MEM_COMMIT) && type!=MEM_COMMIT) ||
       gate_word(frame+28)!=PAGE_READWRITE) return -2;
    /* The observed Wine loader heap call writes BaseAddress into the
     * existing private heap. All other allowlisted calls use stack slots. */
    if((basep&3) || (sizep&3) || basep==sizep ||
       sizep<sp || sizep-sp<32 || sizep-sp>1024 || next<12) return -1;
    BOOL heap_slot=basep<sp || basep-sp<32 || basep-sp>1024;
    if(heap_slot) {
        unsigned char *site=bus->map(bus->ctx,0x7bdb1a05,5,I386_EXEC);
        if(type!=MEM_COMMIT || next!=0x7bddc41c || gate_word(frame+4)!=0x7bdb1a0a ||
           !site || site[0]!=0xe8 || (0x7bdb1a0aU+gate_word(site+1))!=next-12) return -2;
        unsigned own=8;
        for(unsigned i=0;i<8;++i)
            if(regions[i].state==MEM_COMMIT && regions[i].len==0x10000 &&
               basep>=regions[i].base && basep-regions[i].base==0x460) { own=i; break; }
        MEMORY_BASIC_INFORMATION info;
        if(own==8) return -2;
        void *host=(void *)(GUEST_BASE+regions[own].base);
        if(NtQueryVirtualMemory((HANDLE)-1,host,0,&info,sizeof(info),0)<0 ||
           info.BaseAddress!=host || info.AllocationBase!=host || info.RegionSize!=regions[own].len ||
           info.State!=MEM_COMMIT || info.Protect!=PAGE_READWRITE || info.Type!=MEM_PRIVATE) return -2;
    }
    unsigned char *base=bus->map(bus->ctx,basep,4,I386_READ|I386_WRITE);
    unsigned char *size=bus->map(bus->ctx,sizep,4,I386_READ|I386_WRITE);
    if(!base || !size || !gate_word(size) || gate_word(size)>1048576) return -2;
    unsigned requested_base=gate_word(base), requested=gate_word(size), owner=8;
    if(heap_slot && (requested_base || requested!=0x50a0)) return -2;
    if(requested_base) {
        if(type!=MEM_COMMIT) return -2;
        for(unsigned i=0;i<8;++i)
            if(regions[i].state==MEM_RESERVE && regions[i].base==requested_base && regions[i].len==requested) { owner=i; break; }
        if(owner==8) return -2;
        void *host=(void *)(GUEST_BASE+requested_base);
        MEMORY_BASIC_INFORMATION info;
        if(NtQueryVirtualMemory((HANDLE)-1,host,0,&info,sizeof(info),0)<0 ||
           info.BaseAddress!=host || info.AllocationBase!=host ||
           info.State!=MEM_RESERVE || info.RegionSize!=requested) return -2;
    }
    /* Exact pinned guest stub: MOV EAX,id; MOV EDX,thunk; CALL EDX; RET 24. */
    unsigned char *stub=bus->map(bus->ctx,next-12,15,I386_EXEC);
    if(!stub || stub[0]!=0xb8 || gate_word(stub+1)!=id || stub[5]!=0xba ||
       stub[10]!=0xff || stub[11]!=0xd2 || stub[12]!=0xc2 || stub[13]!=24 || stub[14]) return -1;
    unsigned thunk=gate_word(stub+6);
    unsigned char *dispatch=bus->map(bus->ctx,thunk,6,I386_EXEC);
    if(!dispatch || dispatch[0]!=0xff || dispatch[1]!=0x25) return -1;
    unsigned char *slot=bus->map(bus->ctx,gate_word(dispatch+2),4,I386_READ);
    if(!slot || gate_word(slot)!=tok) return -1;
    unsigned call_index=permits++;
    c->Eax=id; c->Ecx=p->r[1]; c->Edx=p->r[2]; c->Ebx=p->r[3];
    c->Esp=sp+4; c->Ebp=p->r[5]; c->Esi=p->r[6]; c->Edi=p->r[7]; c->Eip=next; c->EFlags=p->eflags;
    c->Eax=(DWORD)Wow64SystemServiceEx(id,(UINT *)(frame+8));
    DbgPrint("THROTTLE_WOW32_RUN:ntalloc-wine status=%08lx base=%08x size=%08x type=%08x\n",
             (unsigned long)c->Eax,gate_word(base),gate_word(size),type);
    if(!c->Eax) {
        unsigned first=gate_word(base), len=gate_word(size);
        MEMORY_BASIC_INFORMATION info;
        void *host=(void *)(GUEST_BASE+first);
        if(first<0x10000 || len<requested || len>1048576 || (requested_base && (first!=requested_base || len!=requested)) || (ULONG_PTR)first+len>GUEST_SIZE ||
           NtQueryVirtualMemory((HANDLE)-1,host,0,&info,sizeof(info),0)<0 ||
           info.BaseAddress!=host || info.AllocationBase!=host || info.RegionSize<len || info.Type!=MEM_PRIVATE ||
           (type==MEM_RESERVE ? info.State!=MEM_RESERVE : (info.State!=MEM_COMMIT || info.Protect!=PAGE_READWRITE)))
            return -1;
        DbgPrint("THROTTLE_WOW32_RUN:ntalloc-mapped host=%p allocation=%p state=%08lx protect=%08lx region=%llu\n",
                 host,info.AllocationBase,(unsigned long)info.State,(unsigned long)info.Protect,
                 (unsigned long long)info.RegionSize);
        unsigned journal=owner<8 ? owner : call_index;
        regions[journal].base=first;
        regions[journal].len=len;
        regions[journal].state=info.State;
    }
    p->r[0]=c->Eax; p->r[1]=c->Ecx; p->r[2]=c->Edx; p->r[3]=c->Ebx;
    p->r[4]=c->Esp; p->r[5]=c->Ebp; p->r[6]=c->Esi; p->r[7]=c->Edi; p->eip=c->Eip; p->eflags=c->EFlags;
    return 1;
}
#endif
