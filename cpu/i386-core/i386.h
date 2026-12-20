#ifndef THROTTLE_I386_H
#define THROTTLE_I386_H
#include <stdint.h>
typedef struct {
    uint32_t r[8], eip, eflags; /* EAX ECX EDX EBX ESP EBP ESI EDI */
    uint8_t *mem;
    uint32_t base,size;
} i386_cpu;
enum { I386_OK=0, I386_MEMORY=-1, I386_UNSUPPORTED=-2, I386_ARGUMENT=-3 };
/* Performs one bounded guest instruction. Errors leave guest state unchanged. */
int i386_step(i386_cpu *cpu);
enum { I386_READ=1, I386_WRITE=2, I386_EXEC=4 };
typedef struct {
    void *ctx;
    /* Validate the whole span for access before returning contiguous bytes. */
    uint8_t *(*map)(void *ctx,uint32_t addr,uint32_t size,int access);
    uint32_t fs_base;
} i386_bus;
int i386_step_mapped(i386_cpu *cpu,const i386_bus *bus);
typedef struct { uint8_t xmm[8][16]; } i386_xstate;
int i386_step_ext(i386_cpu *cpu,const i386_bus *bus,i386_xstate *xstate);
#endif
