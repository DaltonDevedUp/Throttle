#include "../translator.h"
#include <fstream>
#include <iterator>
#include <cstdio>
#include <random>
using namespace throttle;
int main(int argc,char**argv){
 if(argc!=3)return 2;
 std::ifstream f(argv[1],std::ios::binary); Bytes bytes((std::istreambuf_iterator<char>(f)),{}); Translator t;
 auto blk=t.compile(bytes,std::stoul(argv[2]));
 auto rootRead=t.compile({0x48,0x8b,0x44,0x24,0x28,0xc3});
 // Reserve only 40 bytes; the child's sixth arg would alias caller's return address.
 auto crosses=t.compile({0x48,0x83,0xec,0x28,0xe8,5,0,0,0,0x48,0x83,0xc4,0x28,0xc3,0x48,0x8b,0x44,0x24,0x30,0xc3});
 if(t.run(rootRead,0,0,0,0).fault!=3||t.run(crosses,0,0,0,0).fault!=3)return 3;
 std::mt19937_64 rng(0xdead714e);
 for(int i=0;i<2048;i++){Word a=rng(),b=rng(),c=rng(),d=rng(); auto r=t.run(blk,a,b,c,d); if(r.fault||r.value!=((a*b)^(c*d))+(a^d)*(b^c))return 1;}
 puts("PASS: native ARM64 Throttle translated the second PE entry, 2048 differential vectors and 2 frame-boundary negatives.");
}
