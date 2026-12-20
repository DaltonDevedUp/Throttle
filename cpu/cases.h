#pragma once
#include <stdint.h>
#include <stdio.h>
typedef unsigned long long Word;
typedef unsigned int Small;
#ifdef __cplusplus
extern "C" {
#endif
Word bridge(Word,Word,Word,Word);
Word preserve(Word,Word,Word,Word);
Word nested(Word,Word,Word,Word);
Word recur(Word,Word,Word,Word);
Word motion(Word,Word,Word,Word);
Word bounce(Word,Word,Word,Word);
Small step(Small,Small,Small,Small);
Small score(Small,Small,Small,Small);
Word samples(const Small*,Word,Word,Word);
#ifdef __cplusplus
}
#endif
#define WORKLOADS 9
#define CASES 4096
struct Inputs { Word a,b,c,d; Small data[64],fp[4]; };
static Word generate(Word *state) {
    *state=*state*6364136223846793005ULL+1442695040888963407ULL;
    return *state;
}
static struct Inputs inputs(unsigned i, Word *seed) {
    struct Inputs x;
    x.a=generate(seed); x.b=generate(seed); x.c=generate(seed); x.d=generate(seed)%65;
    for(int j=0;j<64;j++) x.data[j]=(Small)(generate(seed)>>16);
    if(i==0) x.a=x.b=x.c=x.d=0;
    if(i==1) { x.a=x.b=x.c=~0ULL; x.d=64; }
    if(i==2) { x.a=1ULL<<63; x.b=0; x.c=x.a; x.d=1; }
    if(i==3) { x.a=42; x.b=3; x.c=44; x.d=64; }
    // Finite binary32 values with varying signs, mantissas and exponents.
    for(unsigned j=0;j<4;j++)
        x.fp[j]=(x.data[j]&0x807fffffu) | ((110u+(x.data[j]>>24)%34u)<<23);
    if(!i) for(unsigned j=0;j<4;j++) x.fp[j]=0;
    if(i==1){x.fp[0]=0x80000000u;x.fp[1]=0x80000000u;x.fp[2]=0x3f800000u;x.fp[3]=0x80000000u;}
    return x;
}
static void reference(const struct Inputs *x, Word out[WORKLOADS]) {
    out[8]=bridge(x->a,x->b,x->c,x->d);
    out[7]=preserve(x->a,x->b,x->c,x->d);
    out[5]=nested(x->a,x->b,x->c,x->d);
    out[6]=recur(x->a,x->b,x->c,x->d);
    out[0]=motion(x->a,x->b,x->c,x->d);
    out[1]=bounce(x->a,x->b,x->c,x->d);
    out[2]=score((Small)x->a,(Small)x->b,(Small)x->c,(Small)x->d);
    out[4]=step(x->fp[0],x->fp[1],x->fp[2],x->fp[3]);
    out[3]=samples(x->data,x->d,x->c,x->a);
}
static void print_row(const Word o[WORKLOADS]) {
    for(int i=0;i<WORKLOADS;i++) printf("%016llx%c",o[i],i+1==WORKLOADS?'\n':' ');
}
