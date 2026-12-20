"""Inventory two project-owned known PE32+ targets; structural requirements, not execution evidence."""
import json, mmap, struct
from pathlib import Path
root = Path(__file__).resolve().parents[2]
def inventory(path):
    with path.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        def u(fmt,off): return struct.unpack_from("<"+fmt,data,off)[0]
        pe=u("I",60); assert data[pe:pe+4]==b"PE\0\0"
        opt=pe+24; assert u("H",opt)==0x20b and u("H",pe+4)==0x8664
        sec=opt+u("H",pe+20)
        sections=[struct.unpack_from("<IIII",data,sec+40*i+8) for i in range(u("H",pe+6))]
        def addr(rva):
            for _,va,raw,off in sections:
                if va<=rva<va+raw: return off+rva-va
            raise ValueError(hex(rva))
        def st(rva):
            a=addr(rva); return data[a:data.find(b"\0",a)].decode("ascii")
        def d(n): return struct.unpack_from("<II",data,opt+112+n*8)
        def imports(delay):
            rva,size=d(13 if delay else 1); result={}
            if not rva: return result
            pos=addr(rva); step=32 if delay else 20
            for off in range(pos,pos+size,step):
                if not any(data[off:off+step]): break
                if delay:
                    assert u("I",off)&1
                    name=u("I",off+4); look=u("I",off+16)
                else: name=u("I",off+12); look=u("I",off) or u("I",off+16)
                ap=addr(look); names=[]
                while u("Q",ap):
                    entry=u("Q",ap);names.append("#"+str(entry&65535) if entry>>63 else st(entry+2));ap+=8
                result[st(name)]=names
            return result
        im,dl=imports(False),imports(True)
        return {"entry_rva":hex(u("I",opt+16)),"ordinary_count":sum(map(len,im.values())),"delay_count":sum(map(len,dl.values())),"directories_bytes":{name:d(i)[1] for i,name in [(3,"unwind"),(9,"tls"),(10,"load_config")]},"ordinary":im,"delay":dl}
if __name__=="__main__":
    print(json.dumps({name:inventory(root/path) for name,path in [("code",".runtime/vscode-win-test/app/Code.exe"),("console",".runtime/cpu/x64-standard.exe")]},indent=2))
