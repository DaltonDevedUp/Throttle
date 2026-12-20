typedef unsigned long long u64;
// Reflect the excess travel at a boundary. Inputs are unsigned, scaled units.
u64 bounce(u64 position, u64 velocity, u64 limit, u64 drag) {
    u64 next=position+velocity;
    if (next > limit) next=limit-(next-limit);
    return next*drag >> 8;
}
