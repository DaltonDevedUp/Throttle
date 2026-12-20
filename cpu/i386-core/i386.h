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
#endif
