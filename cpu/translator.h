#pragma once
#include <cstddef>
using Word=unsigned long long;
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>
using Bytes=std::vector<uint8_t>;

namespace throttle {
// Win64 integer subset. x0 initially zero, x1..4 hold RCX, RDX, R8, R9.
// The final arguments describe a read-only guest region and an execution context.
using Entry=Word (*)(Word,Word,Word,Word,Word,const void*,Word,Word*);
using Native=Word (*)(Word,Word,Word,Word) noexcept;
struct Block { Entry entry; size_t instructions, nativeBytes; bool needsStack, needsNative; };
struct Result { Word value, fault; };
class Translator {
    Block compileImpl(const Bytes&,size_t,size_t,uint32_t,uint32_t);
    uint8_t *arena;
    size_t used=0;
    std::map<std::tuple<Bytes,size_t,size_t,uint32_t,uint32_t>,Block> cache;
public:
    Translator();
    ~Translator();
    Translator(const Translator&)=delete;
    Translator& operator=(const Translator&)=delete;
    Block compile(const Bytes&,size_t entryOffset=0,size_t nativeTarget=SIZE_MAX);
    // Compile a bounded read-only image slice. For this block run()'s memory
    // is the host view starting exactly at dataRva, and size is its byte count.
    // Legacy guest-memory operands and native callbacks are not combined with it.
    Block compileImage(const Bytes&,size_t entryOffset,uint32_t codeRva,uint32_t dataRva);
    static Result run(Block block,Word a,Word b,Word c,Word d,
                      const void *memory=nullptr,Word size=0,Word fuel=4096,Native callback=nullptr);
};
}
