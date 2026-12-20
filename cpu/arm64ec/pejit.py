"""Generate ARM64 Windows host build of the existing translator; not guest dispatch."""
from pathlib import Path
import sys
def once(t,a,b):
    if t.count(a)!=1: raise RuntimeError("translator layout changed: "+a[:32])
    return t.replace(a,b)
src=Path(__file__).resolve().parents[1]/'translator.cpp'
t=src.read_text()
p=t.index('#include <sys/mman.h>'); q=t.index('#endif',p)+6
t=t[:p]+'''#define NOMINMAX
#include <windows.h>
#include <cstdlib>
#if !defined(__aarch64__) || defined(__arm64ec__)
#error Compile native Windows ARM64, not hybrid frontend
#endif'''+t[q:]
p=t.index('    arena=static_cast<uint8_t*>(mmap'); q=t.index('Block Translator::compile',p)
t=t[:p]+'''    arena=static_cast<uint8_t*>(VirtualAlloc(nullptr,capacity,MEM_RESERVE,PAGE_NOACCESS));
    if (!arena) throw std::runtime_error("reserve");
}
Translator::~Translator(){ if(arena) VirtualFree(arena,0,MEM_RELEASE); }
'''+t[q:]
p=t.index('    if(size>capacity-used)'); q=t.index('    Block block',p)
t=t[:p]+'''    SYSTEM_INFO info{}; GetSystemInfo(&info);
    const size_t page=info.dwPageSize;
    const size_t bytes=((size+page-1)/page)*page;
    if(!size || bytes>capacity-used) throw std::length_error("arena full");
    auto *address=arena+used;
    if (!VirtualAlloc(address,bytes,MEM_COMMIT,PAGE_READWRITE)) throw std::runtime_error("commit");
    used+=bytes;
    memcpy(address,out.words.data(),size);
    DWORD old=0;
    if (!VirtualProtect(address,bytes,PAGE_EXECUTE_READ,&old) ||
        !FlushInstructionCache(GetCurrentProcess(),address,size)) throw std::runtime_error("seal");
'''+t[q:]
Path(sys.argv[1]).write_text(t)
