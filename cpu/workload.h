#pragma once
// Same data and loop-carried checksum on both hosts. The input stays in cache.
#define ITERATIONS 100000u
#define ROUNDS 7u
#define ELEMENTS 64u
static void fill_buffer(Small *data) {
    Word seed=7;
    for(unsigned i=0;i<ELEMENTS;i++) data[i]=(Small)(generate(&seed)>>32);
}
static Word baseline(const Small *data) {
    Word sum=0;
    for(unsigned i=0;i<ITERATIONS;i++) sum=samples(data,ELEMENTS,i+1,sum);
    return sum;
}
