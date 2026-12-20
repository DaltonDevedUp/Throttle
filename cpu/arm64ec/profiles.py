"""Build the bounded test-only fixture profiles from hash-pinned owned PE files."""
import hashlib, struct, sys
from pathlib import Path
root=Path(__file__).resolve().parents[2]
fixtures=[
    ('.runtime/cpu/x64-standard.exe','4eb49bce4c89a75aa25beadba3b15ba51e0f0cd218eb3b9758789d2dcdc36951',0,184),
    ('cpu/tls-fixture/tls-check.exe','49d8a14b60df718f0371d65724ef7ef0e148b254cf5c32bde9546e4ceaacb179',0x5000,218),
    ('cpu/tls-fixture-v2/tls-check.exe','ba5673b6a282f91c5f82c3a60b45ed7e588b4329c31f1f19c751ad0144bab509',0xa000,249),
]
def profile(filename,expected,marker,length):
    p=(root/filename).read_bytes()
    if hashlib.sha256(p).hexdigest()!=expected: raise ValueError(filename+' hash mismatch')
    u=lambda off:struct.unpack_from('<I',p,off)[0]
    h=lambda off:struct.unpack_from('<H',p,off)[0]
    q=lambda off:struct.unpack_from('<Q',p,off)[0]
    n=u(60); o=n+24; s=o+h(n+20)
    if p[n:n+4]!=b'PE\0\0' or h(n+4)!=0x8664 or h(o)!=0x20b: raise ValueError('not AMD64 PE')
    sections=[s+40*i for i in range(h(n+6))]
    def raw(rva,size):
        for k in sections:
            r=u(k+12); b=u(k+20); l=u(k+16)
            if r<=rva and rva+size<=r+l and b+rva-r+size<=len(p):return b+rva-r
        raise ValueError('RVA outside file-backed section')
    t=next(k for k in sections if p[k:k+8].rstrip(b'\0')==b'.text')
    text=u(t+12); code=p[raw(text,length):raw(text,length)+length]
    base=q(o+24); entry=u(o+16); image=u(o+56); iat=u(o+112+12*8)
    tls=u(o+112+9*8); callbacks=[]
    if tls:
        array=q(raw(tls,40)+24)-base
        for j in range(9):
            slot=q(raw(array+8*j,8))
            if not slot:break
            callbacks.append(slot-base)
        else:raise ValueError('too many callbacks')
    if not all(text<=r<text+length for r in [entry,*callbacks]) or bool(marker)!=bool(callbacks) or length>1024 or image>1024*1024:raise ValueError('invalid profile')
    return text,length,entry,image,iat,marker,callbacks,code
if __name__=='__main__':
    lines=['/* Generated owned fixture manifests. */','static const struct ec_profile ec_profiles[]={']
    for item in fixtures:
        *fixed, callbacks,code=profile(*item)
        lines.append('{'+','.join(map(str,[*fixed,len(callbacks)]))+',{'+','.join(map(str,callbacks or [0]))+'},{'+','.join(map(str,code))+'}},')
    lines+=['};','#define EC_PROFILE_COUNT (sizeof(ec_profiles)/sizeof(ec_profiles[0]))']
    Path(sys.argv[1]).write_text('\n'.join(lines)+'\n')
