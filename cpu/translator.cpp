#include "translator.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#if !defined(__APPLE__) || !defined(__aarch64__)
#error This prototype requires native Apple silicon.
#endif

namespace throttle {
namespace {
using U=uint32_t;
constexpr size_t capacity=1024*1024;
// Guest RSP uses dedicated checked operations. No guest access to host SP or PC.
U mapReg(U n) {
    if(n<=2) return n;
    if(n>=8 && n<=11) return n-5;
    if(n==3) return 19; // RBX
    if(n>=5 && n<=7) return n+15; // RBP, RSI, RDI
    if(n>=12 && n<=15) return n+11; // R12 through R15
    throw std::invalid_argument("unsupported x64 register");
}
struct Decoder {
    const Bytes &src;
    size_t pos=0;
    U get(){
        if(pos>=src.size()) throw std::invalid_argument("truncated instruction");
        return src[pos++];
    }
    int32_t displacement(){
        U value=0;
        for(U shift=0;shift<32;shift+=8) value|=get()<<shift;
        return int32_t(value);
    }
    bool skip(std::initializer_list<uint8_t> seq){
        if(seq.size()>src.size()-pos || !std::equal(seq.begin(),seq.end(),src.begin()+pos)) return false;
        pos+=seq.size();
        return true;
    }
};
struct Fixup { size_t word; int target; U bits; };
struct Code {
    std::vector<U> words;
    std::vector<Fixup> jumps;
    void emit(U op){ words.push_back(op); }
    void branch(U op,int target,U bits=19){
        jumps.push_back({words.size(),target,bits});
        emit(op);
    }
    void link(const std::map<int,size_t>& labels){
        for(auto j:jumps){
            auto found=labels.find(j.target);
            if(found==labels.end()) throw std::invalid_argument("branch to invalid boundary or flag consumer");
            int diff=int(found->second)-int(j.word);
            if(diff<-(1<<(j.bits-1)) || diff>=(1<<(j.bits-1))) throw std::length_error("branch range");
            words[j.word]|=(U(diff)&((1u<<j.bits)-1))<<(j.bits==19?5:0);
        }
    }
};
// Negative labels are private fault exits, never legal guest offsets.
constexpr int budget=-1,bounds=-2;
constexpr int stackFault=-5000, returnFault=-5001, dispatch=-5002, done=-5003;
constexpr unsigned stackSize=8192, home=32, top=stackSize-home-8;
struct StackState {
    Word status;
    Word stack[stackSize/8];
    Word calls[256][2];
    Native callback;
};
static_assert(offsetof(StackState,stack)==8 && offsetof(StackState,calls)==8+stackSize);
static_assert(top/(home+8)<256); // every accepted CALL descends at least 40 bytes
constexpr U ret=0xd65f03c0;

// x12 guest RSP offset, x13 guest stack base, x14 active return slot,
// x15 private call record cursor. Guest code cannot address the native stack.
struct StackCode {
    Code &out;
    bool enabled=false;
    std::vector<int> continuations;
    std::vector<size_t> returns;
    explicit StackCode(Code &code):out(code){}
    void adjust(bool down,U amount){
        if(amount>4095 || amount%8) throw std::invalid_argument("unaligned or large RSP change");
        enabled=true;
        if(down){
            out.emit(0xf100018c|(amount<<10)); // subs x12,x12,#amount
            out.branch(0x54000003,stackFault); // borrow
        }else{
            out.emit(0x9100018c|(amount<<10)); // add x12,x12,#amount
            out.emit(0xeb0e019f); // cmp x12,x14
            out.branch(0x54000008,stackFault); // above current return slot
        }
    }
    void address(int disp,bool incomingRead=false){
        if(disp<0 || disp>4095 || disp%8) throw std::invalid_argument("unsupported stack displacement");
        enabled=true;
        out.emit(0x91000188|(U(disp)<<10)); // x8 = RSP + disp
        out.emit(0xeb0e011f); // cmp x8,x14
        out.branch(0x54000000,returnFault); // protect return slot
        out.emit(0x910081d1); // x17 = frame + 32 (last home slot)
        out.emit(0xeb11011f);
        if(incomingRead && disp>=40){
            // Incoming stack arguments are in caller-reserved space, beyond
            // the 32-byte home area but strictly below the caller return slot.
            // The root frame still has no declared incoming stack arguments.
            out.emit(0x540000e9); // b.ls +28: load inside existing frame
            out.emit(0xd2800011|(top<<5)); // mov x17,#top
            out.emit(0xeb1101df); // cmp x14,x17
            out.branch(0x54000000,stackFault);
            out.emit(0xf85f01f1); // ldur x17,[x15,#-16]: saved caller frame
            out.emit(0xeb11011f); // cmp x8,x17
            out.branch(0x54000002,stackFault); // caller return slot or beyond
        }else out.branch(0x54000008,stackFault);
    }
    void call(int target,int next){
        enabled=true;
        out.branch(0xb4000009,budget);
        out.emit(0xd1000529); // one unit per executed call
        out.emit(0xf2400d9f); // tst x12,#15
        out.branch(0x54000001,stackFault);
        out.emit(0x91008188); // require 32 bytes of Win64 home space
        out.emit(0xeb0e011f);
        out.branch(0x54000008,stackFault);
        adjust(true,8);
        out.emit(0xd2800010|(U(next)<<5)); // x16 = guest return offset
        out.emit(0xf82c69b0); // str x16,[x13,x12]
        out.emit(0xa88141ee); // stp x14,x16,[x15],#16
        out.emit(0xaa0c03ee); // x14 = x12
        out.branch(0x14000000,target,26);
        continuations.push_back(next);
    }
    void finish(std::map<int,size_t>& labels){
        if(!enabled) return;
        for(auto site:returns){
            out.words[site]=0x14000000;
            out.jumps.push_back({site,dispatch,26});
        }
        labels[dispatch]=out.words.size();
        out.emit(0xeb0e019f); // cmp x12,x14
        out.branch(0x54000001,returnFault);
        out.emit(0xd2800008|(top<<5));
        out.emit(0xeb08019f); // initial frame returns to the host
        out.branch(0x54000000,done);
        out.emit(0xf86c69b0); // ldr x16,[x13,x12]
        out.emit(0xa9ff45ee); // ldp x14,x17,[x15,#-16]!
        out.emit(0xeb11021f); // compare private tag with guest return offset
        out.branch(0x54000001,returnFault);
        out.emit(0x9100218c); // pop guest return slot
        for(int next:continuations){
            out.emit(0xf100021f|(U(next)<<10)); // cmp x16,#next
            out.branch(0x54000000,next);
        }
        out.branch(0x14000000,returnFault,26);
        labels[done]=out.words.size();
        out.emit(ret);
    }
};
// A direct guest CALL has already pushed its checked return offset. Keep
// native addresses in host-only state. The callback receives four integers.
constexpr int nativeStub=-5005;
void emitNative(Code &out,unsigned scalarRegs){
    constexpr size_t slot=offsetof(StackState,callback)/8;
    static_assert(slot<4096 && offsetof(StackState,callback)%8==0);
    out.emit(0xf94000f0|(slot<<10)); // ldr x16,[x7,#callback]
    out.emit(0xa9bf7bfd); // stp x29,x30,[sp,#-16]!
    out.emit(0x910003fd); // mov x29,sp
    // Save guest volatile integers and the translator's live context.
    for(U i=1;i<=15;i+=2)
        out.emit(0xa9bf03e0|((i==15?31:i+1)<<10)|i);
    for(U i=0;i<8;i+=2) if(scalarRegs&(3u<<i))
        out.emit(0x6dbf03e0|((i+1)<<10)|i); // stp dN,dN+1,[sp,#-16]!
    for(U i=0;i<4;++i) out.emit(0xaa0003e0|((i+1)<<16)|i); // x1..4 -> x0..3
    out.emit(0xd63f0200); // blr x16, result in x0 (guest RAX)
    for(int i=6;i>=0;i-=2) if(scalarRegs&(3u<<i))
        out.emit(0x6cc103e0|((i+1)<<10)|i);
    for(int i=15;i>=1;i-=2)
        out.emit(0xa8c103e0|((i==15?31:i+1)<<10)|i);
    out.emit(0xa8c17bfd); // ldp x29,x30,[sp],#16
    // Fall through to the same checked return dispatcher as a guest RET.
}
Code translate(const Bytes& src,size_t entry,size_t nativeTarget,size_t &count,bool &needsStack,uint32_t codeRva,uint32_t dataRva) {
    if(src.empty() || src.size()>4096) throw std::invalid_argument("function size");
    if(entry>=src.size()) throw std::invalid_argument("entry outside code");
    Decoder in{src};
    Code out;
    StackCode stack(out);
    if(entry) out.branch(0x14000000,int(entry),26);
    std::map<int,size_t> labels;
    bool reads=false,loops=false,usesNative=false;
    // Backward branches share a guard before the loop body. Entering from
    // the normal forward path skips the guard and does not consume fuel.
    std::map<int,int> backEdges;
    unsigned scalarRegs=0, savedRegs=0;
    auto reg=[&](U n){
        U host=mapReg(n);
        if(host>=19) savedRegs|=1u<<(host-19);
        return host;
    };
    enum Flags {none,zero,compare};
    Flags flags=none;
    bool ended=false;
    while(in.pos<src.size()) {
        const int pc=int(in.pos);
        ++count;
        labels[pc]=out.words.size();
        Flags prior=flags;
        flags=none;
        ended=false;
        if(in.skip({0x90}) || in.skip({0x0f,0x1f,0x84,0,0,0,0,0}) ||
           in.skip({0x66,0x0f,0x1f,0x84,0,0,0,0,0}) ||
           in.skip({0x66,0x66,0x2e,0x0f,0x1f,0x84,0,0,0,0,0})) continue;
        U op=in.get();
        if(op==0x66 || op==0xf3){
            // Low 32-bit XMM lanes only. The accepted subset has no upper-lane consumers.
            U second=in.get(),extra=0;
            if(second==0x41){extra=8; second=in.get();}
            if(second!=0x0f) throw std::invalid_argument("unsupported scalar prefix");
            U action=in.get(), operands=in.get(), v=(operands>>3)&7, other=(operands&7)+extra;
            if((operands>>6)!=3) throw std::invalid_argument("scalar memory operand");
            scalarRegs|=1u<<v;
            if(op==0x66 && action==0x6e)
                out.emit(0x1e270000|(reg(other)<<5)|v); // fmov sV,wR
            else if(op==0x66 && action==0x7e)
                out.emit(0x1e260000|(v<<5)|reg(other)); // fmov wR,sV
            else if(op==0xf3 && !extra && (action==0x58 || action==0x59)){
                scalarRegs|=1u<<other;
                // Keep multiply and add separate to preserve the intermediate rounding.
                out.emit((action==0x58?0x1e202800:0x1e200800)|(other<<16)|(v<<5)|v);
            } else throw std::invalid_argument("unsupported scalar instruction");
            continue;
        }
        if(op==0xc3){
            stack.returns.push_back(out.words.size());
            out.emit(ret);
            ended=true;
            continue;
        }
        if(op==0xe8){
            int32_t rel=in.displacement();
            int64_t dest=int64_t(in.pos)+rel;
            if(dest<0 || dest>=int64_t(src.size()) || in.pos>=src.size())
                throw std::invalid_argument("call outside code");
            bool bind=size_t(dest)==nativeTarget;
            usesNative|=bind;
            stack.call(bind?nativeStub:int(dest),int(in.pos));
            loops=true;
            continue;
        }
        if(op==0x74 || op==0x75 || op==0xeb){
            int offset=int(int8_t(in.get()));
            int dest=int(in.pos)+offset;
            if(dest<0 || dest>=int(src.size())) throw std::invalid_argument("branch outside function");
            if(op!=0xeb){
                if(prior==none) throw std::invalid_argument("missing zero flag producer");
                labels.erase(pc);
            }
            if(dest<=pc){
                loops=true;
                int guarded=-3-dest;
                backEdges[dest]=guarded;
                dest=guarded;
            }
            if(op==0xeb) out.branch(0x14000000,dest,26);
            else out.branch(0x54000000|(op&1),dest);
            continue;
        }
        U rex=0;
        if((op&0xf0)==0x40){rex=op;op=in.get();}
        if(op>=0x50 && op<=0x5f && (!rex || rex==0x41)){
            U value=reg((op&7)+((rex&1)*8));
            if(op<0x58){
                stack.adjust(true,8);
                out.emit(0xf82c69a0|value); // str xV,[x13,x12]
            }else{
                stack.address(0);
                out.emit(0xf86869a0|value);
                stack.adjust(false,8);
            }
            continue;
        }
        if(op==0x0f) op=0x100|in.get();
        const U sf=(rex&8)?0x80000000u:0;
        const U m=in.get(),mode=m>>6,field=(m>>3)&7,rm=m&7;
        const U ext=(rex&1)*8, r=field+((rex&4)<<1);
        if(mode==3 && rex==0x48 && rm==4 && (op==0x83 || op==0x81) && (field==0 || field==5)){
            int64_t amount=op==0x83 ? int8_t(in.get()) : in.displacement();
            stack.adjust((field==5)!=(amount<0),U(std::abs(amount)));
            continue;
        }
        if(mode!=3 && rm==4 && sf && !(rex&3) && (op==0x89 || op==0x8b || op==0x1af)){
            if(in.get()!=0x24) throw std::invalid_argument("unsupported stack index");
            int disp=mode==0 ? 0 : mode==1 ? int8_t(in.get()) : in.displacement();
            stack.address(disp,op!=0x89);
            U value=reg(r);
            if(op==0x89) out.emit(0xf82869a0|value);
            else if(op==0x8b) out.emit(0xf86869a0|value);
            else{
                out.emit(0xf86869a8);
                out.emit(0x9b087c00|(value<<5)|value);
            }
            continue;
        }
        if(mode==0 && op==0x8d && rm==4){
            U sib=in.get(),base=sib&7,index=(sib>>3)&7;
            if(base==5 || (index==4 && !(rex&2))) throw std::invalid_argument("unsupported SIB");
            out.emit(sf|0x0b000000|(reg(index+((rex&2)<<2))<<16)|((sib>>6)<<10)|
                     (reg(base+ext)<<5)|reg(r));
            continue;
        }
        if(mode==0 && op==0x8b && sf && rm==5 && dataRva && !(rex&1)){
            int32_t disp=in.displacement();
            int64_t rva=int64_t(codeRva)+int64_t(in.pos)+disp;
            if(rva<int64_t(dataRva) || rva>UINT32_MAX-7)
                throw std::invalid_argument("RIP-relative target outside image data range");
            U offset=U(rva-dataRva);
            reads=true;
            out.emit(0xd2800008|((offset&0xffff)<<5)); // movz x8, low offset
            if(offset>>16) out.emit(0xf2a00008|((offset>>16)<<5));
            out.emit(0xeb0a011f); // cmp x8, exclusive limit
            out.branch(0x54000002,bounds);
            out.emit(0xf8686960|reg(r)); // ldr xR,[x11,x8]
            continue;
        }
        if(mode==0 && op==0x8b && !sf && rm!=4 && rm!=5 && !dataRva){
            reads=true;
            U addr=reg(rm+ext);
            out.emit(0xeb0a001f|(addr<<5)); // cmp offset,exclusiveLimit
            out.branch(0x54000002,bounds); // b.hs
            out.emit(0xb8606800|(addr<<16)|(11<<5)|reg(r)); // ldr wD,[x11,xN]
            continue;
        }
        if(mode!=3) throw std::invalid_argument("unsupported address mode");
        U dst=reg(rm+ext);
        if(op==0x83 && (field==0 || field==5)){
            int imm=int(int8_t(in.get()));
            const bool sub=(field==5) != (imm<0);
            out.emit(sf|(sub?0x71000000:0x31000000)|(U(std::abs(imm))<<10)|(dst<<5)|dst);
            flags=zero;
            continue;
        }
        if(op==0xc1 && field==5){
            U shift=in.get()&(sf?63:31);
            out.emit((sf?0xd340fc00:0x53007c00)|(shift<<16)|(dst<<5)|dst);
            continue;
        }
        U srcReg=reg(r);
        U pair=sf|(srcReg<<16)|(dst<<5);
        switch(op){
        case 0x89: out.emit(sf|0x2a0003e0|(srcReg<<16)|dst);break;
        case 0x8b: out.emit(sf|0x2a0003e0|(dst<<16)|srcReg);break;
        case 0x01: out.emit(0x2b000000|pair|dst);flags=zero;break;
        case 0x29: out.emit(0x6b000000|pair|dst);flags=zero;break;
        case 0x39: out.emit(0x6b00001f|pair);flags=compare;break;
        case 0x85: out.emit(0x6a00001f|pair);flags=zero;break;
        case 0x21: out.emit(0x6a000000|pair|dst);flags=zero;break;
        case 0x31: out.emit(0x4a000000|pair|dst);break;
        case 0x1af: out.emit(sf|0x1b007c00|(dst<<16)|(srcReg<<5)|srcReg);break;
        case 0x142:
            if(prior!=compare || !sf) throw std::invalid_argument("unsupported cmovb");
            labels.erase(pc);
            // Unsigned x86 below is ARM carry clear after CMP.
            out.emit(sf|0x1a803000|(srcReg<<16)|(dst<<5)|srcReg);break;
        default: throw std::invalid_argument("unknown instruction at byte "+std::to_string(pc));
        }
    }
    if(!ended) throw std::invalid_argument("no terminal return");
    if(nativeTarget!=SIZE_MAX){
        if(!usesNative || !labels.count(int(nativeTarget)))
            throw std::invalid_argument("native target must be a valid direct call destination");
        labels[nativeStub]=out.words.size();
        emitNative(out,scalarRegs);
    }
    stack.finish(labels);
    needsStack=stack.enabled;
    for(auto [target,guard]:backEdges){
        auto found=labels.find(target);
        if(found==labels.end()) throw std::invalid_argument("invalid backward branch");
        const size_t at=found->second;
        // Inserting a guard before a target must preserve all other labels
        // and relocations, including NOP aliases for this same code address.
        for(auto &[key,value]:labels) if(value>=at) value+=3;
        for(auto &jump:out.jumps) if(jump.word>=at) jump.word+=3;
        out.words.insert(out.words.begin()+at,{
            0x14000003, // b body
            0xb4000009, // cbz x9,budget
            0xd1000529  // sub x9,x9,#1
        });
        out.jumps.push_back({at+1,budget,19});
        labels[guard]=at+1;
    }
    for(int exit:{budget,bounds,stackFault,returnFault}){
        if((exit==stackFault || exit==returnFault) && !needsStack) continue;
        if((exit==budget && !loops) || (exit==bounds && !reads)) continue;
        labels[exit]=out.words.size();
        U code=exit==stackFault?3:exit==returnFault?4:U(-exit);
        out.emit(0xd2800008|(code<<5)); // mov x8, #fault
        out.emit(0xf90000e8); // str x8,[x7]
        out.emit(0xd65f03c0);
    }
    // Every native exit, including faults, restores the host callee-saved
    // registers. Guest CALL/RET stays inside this single native frame.
    constexpr int restore=-5004;
    if(savedRegs){
        for(size_t i=0;i<out.words.size();++i){
            if(out.words[i]!=ret) continue;
            out.words[i]=0x14000000;
            out.jumps.push_back({i,restore,26});
        }
        labels[restore]=out.words.size();
        for(int i=6;i>=0;i-=2) if(savedRegs&(3u<<i))
            out.emit(0xa8c103e0|((20+i)<<10)|(19+i)); // ldp pair,[sp],#16
        out.emit(ret);
    }
    out.link(labels);
    // All branch targets use relative offsets. Prepend only the state this block needs.
    Code prologue;
    for(U i=0;i<8;i+=2) if(savedRegs&(3u<<i))
        prologue.emit(0xa9bf03e0|((20+i)<<10)|(19+i)); // stp pair,[sp,#-16]!
    for(U i=0;i<8;++i) if(savedRegs&(1u<<i))
        prologue.emit(0xaa1f03e0|(19+i)); // zero guest state before entry
    if(needsStack){
        prologue.emit(0x910020ed); // x13 = context + 8
        prologue.emit(0x914009af); // x15 = x13 + 8192
        prologue.emit(0xd280000c|(top<<5));
        prologue.emit(0xaa0c03ee);
    }
    if(reads){
        prologue.emit(0xaa0503eb); // x11 = guest memory base
        // Valid offsets are [0, max(length - (accessWidth-1), 0)).
        prologue.emit(0xf10000ca|((dataRva ? 7 : 3)<<10));
        prologue.emit(0x9a9f214a); // csel x10,x10,xzr,hs
    }
    prologue.emit(0xaa1f03e5); // zero guest r10, r11 before any guest code
    prologue.emit(0xaa1f03e6);
    if(loops) prologue.emit(0xf94000e9); // x9 = [x7] (back-edge budget)
    prologue.emit(0xf90000ff); // [x7] = success
    for(U i=0;i<8;i++) if(scalarRegs&(1u<<i)) prologue.emit(0x1e2703e0|i);
    out.words.insert(out.words.begin(),prologue.words.begin(),prologue.words.end());
    return out;
}
}
Translator::Translator() {
    arena=static_cast<uint8_t*>(mmap(nullptr,capacity,PROT_READ|PROT_WRITE|PROT_EXEC,
                                     MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0));
    if(arena==MAP_FAILED) throw std::runtime_error("macOS denied JIT allocation");
}
Translator::~Translator(){munmap(arena,capacity);}
Block Translator::compile(const Bytes& src,size_t entryOffset,size_t nativeTarget){
    return compileImpl(src,entryOffset,nativeTarget,0,0);
}
Block Translator::compileImage(const Bytes& src,size_t entryOffset,uint32_t codeRva,uint32_t dataRva){
    if(!codeRva || !dataRva) throw std::invalid_argument("image requires explicit nonzero RVAs");
    return compileImpl(src,entryOffset,SIZE_MAX,codeRva,dataRva);
}
Block Translator::compileImpl(const Bytes& src,size_t entryOffset,size_t nativeTarget,uint32_t codeRva,uint32_t dataRva){
    if(src.size()>4096) throw std::invalid_argument("oversized function");
    auto key=std::make_tuple(src,entryOffset,nativeTarget,codeRva,dataRva);
    if(auto it=cache.find(key);it!=cache.end()) return it->second;
    size_t count=0;
    bool needsStack=false;
    Code out=translate(src,entryOffset,nativeTarget,count,needsStack,codeRva,dataRva);
    const size_t size=out.words.size()*sizeof(U);
    if(size>capacity-used) throw std::length_error("JIT arena full");
    auto *address=arena+used;
    pthread_jit_write_protect_np(0);
    memcpy(address,out.words.data(),size);
    pthread_jit_write_protect_np(1);
    sys_icache_invalidate(address,size);
    used+=(size+15)&~size_t(15);
    Block block{reinterpret_cast<Entry>(address),count,size,needsStack,nativeTarget!=SIZE_MAX};
    cache.emplace(std::move(key),block);
    return block;
}
// Reserve and clear guest storage only for code that needs it.
[[gnu::noinline]] static Result stacked(Block block,Word a,Word b,Word c,Word d,const void *mem,Word size,Word fuel,Native callback){
    StackState state{};
    state.status=fuel;
    state.callback=callback;
    Word value=block.entry(0,a,b,c,d,mem,size,&state.status);
    return {state.status?0:value,state.status};
}
Result Translator::run(Block block,Word a,Word b,Word c,Word d,const void *mem,Word size,Word fuel,Native callback){
    if(!mem && size) throw std::invalid_argument("null guest memory");
    if(block.needsNative!=bool(callback)) throw std::invalid_argument("native binding mismatch");
    if(block.needsStack) return stacked(block,a,b,c,d,mem,size,fuel,callback);
    Word status=fuel;
    Word value=block.entry(0,a,b,c,d,mem,size,&status);
    return {status?0:value,status};
}
}
