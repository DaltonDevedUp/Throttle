#include "cases.h"
#include "translator.h"
#include "fixtures.h"
#include <chrono>
#include "workload.h"
#include <stdexcept>
#include <cstring>
using namespace throttle;
extern "C" Word check_host_regs(Entry entry,Word *status,Word *snapshot);
static void require(bool ok,const char *what){if(!ok) throw std::runtime_error(what);}
extern "C" Word clobber_native(Word,Word,Word,Word) noexcept;
static unsigned callbacks=0;
static Word combineNative(Word a,Word b,Word c,Word d) noexcept {
    ++callbacks;
    return (a*b+c)^d;
}
static void benchmark(Block block){
    using Clock=std::chrono::steady_clock;
    Small data[ELEMENTS];
    fill_buffer(data);
    for(unsigned round=0;round<=ROUNDS;round++){
        double ns[2];
        Word sum[2]={};
        for(unsigned j=0;j<2;j++){
            unsigned mode=(j+round)%2;
            auto start=Clock::now();
            if(mode==0) sum[0]=baseline(data);
            else for(unsigned i=0;i<ITERATIONS;i++){
                auto result=Translator::run(block,0,ELEMENTS,i+1,sum[1],data,sizeof data);
                require(!result.fault,"benchmark execution fault");
                sum[1]=result.value;
            }
            ns[mode]=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/ITERATIONS;
        }
        require(sum[0]==sum[1],"benchmark mismatch");
        if(round) printf("%.5f %.5f %016llx\n",ns[0],ns[1],sum[0]);
    }
}

