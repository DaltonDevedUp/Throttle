#include "../translator.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
using namespace throttle;
Bytes read(const char* p){std::ifstream f(p,std::ios::binary);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char**argv){
 if(argc!=6)return 2;
 auto code=read(argv[1]), data=read(argv[2]);
 auto entry=std::stoul(argv[3]), crva=std::stoul(argv[4]), drva=std::stoul(argv[5]);
 Translator t;
 auto block=t.compileImage(code,entry,crva,drva);
 std::mt19937_64 rng(57);
 for(int i=0;i<2048;i++){
   Word a=rng(),b=rng(),c=rng(),d=rng();
   auto r=t.run(block,a,b,c,d,data.data(),data.size());
   if(r.fault||r.value!=((a*0xbadecc24d836ec27ULL)^(b*0x5fa13bdc627c48e1ULL)^c^d))return 1;
 }
 if(t.run(block,1,2,3,4,data.data(),15).fault!=2||t.run(block,1,2,3,4,nullptr,0).fault!=2)return 3;
 try { (void)t.compileImage(code,entry,crva,drva+16); return 4; } catch(const std::invalid_argument&) {}
 puts("PASS: 2048 RIP-relative image-data comparisons; missing/partial/misplaced views rejected.");
}
