"""Independent read-only metadata inspection for the Gate 2 test-owned PE."""
import hashlib
import struct
import sys
import json
from pathlib import Path


def inspect(path):
    image = Path(path).read_bytes()

    def read(fmt, offset):
        if offset < 0 or offset + struct.calcsize(fmt) > len(image):
            raise ValueError(f"out-of-bounds header at {offset:#x}")
        return struct.unpack_from(fmt, image, offset)

    if image[:2] != b"MZ":
        raise ValueError("expected MZ")
    pe, = read("<I", 0x3C)
    if image[pe:pe + 4] != b"PE\0\0":
        raise ValueError("expected PE")
    machine, sections, _, _, _, optional_size, _ = read("<HHIIIHH", pe + 4)
    opt = pe + 24
    if machine != 0x8664 or read("<H", opt)[0] != 0x20B:
        raise ValueError("expected AMD64 PE32+")
    if optional_size < 128:
        raise ValueError("truncated directory table")
    entry, = read("<I", opt + 16)
    section_alignment, file_alignment = read("<II", opt + 32)
    subsystem, = read("<H", opt + 68)
    directories, = read("<I", opt + 108)
    if subsystem != 3 or directories < 2:
        raise ValueError("expected Windows console subsystem with imports")
    imp, imp_size = read("<II", opt + 120)

    table = []
    for i in range(sections):
        off = opt + optional_size + i * 40
        raw_name, virtual_size, va, raw_size, ptr, _, _, _, _, flags = read("<8sIIIIIIHHI", off)
        table.append((va, min(raw_size, virtual_size or raw_size), ptr, flags,
                      raw_name.split(b"\0")[0].decode("ascii")))

    def locate(rva, length=1):
        for va, size, ptr, flags, name in table:
            if va <= rva and rva + length <= va + size and ptr + rva - va + length <= len(image):
                return ptr + (rva - va), ptr + size, flags, name
        raise ValueError(f"unbacked RVA {rva:#x}")

    def string(rva):
        ptr, end, _, _ = locate(rva)
        stop = image.find(b"\0", ptr, min(end, ptr + 512))
        if stop == -1:
            raise ValueError("unterminated string")
        return image[ptr:stop].decode("ascii")

    entry_ptr, _, entry_flags, entry_section = locate(entry, 16)
    if not entry_flags & 0x20000000:
        raise ValueError("entry is not in an executable section")
    if not imp or not 20 <= imp_size <= 65536:
        raise ValueError("invalid or absent import directory")

    parsed = {}
    name_offsets = {}
    for offset in range(0, imp_size - 19, 20):
        ptr, _, _, _ = locate(imp + offset, 20)
        oft, stamp, forwarder, name, ft = read("<IIIII", ptr)
        if not any((oft, stamp, forwarder, name, ft)):
            break
        dll = string(name)
        if dll.lower() in parsed:
            raise ValueError("duplicate import descriptor")
        names = []
        for ix in range(1024):
            ptr, _, _, _ = locate((oft or ft) + ix * 8, 8)
            thunk, = read("<Q", ptr)
            if not thunk:
                break
            if thunk >> 63:
                names.append(f"ordinal:{thunk & 0xffff}")
            else:
                name_string = string(thunk + 2)
                names.append(name_string)
                name_offsets[f"{dll.lower()}!{name_string}"] = locate(thunk + 2)[0]
        else:
            raise ValueError("unterminated import table")
        parsed[dll.lower()] = names
    else:
        raise ValueError("unterminated import directory")
    if not parsed:
        raise ValueError("expected Windows imports")
    return {"sha256": hashlib.sha256(image).hexdigest(), "size": len(image),
            "machine": "0x8664", "format": "PE32+", "subsystem": "Windows console",
            "section_alignment": hex(section_alignment), "file_alignment": hex(file_alignment),
            "entry_rva": hex(entry), "entry_file_offset": hex(entry_ptr), "entry_section": entry_section,
            "entry_first_16_bytes": image[entry_ptr:entry_ptr+16].hex(), "imports": parsed,
            "import_name_file_offsets": name_offsets}


if __name__ == "__main__":
    print(json.dumps(inspect(sys.argv[1]), indent=2))
