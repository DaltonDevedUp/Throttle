// The noinline helpers keep two real Win64 calls and a live local in each frame.
typedef unsigned long long U;
__attribute__((noinline)) static U finish(U x, U gain) {
    return x * gain;
}
__attribute__((noinline)) static U advance(U x, U velocity, U ticks) {
    volatile U saved = x;
    return finish(velocity, ticks) + saved;
}
__attribute__((noinline)) U nested(U x, U velocity, U ticks, U bonus) {
    volatile U saved = bonus;
    return advance(x, velocity, ticks) + saved;
}
