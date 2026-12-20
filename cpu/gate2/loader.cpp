// Deliberately narrow, from-file PE32+ console runtime for owned tests only.
// No executable x64 mapping, arbitrary pointers, DLL loading, or OS memory sharing.
#include "wire.h"
#include "../translator.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
constexpr U64 stackLow=0x20000000, stackSize=65536;
[[noreturn]] void reject(const char *why) { throw std::runtime_error(why); }
U64 take(const Bytes &v,size_t p,unsigned n) {
    if(p>v.size() || n>v.size()-p || n>8) reject("truncated PE field");
    U64 x=0; for(unsigned i=0;i<n;i++) x|=U64(v[p+i])<<(8*i);
    return x;
}
void store(Bytes &v,size_t p,unsigned n,U64 x) {
    if(p>v.size() || n>v.size()-p || n>8) reject("out of bounds write");
    for(unsigned i=0;i<n;i++) v[p+i]=x>>(8*i);
}
std::string stringAt(const Bytes &v,size_t p) {
    std::string s;
    for(unsigned i=0;i<128;i++) {
        auto ch=take(v,p+i,1); if(!ch) return s;
        s.push_back(char(ch));
    }
    reject("unterminated import string");
}
struct Range {U64 lo,hi; bool executable;};
class VM {
    Bytes map, stack=Bytes(stackSize);
    std::array<U64,16> r{};
    std::vector<Range> regions;
    U64 base=0, ip=0;
    bool zero=false, zeroKnown=false;
    std::array<bool,5> imported{};
    std::array<U64,2> handles{};
    unsigned pending=RUN, offered=0;
    U64 buffer=0, countOut=0, inputSelector=0;
    unsigned fuel=5000, jitCalls=0;
    throttle::Translator jit;
    std::array<throttle::Block,3> alu;

