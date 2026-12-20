"""Derive metadata exclusively from the two hash-pinned, project-owned PE images."""
import hashlib
import struct

APIS = [
    "CloseHandle CreateFileA ExitProcess GetModuleHandleA WriteFile lstrcmpA",
    "BeginPaint CreateWindowExA DefWindowProcA DispatchMessageA EndPaint GetClientRect "
    "GetDlgItem GetMessageA GetWindowTextA GetWindowTextLengthA IsWindowVisible KillTimer "
    "PostQuitMessage RegisterClassA SendMessageA SetTimer ShowWindow TranslateMessage "
    "UpdateWindow FillRect GetSysColorBrush",
]
OWNED = (
    ("editor","gui-fixture/editor.exe","bd00996d221f5d65a94c73bd1d5e728f9546ac31b291738218d4c3f9f55c52f5"),
    ("palette","gui-fixture-v2/palette.exe","b951c44e087904fb38fde37003c83de28692f00b8e530c889d4a821fabaad24f"),
)

def generate(root):
    out, profiles = [], []
    for tag,path,digest in OWNED:
        b=(root/path).read_bytes()
        if hashlib.sha256(b).hexdigest()!=digest:
            raise ValueError(f"unrecognised owned PE: {path}")
        def unpack(fmt, offset): return struct.unpack_from('<'+fmt,b,offset)
        nt,=unpack('I',60)
        arch,count=unpack('HH',nt+4)
        opt=nt+24
        assert arch==0x8664 and unpack('H',opt)==(0x20b,)
        hdr=opt+unpack('H',nt+20)[0]
        sections={}
        for j in range(count):
            s=hdr+40*j
            sections[b[s:s+8].rstrip(b'\0')]=unpack('IIII',s+8)
        def off(rva):
            for size,start,raw,p in sections.values():
                if start<=rva<start+min(raw,size): return p+rva-start
            raise ValueError('unmapped RVA')
        def string(r):
            p=off(r); return b[p:b.index(0,p)].decode('ascii')
        ts,t,_,tp=sections[b'.text']; ds,d,_,dp=sections[b'.rdata']
        bs,bss,_,_=sections[b'.bss']
        ep,=unpack('I',opt+16)
        pdata,ps=unpack('II',opt+112+8*3)
        funcs=[unpack('III',off(pdata)+j)[:2] for j in range(0,ps,12)]
        assert len(funcs)==2 and all(t<=lo<hi<=t+ts for lo,hi in funcs)
        (cb,cb_end),=[x for x in funcs if x[0]!=ep]
        (_,ep_end),=[x for x in funcs if x[0]==ep]
        for name,data in [('code',b[tp:tp+ts]),('ro',b[dp:dp+ds])]:
            out.append(f'static const unsigned char {tag}_{name}[]={{'+','.join(map(str,data))+'};')
        imports=[]
        desc=off(unpack('I',opt+120)[0])
        while any(b[desc:desc+20]):
            ilt,_,_,dll,iat=unpack('IIIII',desc); desc+=20
            module=['kernel32.dll','user32.dll'].index(string(dll).lower())
            while (imp:=unpack('Q',off(ilt))[0]):
                name=string(imp+2)
                if name not in APIS[module].split(): raise ValueError('unexpected import '+name)
                imports.append(f'{{{iat},{module},GUI_{name},"{name}"}}')
                iat+=8; ilt+=8
        assert len(imports)<=32
        out.append(f'static const struct gui_slot {tag}_slots[]={{'+','.join(imports)+'};')
        vals=[ep,ep_end,cb,cb_end,t,ts,d,ds,bss,bs,len(imports)]
        profiles.append('{"'+tag+'",'+','.join(map(str,vals))+f',{tag}_code,{tag}_ro,{tag}_slots'+'}')
    return ('enum gui_api {'+','.join('GUI_'+n for group in APIS for n in group.split())+'};\n'
            +'\n'.join(out)+'\nstatic const struct gui_profile gui_profiles[]={'+','.join(profiles)+'};')
