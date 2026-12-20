// Deliberately non-tail recursive for the call/return tests.
typedef unsigned long long U;
__attribute__((noinline)) U recur(U x, U inc, U factor, U depth) {
    if (!depth) return x;
    volatile U local = inc;
    return recur(x, inc, factor, depth - 1) * factor + local;
}
