#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cstdlib>
using Bytes=std::vector<unsigned char>;
static Bytes shader(const char *src,UINT flags=0) {
    ID3DBlob *result=nullptr,*warnings=nullptr;
    HRESULT hr=D3DCompile(src,strlen(src),nullptr,nullptr,nullptr,"main","ps_5_0",
                          flags,0,&result,&warnings);
    if(warnings) warnings->Release();
    if(FAILED(hr) || !result) return {};
    auto start=(unsigned char*)result->GetBufferPointer();
    Bytes data(start,start+result->GetBufferSize());
    result->Release();
    return data;
}
int main() {
    const char *a="float4 main():SV_Target {return float4(.25,.5,.75,1);}";
    const char *b="float4 main():SV_Target {return float4(.75,.5,.25,1);}";
    SetEnvironmentVariableA("THROTTLE_HLSL_CACHE","0");
    auto ref=shader(a), other=shader(b);
    if(ref.empty() || other.empty() || ref==other) return 1;
    SetEnvironmentVariableA("THROTTLE_HLSL_CACHE","1");
    if(shader(a)!=ref || shader(a)!=ref || shader(b)!=other || shader(b)!=other) return 2;
    if(!shader("not valid HLSL").empty()) return 3;
    puts("PASS: same bytecode, distinct inputs and compiler failure");
}
