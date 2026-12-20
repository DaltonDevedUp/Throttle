// Offscreen D3D11 smoke test. Each sample includes a blocking GPU readback.
#include <windows.h>
#include <d3d11.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <array>

static void check(HRESULT hr, int line) {
    if (FAILED(hr)) {
        fprintf(stderr, "D3D11 failed at line %d: %08lx\n", line, (unsigned long)hr);
        exit(1);
    }
}
#define CHECK(call) check((call), __LINE__)
int main() {
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    CHECK(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&level,1,
                            D3D11_SDK_VERSION,&dev,nullptr,&ctx));
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=1920; desc.Height=1080;
    desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D *target, *staging;
    ID3D11RenderTargetView *rt;
    CHECK(dev->CreateTexture2D(&desc,nullptr,&target));
    CHECK(dev->CreateRenderTargetView(target,nullptr,&rt));
    desc.Width=desc.Height=1;
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=0;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    CHECK(dev->CreateTexture2D(&desc,nullptr,&staging));
    LARGE_INTEGER hz,a,b;
    QueryPerformanceFrequency(&hz);
    std::array<double,1000> ms{};
    for(int i=0;i<1100;++i) {
        float color[]={float(i&1),float((i>>1)&1),0,1};
        UINT x=(i*83)%1920, y=(i*41)%1080;
        D3D11_BOX box{x,y,0,x+1,y+1,1};
        D3D11_MAPPED_SUBRESOURCE mapped{};
        QueryPerformanceCounter(&a);
        ctx->ClearRenderTargetView(rt,color);
        ctx->CopySubresourceRegion(staging,0,0,0,0,target,0,&box);
        CHECK(ctx->Map(staging,0,D3D11_MAP_READ,0,&mapped));
        auto p=static_cast<const unsigned char*>(mapped.pData);
        bool ok=true;
        for(int c=0;c<4;++c) ok &= (p[c]==color[c]*255);
        ctx->Unmap(staging,0);
        QueryPerformanceCounter(&b);
        if(!ok) { fprintf(stderr,"Pixel mismatch at %d\n",i); return 2; }
        if(i>=100) ms[i-100]=1000.0*(b.QuadPart-a.QuadPart)/hz.QuadPart;
    }
    std::sort(ms.begin(),ms.end());
    printf("{\"probe\":\"clear-readback-v1\",\"samples\":1000,\"p50_ms\":%.6f,\"p99_ms\":%.6f}\n",ms[499],ms[989]);
    staging->Release(); rt->Release(); target->Release(); ctx->Release(); dev->Release();
}
