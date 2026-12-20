#include "translator.h"
#include <cstdio>
int main(){
    throttle::Translator t;
    auto block=t.compile({0x48,0x89,0xc8,0x48,0x01,0xd0,0xc3});
    for(Word i=0;i<11;i++){
        auto actual=t.run(block,i,i+7,0,0);
        if(actual.fault || actual.value!=2*i+7) return 3;
    }
    std::puts("ARM64 PE: 11/11 x64 add results via Throttle JIT"); return 0;
}
