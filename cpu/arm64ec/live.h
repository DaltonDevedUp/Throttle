/* Fixed, address-free transport of Wine's validated mapped .text snapshot to the owned-fixture Unix VM. */
#include "../gate2/wire.h"
struct ec_profile {
    unsigned text, length, entry, image, iat, marker, callback_count, callbacks[8];
    unsigned char code[1024];
};
struct ec_packet {
    struct gate_request call;
    U64 base, rip, regs[16], iat[4], returnPC;
    unsigned char code[1024];  /* frozen code region for each owned fixture */
    unsigned marker, profile;
};
