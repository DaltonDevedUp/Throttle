"""Verify the linked PE code matches each complete object, including local calls."""
import re
from pathlib import Path
from struct import unpack_from

d = Path('.runtime/cpu')
asm = (d/'oracle.asm').read_text()
pe = (d/'oracle.exe').read_bytes()
header, = unpack_from('<I', pe, 0x3c)
sections, = unpack_from('<H', pe, header + 6)
optional_size, = unpack_from('<H', pe, header + 20)
optional = header + 24
if pe[header:header+4] != b'PE\0\0' or unpack_from('<H', pe, optional)[0] != 0x20b:
    raise ValueError('Expected PE32+')
base, = unpack_from('<Q', pe, optional + 24)
for i in range(sections):
    section = optional + optional_size + 40*i
    if pe[section:section+8].rstrip(b'\0') == b'.text':
        rva, length, raw = unpack_from('<III', pe, section + 12)
        break
else:
    raise ValueError('Missing .text')

def symbol(name):
    address, = re.findall(rf'^([0-9a-f]+) <{name}>:$', asm, re.M)
    return int(address, 16) - base - rva

records = []
for name in ['motion','bounce','score','samples','step','nested','recur','preserve','bridge']:
    start = symbol({'nested':'finish', 'preserve':'scramble', 'bridge':'combine'}.get(name, name))
    entry = symbol(name) - start
    obj = (d/(name+'.bin')).read_bytes().rstrip(b'\x90')
    body = pe[raw+start:raw+start+len(obj)]
    if not (0 <= start <= length-len(obj) and 0 <= entry < len(obj)
            and obj.endswith(b'\xc3') and body == obj):
        raise ValueError(f'Unexpected function layout: {name}')
    records.append(f'static constexpr size_t {name}_entry = {entry};')
    records.append('static const Bytes '+name+'_x64 = {'+', '.join(hex(b) for b in body)+'};')
(d/'fixtures.h').write_text('\n'.join(records)+'\n')
