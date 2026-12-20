# Bounded i386 core

Portable single-step C interpreter for the owned, 32-bit Windows fixture.
It neither maps PE files nor implements Windows. The caller supplies a contiguous
guest byte array or a checked address mapping callback, sets registers and entry EIP, and dispatches any explicitly
configured imports. No instruction is executed natively from the guest image.

Supports a selected 32-bit, little-endian integer subset including MOV, LEA,
PUSH/POP, CALL/JMP/RET (including RET imm16), Jcc, ADD/SUB/CMP/TEST and logical
ALU operations with ModR/M and SIB addressing. The mapped entry point accepts a flat FS base for supported memory forms,
including Wine’s TEB read. Aligned LOCK INC/DEC/CMPXCHG use host sequentially
consistent atomics. The extended entry point additionally accepts eight XMM
registers and moves bits with MOVSD, MOVSS and MOVUPS. This is not a general
SSE or x87 implementation; 16-bit addressing and general 16-bit arithmetic
are not supported. It is not a
sandbox or a compatibility layer for arbitrary binaries. With the contiguous entry point, the entire supplied
array is readable and writable, including mapped code; execution permissions,
allocation limits and an instruction budget are responsibilities of the caller.
Unsupported operations and out-of-bounds accesses stop without committing
guest register or memory updates. A branch itself validates its target only
when the next instruction is fetched.

The mapped entry point asks the caller to authorize the entire instruction-fetch,
data-read, or data-write span before dereferencing it. Map callbacks must not
change guest state. No host virtual address implicitly grants guest access.

Run `python3 test_core.py` and `python3 test_mapped.py` for the contiguous
and mapped regression suites.
