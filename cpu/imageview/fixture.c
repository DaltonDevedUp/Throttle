typedef unsigned long long W;
static const volatile W constants[2]={0xbadecc24d836ec27ULL,0x5fa13bdc627c48e1ULL};
W entry(W a,W b,W c,W d) {W x=constants[0],y=constants[1]; __asm__("" : "+r"(x), "+r"(y)); return (a*x)^(b*y)^c^d;}
