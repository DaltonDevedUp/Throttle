"""Independent, read-only evidence for the project-owned PE32 fixture only."""
import hashlib,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
FIXTURE=ROOT/'cpu/i386-fixture/file-add7.exe'
PIN='d75c7478a045a70af16de090f0de67928d96ea04cc66407c4547e07580b6100c'
def need(condition, why):
    if not condition: raise RuntimeError(why)
C_PIN='a16365c899bfe3ffb0248eab927e2fa856472f331922420be6716dd046b066fb'
def inspect(name='file-add7'):
    pin={'file-add7':PIN,'file-add7-c':C_PIN}[name]
    b=FIXTURE.with_name(name+'.exe').read_bytes()
    def u16(o):return struct.unpack_from('<H',b,o)[0]
    def u32(o):return struct.unpack_from('<I',b,o)[0]
    need(hashlib.sha256(b).hexdigest()==pin,'guest differs from QA pin')
    p=u32(60); o=p+24; sections=o+u16(p+20)
    need(b[:2]==b'MZ' and b[p:p+4]==b'PE\0\0' and u16(p+4)==0x14c and u16(o)==0x10b,'not an i386 PE32')
    def raw(rva):
        for i in range(u16(p+6)):
            s=sections+40*i; base=u32(s+12)
            if base<=rva<base+u32(s+16):return u32(s+20)+rva-base
        raise ValueError('unmapped RVA')
    def string(offset):return b[offset:b.index(0,offset)].decode('ascii')
    entry=u32(o+16); desc=raw(u32(o+104)); imports={}
    while u32(desc+12):
        dll=string(raw(u32(desc+12))); thunk=raw(u32(desc) or u32(desc+16)); names=[]
        while u32(thunk):
            names.append(string(raw(u32(thunk))+2)); thunk+=4
        imports[dll.lower()]=sorted(names); desc+=20
    need(imports=={'kernel32.dll':sorted(['CreateFileA','ReadFile','WriteFile','CloseHandle','ExitProcess'])},'unexpected imports')
    return dict(file=name,sha256=pin,format='PE32/i386',entry_va=hex(u32(o+28)+entry),entry_bytes_hex=b[raw(entry):raw(entry)+16].hex(),imports=imports)
