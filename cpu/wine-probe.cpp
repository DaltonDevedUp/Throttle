// Loaded only by the isolated ARM64 Wine loader, before Windows initialization.
#include "translator.h"
#include "fixtures.h"
#include <cstdio>
#include <exception>
#include <sys/sysctl.h>
using namespace throttle;

extern "C" int throttle_wine_probe(Native clockCall, const Word *trace) noexcept {
    try {
        int translated=-1;
        size_t size=sizeof(translated);
        if(sysctlbyname("sysctl.proc_translated",&translated,&size,nullptr,0) || translated!=0){
            std::fprintf(stderr,"Cannot verify native Apple silicon execution\n");
            return 1;
        }
        Translator jit;
        auto block=jit.compile(bridge_x64,bridge_entry,0);
        for(Word i=0;i<4096;++i){
            Word a=0x123456789abcdef0ULL*i, b=15+i, c=9^i, d=37-i;
            auto r=jit.run(block,a,b,c,d,nullptr,0,2,clockCall);
            // Each row is RCX, RDX, R8, R9, then the actual Wine time result.
            if(r.fault || trace[0]!=a || trace[1]!=b || trace[2]!=c || trace[3]!=d ||
               !trace[4] || trace[5]!=trace[4] || trace[6]!=d || trace[7]!=b ||
               trace[8]!=c || !trace[9] || r.value!=trace[9]+a){
                std::fprintf(stderr,"Wine callback trace mismatch at %llu (fault %llu)\n",i,r.fault);
                return 1;
            }
        }
        std::printf("PASS  native ARM64 Wine loader, x64 JIT, 8192 NtQuerySystemTime calls and checked returns\n");
        return 0;
    } catch(const std::exception &e) {
        std::fprintf(stderr,"Wine probe failed: %s\n",e.what());
        return 1;
    }
}
