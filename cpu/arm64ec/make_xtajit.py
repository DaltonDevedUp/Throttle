"""Generate a copy of Wine's emulator source with a strict entry-only test hook."""
from pathlib import Path
import sys
d=Path(__file__).resolve().parent
s=Path(sys.argv[1]).read_text()
needle='void WINAPI BeginSimulation(void)\n{\n    ERR( "x64 emulation not implemented\\n" );\n    NtTerminateProcess( GetCurrentProcess(), 1 );\n}'
if s.count(needle)!=1:raise SystemExit('unrecognized Wine version')
# Optional owned GUI fixture handoff; no change to the legacy console gate.
import struct, hashlib
gui_dir=d.parent/'gui-fixture'
pe=(gui_dir/'editor.exe').read_bytes()
if hashlib.sha256(pe).hexdigest()!='bd00996d221f5d65a94c73bd1d5e728f9546ac31b291738218d4c3f9f55c52f5': raise SystemExit('unexpected editor PE')
def arr(name,start,n):
    return 'static const unsigned char gui_owned_'+name+'[]={'+','.join(str(i) for i in pe[start:start+n])+'};'
pos=struct.unpack_from('<I',pe,0x3c)[0]+24
sect=pos+struct.unpack_from('<H',pe,pos-4)[0]
sections={}
for i in range(struct.unpack_from('<H',pe,pos-18)[0]):
    j=sect+i*40
    sections[pe[j:j+8].rstrip(b'\0')]=struct.unpack_from('<IIII',pe,j+8)
def take(key,name):
    sz,_,_,off=sections[key]
    return arr(name,off,sz)
gui=(gui_dir/'gui_bridge.inc').read_text().replace('@GUI_CPU@',(gui_dir/'gui_cpu.h').read_text()).replace('@GUI_BYTES@',take(b'.text','text')+'\n'+take(b'.rdata','rdata'))
entry=(d/'entry.inc').read_text().replace('    for(j=0;j<EC_PROFILE_COUNT;j++){','    if (gui_try_entry(base,p.rip)) return;\n    for(j=0;j<EC_PROFILE_COUNT;j++){')
s=s.replace(needle,'#include "wine/unixlib.h"\n'+(d/'live.h').read_text().replace('#include "../gate2/wire.h"',(d.parent/'gate2/wire.h').read_text())+'\n'+Path(sys.argv[3]).read_text()+'\n' +gui+'\n'+entry+'\nvoid WINAPI BeginSimulation(void){ec_run(0);}')
exit_src=needle.replace('BeginSimulation','ExitToX64')
if s.count(exit_src)!=1:raise SystemExit('unknown ExitToX64')
# x9 is the indirect x64 destination. Materialize x64 return slot from LR in the private shadow stack.
s=s.replace(exit_src,r'''void WINAPI __attribute__((naked)) ExitToX64(void){
    asm("sub sp, sp, #144\n\t"
        "stp x8, x0, [sp,#0]\n\t"
        "stp x1,x27,[sp,#16]\n\t"
        "add x10,sp,#144\n\t"
        "stp x10,x29,[sp,#32]\n\t"
        "stp x25,x26,[sp,#48]\n\t"
        "stp x2,x3,[sp,#64]\n\t"
        "stp x4,x5,[sp,#80]\n\t"
        "stp x19,x20,[sp,#96]\n\t"
        "stp x21,x22,[sp,#112]\n\t"
        "stp x9,x30,[sp,#128]\n\t"
        "mov x0,sp\n\t"
        "bl \"#ec_exit\"\n\t"
        "ldr x30,[sp,#136]\n\t"
        "add sp,sp,#144\n\t"
        "ret");
}''')
k='if (reason == DLL_PROCESS_ATTACH) LdrDisableThreadCalloutsForDll( inst );'
if s.count(k)!=1:raise SystemExit('unrecognized module init')
s=s.replace(k,'if (reason == DLL_PROCESS_ATTACH) { ec_instance=inst; LdrDisableThreadCalloutsForDll( inst ); }')
Path(sys.argv[2]).write_text(s)
