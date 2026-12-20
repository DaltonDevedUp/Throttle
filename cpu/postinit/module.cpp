// Native half of an explicitly selected Wine test module. There is no guest-provided
// code address or guest-provided bytecode: only the audited motion_x64 fixture.
#include "../translator.h"
#include "fixtures.h"
#include <cstdint>
static int evaluate(void *params) noexcept {
    auto a=static_cast<Word*>(params);
    if(!a || a[3]>16) return -1;
    try {
        static throttle::Translator engine;
        static const auto b=engine.compile(motion_x64,motion_entry);
        auto r=engine.run(b,a[0],a[1],a[2],a[3]);
        if(r.fault) return -2;
        a[4]=r.value; return 0;
    } catch(...) {return -3;}
}
extern "C" {extern __attribute__((visibility("default"))) int (*const __wine_unix_call_funcs[])(void *)={evaluate};}
