"""Generate test-only variant of the bounded Gate 2 VM, fed Wine context rather than a filename."""
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[2]
t=(root/'cpu/gate2/loader.cpp').read_text().replace('#include "wire.h"','#include "live.h"\n#include "profiles.inc"').replace('constexpr U64 stackLow=0x20000000, stackSize=65536;','constexpr U64 stackSize=65536;').replace('    Bytes map, stack=','    U64 stackLow;\n    Bytes map, stack=')
t=t.replace('U64 stackLow;', 'U64 stackLow; bool callback=false; unsigned markerRva=0; U64 returnPC=0;')
t=t.replace('if(!stackRange(p,n)) reject', 'if(callback && p==base+markerRva && n==4){store(map,markerRva,4,value);return;} if(!stackRange(p,n)) reject')
a=t.index('    explicit VM');b=t.index('        alu={',a)
t=t[:a]+'''    explicit VM(const ec_packet &p){
        if(p.profile>=EC_PROFILE_COUNT || !p.base) reject("unknown profile");
        const auto &profile=ec_profiles[p.profile];
        if(p.base>0x7fffffffffffULL-profile.image || std::memcmp(p.code,profile.code,profile.length)) reject("fixture code mismatch");
        for(unsigned i=0;i<profile.callback_count;i++) if(p.rip==p.base+profile.callbacks[i]) callback=true;
        if(!callback && p.rip!=p.base+profile.entry) reject("unsupported fixture entry");
        markerRva=profile.marker;
        returnPC=p.returnPC;
        std::copy(std::begin(p.regs),std::end(p.regs),r.begin());
        if((r[4]&15)!=8 || r[4]<stackSize || r[4]>0x7fffffffffffULL-8) reject("unrecognized initial stack");
        stackLow=r[4]+8-stackSize;
        store(stack,stackSize-8,8,p.returnPC);
        base=p.base; ip=p.rip; map.resize(profile.image);
        if(base+map.size()>stackLow && stackLow+stackSize>base) reject("overlap");
        unsigned length=profile.length, iat=profile.iat, text=profile.text;
        std::memcpy(map.data()+text,p.code,length);
        regions.push_back({base+text,base+text+length,true});
        regions.push_back({base+iat,base+iat+32,false});
        if(markerRva){regions.push_back({base+markerRva,base+markerRva+4,false});store(map,markerRva,4,p.marker); }
        static const unsigned ops[]={EXIT_PROCESS,GET_STD_HANDLE,READ_FILE,WRITE_FILE};
        for(unsigned i=0;i<4;i++){
            if(!p.iat[i]) reject("unresolved import slot");
            for(unsigned j=0;j<i;j++) if(p.iat[i]==p.iat[j]) reject("ambiguous import slot");
            imported[ops[i]]=true;store(map,iat+i*8,8,ops[i]);
        }
'''+t[b:]
a=t.index('        std::fprintf(stderr,"[throttle-gate2] mapped'); b=t.index('\n',a)
t=t[:a]+'''        std::fprintf(stderr,"[throttle-ec] verified live primary fixture bytes, entry %#llx, private guest stack; enter JIT VM\\n",ip);'''+t[b:]
a=t.index('        static std::unique_ptr<VM> vm;');b=t.index('        vm->resume',a)
t=t[:a]+'''        static thread_local std::unique_ptr<VM> vm;
        auto &packet=*static_cast<ec_packet*>(p); auto &r=packet.call;
        if(!vm){ if(r.operation!=RUN) reject("bad initial request"); vm=std::make_unique<VM>(packet); }
'''+t[b:]
t=t.replace('void resume(gate_request &out)', 'unsigned currentMarker() const {return unsigned(read(base+markerRva,4));} void resume(gate_request &out)')
t=t.replace('if(op==0x90) continue;', """if(op==0x90) continue;
            if(op==0xc3){if(!callback || !returnPC || r[4]!=stackLow+stackSize-8 || read(r[4],8)!=returnPC) reject("invalid callback return");out.operation=5;return;}""")
t=t.replace('case 0x83: case 0x89:', 'case 0x01: case 0x83: case 0x89:').replace('case 0x89: set(r[reg]);','case 0x01: set(math(2,get(n),r[reg])); zeroKnown=true;zero=get(n)==0;break; case 0x89: set(r[reg]);')
t=t.replace('if(n!=8) reject("unsupported ADD width"); ', '')
t=t.replace('if(field!=2) reject', 'if(field==1 && mode==3){set(get(n)-1);zeroKnown=true;zero=get(n)==0;break;} if(field!=2) reject')
t=t.replace('vm->resume(r); return 0;', 'vm->resume(r); if(r.operation==5){packet.marker=vm->currentMarker();vm.reset();} return 0;')
Path(sys.argv[1]).write_text(t)
