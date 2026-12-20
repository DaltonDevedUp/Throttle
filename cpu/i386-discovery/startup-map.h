/* Private, synchronous, single guest-thread owned-fixture loader test only.
 * Pinned Darwin WoW64 window (not an identity map). No mapping changes. */
#ifndef THROTTLE_STARTUP_MAP_H
#define THROTTLE_STARTUP_MAP_H
__declspec(dllimport) LONG WINAPI NtQueryVirtualMemory(HANDLE,const void *,ULONG,void *,SIZE_T,SIZE_T *);
static uint8_t *startup_map(void *ctx,uint32_t addr,uint32_t n,int access) {
    (void)ctx;
    if (!n || addr<0x10000 || (uint64_t)addr+n>GUEST_SIZE ||
        !access || (access & ~(I386_READ|I386_WRITE|I386_EXEC))) return 0;
    uintptr_t start=GUEST_BASE+addr, end=start+n, p=start;
    while (p<end) {
        MEMORY_BASIC_INFORMATION m;
        if (NtQueryVirtualMemory((HANDLE)-1,(void *)p,0,&m,sizeof(m),0)<0 ||
            m.State!=MEM_COMMIT || (m.Protect&PAGE_GUARD)) return 0;
        /* Reject execute-only pages: an interpreter must read instruction bytes. */
        int a;
        switch (m.Protect & 255) {
        case PAGE_READONLY: a=I386_READ; break;
        case PAGE_READWRITE: case PAGE_WRITECOPY: a=I386_READ|I386_WRITE; break;
        case PAGE_EXECUTE_READ: a=I386_READ|I386_EXEC; break;
        case PAGE_EXECUTE_READWRITE: case PAGE_EXECUTE_WRITECOPY: a=I386_READ|I386_WRITE|I386_EXEC; break;
        default:return 0;
        }
        uintptr_t base=(uintptr_t)m.BaseAddress;
        if ((access&a)!=access || base>p || p-base>=m.RegionSize) return 0;
        size_t span=m.RegionSize-(p-base);
        p+=span<end-p ? span : end-p;
    }
    return (uint8_t *)start;
}
static uint32_t startup_fs(void) {
    /* Pinned include/winternl.h TEB64.WowTebOffset; wow64_private.h
     * NtCurrentTeb32(); virtual.c init_teb() TEB32.Tib.Self. */
    uintptr_t native=(uintptr_t)NtCurrentTeb();
    LONG offset=*(const LONG *)(native+0x180c);
    uintptr_t teb=native+(intptr_t)offset;
    if (!offset || teb<GUEST_BASE+0x10000 || teb>GUEST_BASE+GUEST_SIZE-0x1c) {
        DbgPrint("THROTTLE_WOW32_MAP:teb-outside-window native=%p offset=%ld target=%p\n",(void *)native,offset,(void *)teb);
        bad("fs-teb-outside-window",0);
    }
    uint32_t addr=(uint32_t)(teb-GUEST_BASE);
    uint8_t *self=startup_map(0,addr+0x18,4,I386_READ);
    if (!self || *(const uint32_t *)self!=addr) bad("fs-teb-self",0);
    return addr;
}
#endif
