typedef unsigned int u32;
u32 score(u32 points, u32 multiplier, u32 bonus, u32 mask) {
    return (points*multiplier+bonus) & mask;
}
