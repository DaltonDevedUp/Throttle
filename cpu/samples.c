typedef unsigned long long u64;
u64 samples(const unsigned int *values, u64 count, u64 gain, u64 bias) {
    for(u64 i=0;i<count;i++) bias+=(u64)values[i]*gain;
    return bias;
}
