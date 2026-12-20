# Bounded i386 core

Portable single-step C interpreter for the owned, 32-bit Windows fixture.
It neither maps PE files nor implements Windows. The caller supplies a contiguous
guest byte array, sets registers and entry EIP, and dispatches any explicitly
configured imports. No instruction is executed natively from the guest image.

Supports a selected 32-bit, little-endian integer subset including MOV, LEA,
PUSH/POP, CALL/JMP/RET (including RET imm16), Jcc, ADD/SUB/CMP/TEST and logical
ALU operations with ModR/M and SIB addressing. There are no segment overrides,
16-bit operand/address modes, multithreading, FPU or SIMD support. It is not a
sandbox or a compatibility layer for arbitrary binaries. The entire supplied
array is readable and writable, including mapped code; execution permissions,
allocation limits and an instruction budget are responsibilities of the caller.
Unsupported operations and out-of-bounds accesses stop without committing
guest register or memory updates. A branch itself validates its target only
when the next instruction is fetched.

Run the differential regression suite with `python3 test_core.py`.
