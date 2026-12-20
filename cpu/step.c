// IEEE binary32 position update. Preserve the raw bits at the integer ABI boundary.
typedef union {unsigned int bits; float f;} Scalar;
unsigned int step(unsigned int position,unsigned int velocity,unsigned int dt,unsigned int offset) {
    Scalar p={position},v={velocity},t={dt},delta={offset},next;
    next.f=(p.f+v.f*t.f)+delta.f;
    return next.bits;
}
