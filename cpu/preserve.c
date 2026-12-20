// Force the Win64 build to keep eight different values live across a call.
// The ARM64 reference evaluates the same unsigned arithmetic in plain C.
typedef unsigned long long U;
#ifdef _WIN64
#define KEEP(name, reg, expr) register U name __asm__(reg) = (expr)
#define LIVE() __asm__ volatile("" : "+r"(a), "+r"(b), "+r"(c), "+r"(d), \
                                    "+r"(e), "+r"(f), "+r"(g), "+r"(h))
#else
#define KEEP(name, reg, expr) U name = (expr)
#define LIVE() ((void)0)
#endif

__attribute__((noinline)) static U scramble(U x, U y) {
#ifdef _WIN64
    __asm__ volatile(
        "xor %%ebx, %%ebx\n\txor %%ebp, %%ebp\n\t"
        "xor %%edi, %%edi\n\txor %%esi, %%esi\n\t"
        "xor %%r12d, %%r12d\n\txor %%r13d, %%r13d\n\t"
        "xor %%r14d, %%r14d\n\txor %%r15d, %%r15d"
        ::: "rbx","rbp","rdi","rsi","r12","r13","r14","r15","cc");
#endif
    return x * y;
}
U preserve(U x, U y, U z, U w) {
    KEEP(a,"rbx",x);
    KEEP(b,"rbp",y);
    KEEP(c,"rdi",z);
    KEEP(d,"rsi",w);
    KEEP(e,"r12",x ^ y);
    KEEP(f,"r13",y ^ z);
    KEEP(g,"r14",z ^ w);
    KEEP(h,"r15",w ^ x);
    LIVE();
    U result = scramble(a,b);
    LIVE();
    return (((((((result ^ a) + b) ^ c) + d) ^ e) + f) ^ g) + h;
}