int main(int argc,char **argv) try {
    bool rows=argc==2 && !strcmp(argv[1],"--rows");
    bool bench=argc==2 && !strcmp(argv[1],"--bench");
    if(argc>1 && !rows && !bench) return 64;
    Translator jit;
    Block blocks[WORKLOADS];
    const Bytes *sources[]={&motion_x64,&bounce_x64,&score_x64,&samples_x64,&step_x64,&nested_x64,&recur_x64,&preserve_x64,&bridge_x64};
    const size_t entries[]={motion_entry,bounce_entry,score_entry,samples_entry,step_entry,nested_entry,recur_entry,preserve_entry,bridge_entry};
    const char *names[]={"motion","bounce","score","samples","step","nested","recur","preserve","bridge"};
    for(int k=0;k<WORKLOADS;k++){
        auto &b=blocks[k];
        b=jit.compile(*sources[k],entries[k]);
        require(jit.compile(*sources[k],entries[k]).entry==b.entry,"cache reuse failed");
        if(!rows && !bench) printf("%-8s %3zu x64 bytes  %2zu instructions  %3zu ARM64 bytes\n",
                        names[k],sources[k]->size(),b.instructions,b.nativeBytes);
    }
    if(bench) {benchmark(blocks[3]);return 0;}
    // The first symbol in bridge.c is combine, at byte zero.
    auto bound=jit.compile(bridge_x64,bridge_entry,0);
    require(bound.entry!=blocks[8].entry && bound.entry==jit.compile(bridge_x64,bridge_entry,0).entry,
            "native binding cache key");
    Word seed=275;
    for(unsigned i=0;i<CASES;i++){
        auto x=inputs(i,&seed);
        Word ref[WORKLOADS],got[WORKLOADS];
        reference(&x,ref);
        for(int k=0;k<WORKLOADS;k++){
            Result r=k==4?jit.run(blocks[k],x.fp[0],x.fp[1],x.fp[2],x.fp[3]):
                     k==3?jit.run(blocks[k],0,x.d,x.c,x.a,x.data,sizeof(x.data)):
                           jit.run(blocks[k],x.a,x.b,x.c,x.d);
            if(r.fault || r.value!=ref[k]){
                fprintf(stderr,"%s case %u: got %llx expected %llx fault %llu\n",
                        names[k],i,r.value,ref[k],r.fault);
                return 1;
            }
            got[k]=r.value;
        }
        auto viaHost=jit.run(bound,x.a,x.b,x.c,x.d,nullptr,0,2,combineNative);
        require(!viaHost.fault && viaHost.value==got[8] && callbacks==2*(i+1),"native bridge mismatch");
        if(rows) print_row(got);
    }
    unsigned rejected=0;
    auto reject=[&](const Bytes &code,size_t entry){
        try{jit.compile(code,entry);}
        catch(const std::invalid_argument&){++rejected;return;}
        throw std::runtime_error("invalid input accepted");
    };
    reject(nested_x64,nested_entry+1);
    reject(nested_x64,nested_x64.size());
    for(auto &bad:std::vector<Bytes>{{0xf3,0x0f,0x59,0,0xc3},{0x66,0x0f,0x6e,0xc4,0xc3},{},{0x48},{0x90},{0x0f,0x05,0xc3},{0xff,0xe0,0xc3},
        {0xeb,0xfe},{0xeb,0xff,0xc3},{0x74,0x00,0xc3},{0xeb,0x03,0x48,0x85,0xc9,0x74,0,0xc3},
        {0x48,0x8b,0x01,0xc3},{0x48,0x89,0xcc,0xc3},
        {0xe8,0,0,0},{0xe8,1,0,0,0,0xc3},{0xe8,0xfc,0xff,0xff,0xff,0xc3},
        {0x48,0x83,0xec,1,0xc3},{0x48,0x8b,0x44,0x24,0xf8,0xc3},
        {0x48,0x8b,0x44,0x24,4,0xc3},{0xff,0xd0,0xc3}}) reject(bad,0);
    unsigned checks=0;
    auto check=[&](bool ok,const char *what){require(ok,what);++checks;};
    auto fault=[&](const Bytes &code,Word expected,const char *what){
        auto result=jit.run(jit.compile(code),123,0,0,0);
        check(result.fault==expected && result.value==0,what);
    };
    auto invalidBinding=[&](auto action){
        try { action(); }
        catch(const std::invalid_argument&) { ++rejected; return; }
        throw std::runtime_error("invalid native binding accepted");
    };
    invalidBinding([&]{jit.compile(bridge_x64,bridge_entry,bridge_entry);});
    invalidBinding([&]{jit.compile({0xe8,0xfc,0xff,0xff,0xff,0xc3},0,1);});
    invalidBinding([&]{jit.run(bound,1,2,3,4);});
    invalidBinding([&]{jit.run(blocks[8],1,2,3,4,nullptr,0,2,combineNative);});
    check(jit.run(bound,5,6,7,8,nullptr,0,0,combineNative).fault==1 && callbacks==2*CASES,
          "budget blocked first callback");
    check(jit.run(bound,5,6,7,8,nullptr,0,1,combineNative).fault==1 && callbacks==2*CASES+1,
          "budget blocked second callback");
    auto misaligned=jit.compile({0xe8,1,0,0,0,0xc3,0xc3},0,6);
    check(jit.run(misaligned,1,2,3,4,nullptr,0,1,combineNative).fault==3 && callbacks==2*CASES+1,
          "invalid frame entered callback");
    check(jit.run(bound,5,6,7,8,nullptr,0,2,clobber_native).value==82,"rebinding cached block");
    // Keep a scalar lane and input region live across a destructive callback.
    auto live=jit.compile({0xc3,0x48,0x83,0xec,40,0x66,0x0f,0x6e,0xfa, // movd xmm7,edx
                           0xe8,0xf2,0xff,0xff,0xff,0x66,0x0f,0x7e,0xf8, // call 0, movd eax,xmm7
                           0x8b,0x11,0x48,0x01,0xd0,0x48,0x83,0xc4,40,0xc3},1,0);
    Small region[]={7,13};
    check(jit.run(live,4,100,0,0,region,sizeof(region),1,clobber_native).value==113,
          "scalar and memory after callback");
    check(jit.run(live,8,100,0,0,region,sizeof(region),1,clobber_native).fault==2,
          "bounds after callback");
    auto nestedHost=jit.compile(nested_x64,nested_entry,0);
    check(jit.run(nestedHost,3,4,5,6,nullptr,0,2,clobber_native).value==86,
          "return through guest caller after native callback");
    // Each register must begin at zero, independent of its host sentinel.
    // Test every pair individually and all together, including a budget exit.
    Bytes sum;
    auto hostCheck=[&](Bytes code,bool exhaust){
        if(exhaust) code.insert(code.end(),{0xeb,0xfe});
        code.push_back(0xc3);
        auto block=jit.compile(code);
        check(!block.needsStack,"host probe requires stackless code");
        Word status=2,snapshot[8]={};
        Word result=check_host_regs(block.entry,&status,snapshot);
        check(status==Word(exhaust) && result==0,"guest register initialization");
        for(unsigned i=0;i<8;i++)
            check(snapshot[i]==19+i,"host register restoration");
    };
    for(unsigned n:{3,5,6,7,12,13,14,15}){
        // add rax, reg
        Bytes addReg={uint8_t(n<8?0x48:0x4c),0x01,uint8_t(0xc0|((n&7)<<3))};
        hostCheck(addReg,false);
        sum.insert(sum.end(),addReg.begin(),addReg.end());
    }
    hostCheck(sum,false);
    hostCheck(sum,true);
    check(jit.run(blocks[7],42,8,9,10,nullptr,0,0).fault==1,"saved register call budget");
    check(jit.run(blocks[7],42,8,9,10,nullptr,0,1).value==preserve(42,8,9,10),"saved register call");
    fault({0x41,0x57,0xc3},4,"unbalanced saved register");
    auto finish=jit.compile(nested_x64,0);
    check(finish.entry!=blocks[5].entry && jit.run(finish,7,9,0,0).value==63,"entry cache key");
    check(!blocks[3].needsStack && blocks[5].needsStack,"stack allocation selection");
    check(jit.run(jit.compile({0x51,0x58,0xc3}),123,0,0,0).value==123,"push/pop");
    check(jit.run(jit.compile({0x48,0x89,0x4c,0x24,32,0x48,0x8b,0x44,0x24,32,0xc3}),
                  123,0,0,0).value==123,"last home slot");
    fault({0x51,0xc3},4,"unbalanced frame");
    fault({0x58,0xc3},4,"pop return slot");
    fault({0x48,0x89,0x0c,0x24,0xc3},4,"overwrite return slot");
    fault({0x48,0x89,0x4c,0x24,40,0xc3},3,"past home space");
    fault({0x48,0x83,0xc4,8,0xc3},3,"past frame");
    fault({0x48,0x83,0xec,32,0xe8,1,0,0,0,0xc3,0xc3},3,"misaligned call");
    fault({0x48,0x83,0xec,8,0xe8,1,0,0,0,0xc3,0xc3},3,"missing home space");
    check(jit.run(blocks[5],1,2,3,4,nullptr,0,1).fault==1,"call budget");
    check(jit.run(blocks[5],1,2,3,4,nullptr,0,2).value==11,"exact call budget");
    check(jit.run(blocks[6],2,1,1,127,nullptr,0,126).fault==1,"recursive budget");
    check(jit.run(blocks[6],2,1,1,127,nullptr,0,127).value==129,"deep return");
    check(jit.run(blocks[6],2,1,1,128).fault==3,"stack exhaustion");
    check(jit.run(blocks[6],2,1,1,0,nullptr,0,0).value==2,"zero budget leaf");
    check(jit.run(jit.compile({0xeb,0xfe,0xc3}),0,0,0,0,nullptr,0,2).fault==1,"loop guard");
    check(jit.run(blocks[0],1,2,3,3,nullptr,0,1).fault==1,"budget underflow");
    check(!jit.run(blocks[0],1,2,3,3,nullptr,0,2).fault,"budget boundary");
    Small data[]={17,32};
    check(jit.run(blocks[3],0,3,1,0,data,sizeof(data)).fault==2,"past end");
    check(jit.run(blocks[3],~0ULL,1,1,0,data,sizeof(data)).fault==2,"offset wrap");
    check(jit.run(blocks[3],0,1,1,0,data,3).fault==2,"short buffer");
    check(jit.run(blocks[3],4,1,1,0,data,sizeof(data)).value==32,"last element");
    // Two loops exercise relocation after inserting two independent budget guards.
    auto two=jit.compile({0x48,0x83,0xe9,1,0x75,0xfa,0x48,0x83,0xea,1,0x75,0xfa,0xc3});
    check(jit.run(two,3,4,0,0,nullptr,0,4).fault==1,"shared budget");
    check(!jit.run(two,3,4,0,0,nullptr,0,5).fault,"two-loop exit");
    auto low=jit.compile({0x48,0x89,0xc8,0x31,0xd0,0xc3});
    check(jit.run(low,~0ULL,0xff,0,0).value==0xffffff00ULL,"32-bit zero extension");
    auto add=jit.compile({0x48,0x8b,0xc1,0x48,0x83,0xc0,0x80,0xc3});
    check(jit.run(add,3,0,0,0).value==3ULL-128,"signed immediate");
    check(jit.run(blocks[3],0,0,8,17,nullptr,0,0).value==17,"empty array");
    if(!rows) printf("PASS  %d native comparisons, %d bridge comparisons, %u rejected inputs, %u execution checks\n",CASES*WORKLOADS,CASES,rejected,checks);
    return 0;
} catch(const std::exception& e) {fprintf(stderr,"Throttle CPU: %s\n",e.what());return 1;}
