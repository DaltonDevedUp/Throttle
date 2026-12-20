// Keep a real four-argument call in the Windows reference executable.
typedef unsigned long long U;
#ifdef _WIN64
__attribute__((noipa))
#else
__attribute__((noinline))
#endif
static U combine(U a, U b, U c, U d) {
    return (a * b + c) ^ d;
}
U bridge(U a, U b, U c, U d) {
    volatile U saved = a;
    U first = combine(a,b,c,d);
    return combine(first,d,b,c) + saved;
}
