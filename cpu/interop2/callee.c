typedef unsigned long long W;
W combine6(W a,W b,W c,W d,W e,W f) {
    return ((a*b)^(c*d)) + e*f;
}
