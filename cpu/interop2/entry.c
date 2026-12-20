typedef unsigned long long W;
extern W combine6(W,W,W,W,W,W);
/* On normal process startup the caller-provided registers are unspecified.
   The native verification harness supplies them for differential ABI testing. */
W entry(W a,W b,W c,W d) {
    return combine6(a,b,c,d,a^d,b^c);
}
