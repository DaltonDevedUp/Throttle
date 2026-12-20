#include "translator.h"
#include <cstdio>
// Package the exact bytes emitted by the existing translator for the ABI probe.
int main(){
    throttle::Translator t;
    auto b=t.compile({0x48,0x89,0xc8,0x48,0x01,0xd0,0xc3});
    auto data=reinterpret_cast<const unsigned char*>(b.entry);
    for(size_t i=0;i<b.nativeBytes;i++) std::printf("0x%02x,",data[i]);
}
