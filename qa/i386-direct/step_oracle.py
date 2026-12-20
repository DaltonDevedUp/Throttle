"""Independent raw PE extraction and startup register oracle."""
import re
import struct

def extract(image, rva, n):
    u16=lambda off:struct.unpack_from('<H',image,off)[0]
    u32=lambda off:struct.unpack_from('<I',image,off)[0]
    pe=u32(0x3c)
    if image[pe:pe+4]!=b'PE\0\0' or u16(pe+4)!=0x014c or u16(pe+24)!=0x10b:
        raise ValueError('not an i386 PE32')
    table=pe+24+u16(pe+20)
    for i in range(u16(pe+6)):
        sec=table+40*i
        va, size, raw=struct.unpack_from('<III',image,sec+12)
        if image[sec:sec+8].rstrip(b'\0')==b'.text' and va<=rva and rva+n<=va+size:
            return image[raw+rva-va:raw+rva-va+n]
    raise ValueError('startup RVA not backed by .text')

def base_of(log):
    m=re.search(r'load_wow64_ntdll loaded .*syswow64.* at (0x[0-9a-f]+)',log,re.I)
    if not m: raise ValueError('missing guest ntdll mapping')
    host=int(m[1],16)
    base=host-(1<<40)
    if not 0<=base<1<<32: raise ValueError('not in guest window')
    return host,base

def verify(log, source):
    import hashlib
    h=r'([0-9a-f]{8})'
    def fields(pattern):
        m=re.search('THROTTLE_WOW32_STEP:'+pattern,log)
        if not m: raise ValueError('missing trace '+pattern)
        return tuple(int(x,16) for x in m.groups())
    try:
        host,base=base_of(log)
        ip,sp,bp,si,ax,arg=fields(f'input eip={h} esp={h} ebp={h} esi={h} eax={h} arg={h}')
        rva=ip-base
        if rva!=0x4de60: raise ValueError('unexpected LdrInitializeThunk RVA')
        image=source.read_bytes()
        code=extract(image,rva,26)
        if code!=bytes.fromhex('6690 55 89e5 56 83ec18 8b7508 8d86b0000000 89442404 893424 e8'):
            raise ValueError('unexpected file bytes')
        if fields(f'step 0 eip={h} bytes=6690 next={h} nop')!=(ip,ip+2):
            raise ValueError('invalid NOP')
        off=[2,3,5,6,9,12,18,22,25]
        expected_sp=[sp-4,sp-4,sp-8,sp-32,sp-32,sp-32,sp-32,sp-32]
        expected_bp=[bp]+[sp-4]*7
        si_load=None
        for i,a in enumerate(off[:-1]):
            j=i+1
            rec=fields(fr'step {j} eip={h} opcode=([0-9a-f]{{2}}) next={h} esp={h} ebp={h} esi={h} eax={h}')
            if rec[:5]!=(ip+a,code[a],ip+off[j],expected_sp[i],expected_bp[i]):
                raise ValueError('bad instruction or stack transition')
            if j==5:
                si_load=rec[5]
                if si_load!=arg: raise ValueError('argument mismatch')
            elif rec[5]!=(si if j<5 else si_load):
                raise ValueError('ESI transition mismatch')
            if rec[6]!=(ax if j<6 else ((arg+0xb0)&0xffffffff)):
                raise ValueError('EAX transition mismatch')
        if fields(f'bounded-stop steps=9 eip={h} next-byte=(e8)')!=(ip+25,0xe8):
            raise ValueError('missing guarded stop at first CALL')
        return dict(ntdll_sha256=hashlib.sha256(image).hexdigest(),host_mapping=hex(host),guest_mapping=hex(base),
                    startup_rva=hex(rva),source_bytes=code.hex(),core_steps=8,explicit_nop=1,
                    initial_eip=hex(ip),final_eip=hex(ip+25),final_esp=hex(expected_sp[-1]),final_ebp=hex(expected_bp[-1]),
                    final_esi=hex(si_load),final_eax=hex(rec[6]),next_opcode='e8')
    except ValueError:
        return None
