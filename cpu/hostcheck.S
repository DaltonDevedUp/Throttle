// Test the raw JIT entry ABI independently of the C++ optimizer.
// Only use with blocks which require no guest stack or guest memory.
// x0 = entry, x1 = status/fuel, x2 = output register snapshot.
.text
.p2align 2
.globl _check_host_regs
_check_host_regs:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    stp x19, x20, [sp, #-16]!
    stp x21, x22, [sp, #-16]!
    stp x23, x24, [sp, #-16]!
    stp x25, x26, [sp, #-16]!
    stp x2, xzr, [sp, #-16]!
    mov x19, #19
    mov x20, #20
    mov x21, #21
    mov x22, #22
    mov x23, #23
    mov x24, #24
    mov x25, #25
    mov x26, #26
    mov x16, x0
    mov x7, x1
    mov x0, #0
    mov x1, #0
    mov x2, #0
    mov x3, #0
    mov x4, #0
    mov x5, #0
    mov x6, #0
    blr x16
    ldr x8, [sp], #16
    stp x19, x20, [x8]
    stp x21, x22, [x8, #16]
    stp x23, x24, [x8, #32]
    stp x25, x26, [x8, #48]
    ldp x25, x26, [sp], #16
    ldp x23, x24, [sp], #16
    ldp x21, x22, [sp], #16
    ldp x19, x20, [sp], #16
    ldp x29, x30, [sp], #16
    ret

// A valid host callback that deliberately destroys temporary registers.
.p2align 2
.globl _clobber_native
_clobber_native:
    mov x0, #77
    mov x1, xzr
    mov x2, xzr
    mov x3, xzr
    mov x4, xzr
    mov x5, xzr
    mov x6, xzr
    mov x7, xzr
    mov x8, xzr
    mov x9, xzr
    mov x10, xzr
    mov x11, xzr
    mov x12, xzr
    mov x13, xzr
    mov x14, xzr
    mov x15, xzr
    mov x16, xzr
    mov x17, xzr
    movi v7.16b, #0
    ret