    bool executable(U64 p) const {
        for(auto e:regions) if(e.executable && p>=e.lo && p<e.hi) return true;
        return false;
    }
    U64 next(unsigned n=1) {
        for(unsigned i=0;i<n;i++) if(!executable(ip+i)) reject("instruction crosses unmapped/non-code region");
        U64 value=take(map,ip-base,n); ip+=n; return value;
    }
    bool stackRange(U64 p,unsigned n) const {
        return p>=stackLow && p-stackLow<=stackSize && n<=stackSize-(p-stackLow);
    }
    U64 read(U64 p,unsigned n) const {
        if(stackRange(p,n)) return take(stack,p-stackLow,n);
        for(auto e:regions) if(p>=e.lo && p<=e.hi && n<=e.hi-p) return take(map,p-base,n);
        reject("guest read outside mapped memory");
    }
    void write(U64 p,unsigned n,U64 value) {
        if(!stackRange(p,n)) reject("guest writes restricted to private stack");
        store(stack,p-stackLow,n,value);
    }
    U64 math(unsigned op,U64 a,U64 b) {
        auto result=jit.run(alu[op],a,b,0,0);
        if(result.fault) reject("project JIT failed");
        ++jitCalls;
        return result.value;
    }
    static unsigned importId(const std::string &s) {
        if(s=="GetStdHandle") return GET_STD_HANDLE;
        if(s=="ReadFile") return READ_FILE;
        if(s=="WriteFile") return WRITE_FILE;
        if(s=="ExitProcess") return EXIT_PROCESS;
        reject("unknown KERNEL32 import");
    }
    void call(U64 id,gate_request &out) {
        if(id<1 || id>EXIT_PROCESS || !imported[id]) reject("unsupported indirect call target");
        if((r[4]&15) || !stackRange(r[4],32)) reject("bad Win64 call frame");
        pending=out.operation=unsigned(id);
        switch(id) {
        case GET_STD_HANDLE:
            if(uint32_t(r[1])!=uint32_t(-10) && uint32_t(r[1])!=uint32_t(-11))
                reject("only standard input/output handles are supported");
            inputSelector=uint32_t(r[1])==uint32_t(-10)?0:1;
            out.count=uint32_t(r[1]); break;
        case READ_FILE: case WRITE_FILE:
            if(!r[1] || r[1]!=handles[id==READ_FILE?0:1] || r[8]>sizeof out.bytes ||
                !stackRange(r[2],unsigned(r[8])) || !stackRange(r[9],4) ||
                !stackRange(r[4]+32,8) || read(r[4]+32,8))
                reject("I/O supports only synchronous stdio to valid guest stack");
            offered=out.count=unsigned(r[8]); out.handle=r[1]; buffer=r[2]; countOut=r[9];
            if(id==WRITE_FILE) std::memcpy(out.bytes,&stack[buffer-stackLow],out.count);
            break;
        case EXIT_PROCESS:
            out.count=uint32_t(r[1]);
            std::fprintf(stderr,"[throttle-gate2] guest ExitProcess(%u), %u ARM64 JIT ALU calls\n",out.count,jitCalls);
            break;
        }
    }
public:
    explicit VM(const char *path) {
        if(!path||!*path) reject("no fixture path");
        std::unique_ptr<FILE,decltype(&std::fclose)> f(std::fopen(path,"rb"),&std::fclose);
        if(!f) reject("cannot open fixture");
        Bytes pe(1024*1024);
        size_t size=std::fread(pe.data(),1,pe.size(),f.get());
        if(std::ferror(f.get()) || size==pe.size()) reject("fixture exceeds size limit");
        pe.resize(size);
        size_t nt=take(pe,0x3c,4);
        if(take(pe,0,2)!=0x5a4d || take(pe,nt,4)!=0x4550 || take(pe,nt+4,2)!=0x8664)
            reject("not a Windows AMD64 PE");
        unsigned num=take(pe,nt+6,2), optSize=take(pe,nt+20,2);
        size_t opt=nt+24;
        if(num<1 || num>32 || optSize<128 || take(pe,opt,2)!=0x20b ||
           take(pe,opt+68,2)!=3 || (take(pe,nt+22,2)&0x2000) ||
           take(pe,opt+32,4)!=4096 || take(pe,opt+36,4)!=512)
            reject("unsupported PE console image layout");
        base=take(pe,opt+24,8);
        U64 imageSize=take(pe,opt+56,4), headers=take(pe,opt+60,4), entry=take(pe,opt+16,4);
        if(!base || base>0x7fffffffffffULL || !imageSize || imageSize>pe.max_size() || imageSize>8*1024*1024 ||
            headers>imageSize || headers>size || base+imageSize>0x800000000000ULL ||
            (base<stackLow+stackSize && stackLow<base+imageSize)) reject("invalid PE image bounds");
        if(take(pe,opt+108,4)>16 || take(pe,opt+108,4)<2 ||
           (optSize>=232 && take(pe,opt+224,8))) reject("TLS or unsupported data directories");
        map.resize(imageSize);
        std::memcpy(map.data(),pe.data(),headers);
        for(unsigned i=0;i<num;i++) {
            size_t at=opt+optSize+40*i;
            U64 vsize=take(pe,at+8,4), va=take(pe,at+12,4), rawSize=take(pe,at+16,4), raw=take(pe,at+20,4);
            U64 extent=std::max(vsize,rawSize);
            if(!extent || va<headers || va%4096 || va>imageSize || extent>imageSize-va ||
                raw>size || rawSize>size-raw) reject("invalid PE section bounds");
            for(auto e:regions) if(base+va<e.hi && e.lo<base+va+extent) reject("overlapping PE sections");
            regions.push_back({base+va,base+va+extent,bool(take(pe,at+36,4)&0x20000000)});
            if(rawSize) std::memcpy(map.data()+va,pe.data()+raw,rawSize);
        }
        ip=base+entry; if(!executable(ip)) reject("invalid PE entry");
        U64 imports=take(pe,opt+120,4), length=take(pe,opt+124,4);
        if(!imports || length<40 || imports>imageSize || length>imageSize-imports) reject("invalid import directory");
        bool ended=false;
        for(U64 at=imports;at+20<=imports+length;at+=20) {
            U64 lookup=take(map,at,4), name=take(map,at+12,4), iat=take(map,at+16,4);
            if(!lookup&&!name&&!iat) {ended=true; break;}
            std::string dll=stringAt(map,name);
            for(char &c:dll) if(c>='A'&&c<='Z') c+='a'-'A';
            if(dll!="kernel32.dll" || !iat) reject("import module is not KERNEL32");
            if(!lookup) lookup=iat;
            bool term=false;
            for(unsigned i=0;i<64;i++) {
                U64 thunk=take(map,lookup+8*i,8);
                if(!thunk) {term=true; break;}
                if(thunk>=imageSize) reject("import-by-ordinal or invalid thunk");
                unsigned id=importId(stringAt(map,thunk+2));
                if(executable(base+iat+8*i)) reject("IAT overlaps executable bytes");
                store(map,iat+8*i,8,id); imported[id]=true;
            }
            if(!term) reject("unterminated import table");
        }
        if(!ended) reject("unterminated import descriptors");
        r[4]=stackLow+stackSize-8; // PE entry's 16-byte-aligned caller plus hypothetical return slot.
        alu={
          jit.compile(Bytes{0x48,0x89,0xc8,0x48,0x31,0xd0,0xc3}),
          jit.compile(Bytes{0x48,0x89,0xc8,0x48,0x0f,0xaf,0xc2,0xc3}),
          jit.compile(Bytes{0x48,0x89,0xc8,0x48,0x01,0xd0,0xc3})
        };
        std::fprintf(stderr,"[throttle-gate2] mapped AMD64 PE at guest VA %#llx, entry RVA %#llx, %u sections; project ARM64 JIT enabled\n",base,entry,num);
    }
    void resume(gate_request &out) {
        if(pending==GET_STD_HANDLE) {
            if(out.result==0 || out.result==~U64(0)) reject("Wine did not supply stdio handle");
            handles[inputSelector]=out.result; r[0]=out.result;
        } else if(pending==READ_FILE || pending==WRITE_FILE) {
            if(out.transferred>offered) reject("invalid Wine I/O status");
            write(countOut,4,out.transferred);
            if(pending==READ_FILE && out.transferred) std::memcpy(&stack[buffer-stackLow],out.bytes,out.transferred);
            r[0]=out.result;
        } else if(pending!=RUN) reject("VM resumed after guest termination");
        if(pending!=RUN) zeroKnown=false; // A Windows call need not preserve flags.
        while(fuel) {
            --fuel;
            unsigned rex=0,op=next();
            if(op>=0x40&&op<=0x4f) { rex=op; op=next(); }
            unsigned n=(rex&8)?8:4;
            if(op>=0x50&&op<=0x57) {
                U64 value=r[(op&7)+((rex&1)?8:0)]; r[4]-=8; write(r[4],8,value); continue;
            }
            if(op>=0xb8&&op<=0xbf) {r[(op&7)+((rex&1)?8:0)]=next(n);continue;}
            if(op==0x74 || op==0x75 || op==0xeb) {
                if(op!=0xeb && !zeroKnown) reject("conditional branch lacks supported flags");
                int delta=int8_t(next()); if(op==0xeb || zero==(op==0x74)) ip+=delta;
                continue;
            }
            if(op==0x90) continue;
            switch(op) {
            case 0x83: case 0x89: case 0x8b: case 0x8d: case 0xc7:
            case 0xff: case 0x85: case 0x31: case 0x33: case 0x6b: break;
            default: reject("unsupported guest instruction");
            }
            unsigned mod=next(), mode=mod>>6, field=(mod>>3)&7;
            unsigned reg=field+((rex&4)?8:0), rm=(mod&7)+((rex&1)?8:0);
            U64 addr=0;
            if(mode!=3) {
                if((mod&7)==4) {
                    if(next()!=0x24 || (rex&3)) reject("unsupported SIB");
                    addr=r[4];
                } else if(mode==0&&(mod&7)==5) {
                    int disp=int32_t(next(4)); addr=ip+disp;
                } else addr=r[rm];
                if(mode==1) addr+=int8_t(next());
                if(mode==2) addr+=int32_t(next(4));
            }
            auto get=[&](unsigned width){return mode==3?(width==4?U64(uint32_t(r[rm])):r[rm]):read(addr,width);};
            auto set=[&](U64 value){if(mode==3) r[rm]=n==4?uint32_t(value):value; else write(addr,n,value);};
            switch(op) {
            case 0x83: {
                U64 imm=int64_t(int8_t(next())), v=get(n);
                zeroKnown=true;
                switch(field) {
                    case 0: if(n!=8) reject("unsupported ADD width"); set(math(2,v,imm)); zero=get(n)==0; break;
                    case 5: set(v-imm); zero=get(n)==0; break;
                    case 7: zero=n==8?v==imm:uint32_t(v)==uint32_t(imm); break;
                    default: reject("unsupported ALU group operation");
                }
                break;
            }
            case 0x89: set(r[reg]); break;
            case 0x8b: r[reg]=get(n); break;
            case 0x8d: if(mode==3 || n!=8) reject("unsupported LEA"); r[reg]=addr; break;
            case 0xc7: {
                if(field || (mode==0&&(mod&7)==5)) reject("unsupported MOV immediate addressing");
                U64 value=int64_t(int32_t(next(4))); set(value); break;
            }
            case 0xff:
                if(field!=2) reject("unsupported group FF instruction");
                call(get(8),out); return;
            case 0x85: zeroKnown=true; zero=(get(n)&(n==4?U64(uint32_t(r[reg])):r[reg]))==0; break;
            case 0x31: zeroKnown=true; set(math(0,get(n),r[reg])); zero=get(n)==0; break;
            case 0x33: zeroKnown=true; r[reg]=math(0,r[reg],get(n)); if(n==4) r[reg]=uint32_t(r[reg]); zero=r[reg]==0; break;
            case 0x6b: {
                if(n!=8 || (mode==0&&(mod&7)==5)) reject("unsupported IMUL addressing");
                U64 imm=int64_t(int8_t(next()));
                r[reg]=math(1,get(n),imm); zeroKnown=false; break;
            }
            }
        }
        reject("guest instruction budget exhausted");
    }
};
int execute(void *p) noexcept {
    try {
        static std::unique_ptr<VM> vm;
        auto &r=*static_cast<gate_request*>(p);
        if(!vm) vm=std::make_unique<VM>(std::getenv("THROTTLE_GATE2_PE"));
        vm->resume(r); return 0;
    } catch(const std::exception &e) {
        std::fprintf(stderr,"[throttle-gate2] %s\n",e.what()); return -1;
    } catch(...) { return -1; }
}
}

extern "C" {extern __attribute__((visibility("default"))) int (*const __wine_unix_call_funcs[])(void *)={execute};}
