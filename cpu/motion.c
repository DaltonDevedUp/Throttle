// One fixed point simulation step. Win64 arguments are position, velocity,
// acceleration and the number of ticks. All arithmetic wraps modulo 2^64.
typedef unsigned long long u64;
u64 motion(u64 position, u64 velocity, u64 acceleration, u64 ticks) {
    while(ticks) {
        velocity += acceleration;
        position += velocity;
        --ticks;
    }
    return position;
}
