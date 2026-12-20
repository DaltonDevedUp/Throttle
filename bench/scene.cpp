// D3D11 swap-chain benchmark. Host QPC intervals and optional D3D11 timestamp queries.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <cstring>
#include <algorithm>

static double clockMs() {
    static auto freq=[] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart * 1000.0 / freq;
}
static void check(HRESULT hr,int line) {
    if(hr!=S_OK) {
        fprintf(stderr,"Scene failed at line %d (0x%08lx)\n",line,(unsigned long)hr);
        exit(1);
    }
}
#define OK(call) check((call),__LINE__)

static ID3DBlob *compile(const char *src,const char *target) {
    ID3DBlob *blob=nullptr,*error=nullptr;
    HRESULT result=D3DCompile(src,strlen(src),nullptr,nullptr,nullptr,"main",target,
                               D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&error);
    if(error) {
        fprintf(stderr,"%s\n",(char*)error->GetBufferPointer());
        error->Release();
    }
    OK(result);
    return blob;
}

struct Vertex { float x,y,z,nx,ny,nz; };
static Vertex point(int i,int j) {
    double u=i*6.283185307/144,v=j*6.283185307/32;
    double r=.62+.22*cos(v);
    return {float(r*cos(u)),float(r*sin(u)),float(.22*sin(v)),
            float(cos(u)*cos(v)),float(sin(u)*cos(v)),float(sin(v))};
}
constexpr int variants=12;
static const char *vertex=R"(
cbuffer Transform : register(b0) { float4 rot; float4 tile; };
struct V { float4 pos:SV_Position; float3 n:TEXCOORD0; };
V main(float3 p:POSITION,float3 n:NORMAL) {
    V o;
    float3 q=float3(p.x,p.y*rot.x-p.z*rot.y,p.y*rot.y+p.z*rot.x);
    float3 m=float3(n.x,n.y*rot.x-n.z*rot.y,n.y*rot.y+n.z*rot.x);
    o.pos=float4((q.x*rot.z-q.y*rot.w)*0.5625,q.x*rot.w+q.y*rot.z,0.5-q.z*0.45,1);
    o.pos.xy=o.pos.xy*tile.z+tile.xy;
    o.n=float3(m.x*rot.z-m.y*rot.w,m.x*rot.w+m.y*rot.z,m.z);
    return o;
})";

int main(int argc,char **argv) {
    bool gpu=argc==4 && !strcmp(argv[3],"gpu");
    bool stress=argc==4 && !strcmp(argv[3],"stress");
    int width=stress?1920:960, height=stress?1080:540;
    if((argc!=3 && !gpu && !stress) || (strcmp(argv[1],"lazy") && strcmp(argv[1],"prewarm"))) return 64;
    bool warm=!strcmp(argv[1],"prewarm");
    int frames=atoi(argv[2]);
    if(frames<variants || frames>7200) return 64;
    const double start=clockMs();
    RECT rect={0,0,stress?1152:width,stress?648:height};
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    AdjustWindowRect(&rect,style,FALSE);
    HWND window=CreateWindowA("STATIC","Throttle   /   Metal  -  D3D11",style,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,
        nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    if(!window) return 2;
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferDesc.Width=width; sd.BufferDesc.Height=height;
    sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count=1;
    sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount=2; sd.OutputWindow=window; sd.Windowed=TRUE;
    sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    IDXGISwapChain *chain;
    D3D_FEATURE_LEVEL feature=D3D_FEATURE_LEVEL_11_0;
    OK(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,
        &feature,1,D3D11_SDK_VERSION,&sd,&chain,&dev,nullptr,&ctx));
    ID3D11Texture2D *buffer;
    OK(chain->GetBuffer(0,__uuidof(ID3D11Texture2D),(void**)&buffer));
    ID3D11RenderTargetView *rt;
    OK(dev->CreateRenderTargetView(buffer,nullptr,&rt));
    D3D11_TEXTURE2D_DESC td{};
    td.Width=width; td.Height=height; td.ArraySize=td.MipLevels=td.SampleDesc.Count=1;
    td.Format=DXGI_FORMAT_D32_FLOAT; td.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    ID3D11Texture2D *depth,*stage;
    ID3D11DepthStencilView *ds;
    OK(dev->CreateTexture2D(&td,nullptr,&depth));
    OK(dev->CreateDepthStencilView(depth,nullptr,&ds));
    td.Format=sd.BufferDesc.Format; td.BindFlags=0;
    td.Usage=D3D11_USAGE_STAGING; td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    OK(dev->CreateTexture2D(&td,nullptr,&stage));
    D3D11_VIEWPORT viewport={0,0,float(width),float(height),0,1};
    ctx->RSSetViewports(1,&viewport);
    std::vector<Vertex> mesh;
    for(int i=0;i<144;i++) for(int j=0;j<32;j++){
        Vertex a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    ID3D11Buffer *vb,*cb;
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth=UINT(mesh.size()*sizeof(Vertex)); bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{mesh.data(),0,0};
    OK(dev->CreateBuffer(&bd,&data,&vb));
    bd.ByteWidth=32; bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    OK(dev->CreateBuffer(&bd,nullptr,&cb));
    UINT stride=sizeof(Vertex),offset=0;
    ctx->IASetVertexBuffers(0,1,&vb,&stride,&offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetConstantBuffers(0,1,&cb);
    double compileStart=clockMs();
    auto code=compile(vertex,"vs_5_0");
    ID3D11VertexShader *vs;
    OK(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&vs));
    D3D11_INPUT_ELEMENT_DESC elements[]={
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};
    ID3D11InputLayout *layout;
    OK(dev->CreateInputLayout(elements,2,code->GetBufferPointer(),code->GetBufferSize(),&layout));
    code->Release();
    ctx->IASetInputLayout(layout);
    ctx->VSSetShader(vs,nullptr,0);
    ID3DBlob *shaders[variants];
    ID3D11PixelShader *ps[variants]{};
    for(int k=0;k<variants;k++){
        char src[1024];
        snprintf(src,sizeof(src),R"(
        float4 main(float4 pos:SV_Position,float3 n:TEXCOORD0):SV_Target {
            n=normalize(n);
            float t=saturate(dot(n,float3(-.5,.6,.62)));
            float rim=1-abs(n.z);
            float h=saturate(dot(n,float3(.36,.48,.8)));
            float3 col=lerp(float3(.08,.28,.9),float3(.05,1,.74),%.6f);
            return float4(col*(.16+.84*t)+float3(.6,.32,1)*rim*rim+pow(h,%.1f),1);
        })",k/11.0,16.0+4*k);
        shaders[k]=compile(src,"ps_5_0");
    }
    double compileMs=clockMs()-compileStart,createMs=0;
    auto draw=[&](int frame,int k){
        if(!ps[k]){
            double begin=clockMs();
            OK(dev->CreatePixelShader(shaders[k]->GetBufferPointer(),shaders[k]->GetBufferSize(),nullptr,&ps[k]));
            createMs+=clockMs()-begin;
        }
        ctx->OMSetRenderTargets(1,&rt,ds);
        const float bg[]={.024f,.035f,.075f,1};
        ctx->ClearRenderTargetView(rt,bg);
        ctx->ClearDepthStencilView(ds,D3D11_CLEAR_DEPTH,1,0);
        ctx->PSSetShader(ps[k],nullptr,0);
        // 24 by 12 overlapping waves, 2,654,208 triangles per stress frame.
        int count=stress?288:1;
        for(int i=0;i<count;++i){
            float phase=stress?((i%24)*.34f+(i/24)*.61f):0;
            float a=.85f+.55f*sinf(frame*.019f+phase),b=frame*.012f+phase;
            float x=stress?((i%24+.5f)/12-1):0;
            float y=stress?((i/24+.5f)/6-1+.025f*sinf(b)):0;
            float transform[]={cosf(a),sinf(a),cosf(b),sinf(b),x,y,stress?.091f:1.f,0};
            ctx->UpdateSubresource(cb,0,nullptr,transform,0,0);
            ctx->Draw(UINT(mesh.size()),0);
        }
    };
    auto read=[&](bool validate){
        ctx->CopyResource(stage,buffer);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        OK(ctx->Map(stage,0,D3D11_MAP_READ,0,&mapped));
        unsigned hash=2166136261u,lit=0;
        if(validate) for(int y=0;y<height;y++){
            auto row=(const unsigned char*)mapped.pData+y*mapped.RowPitch;
            for(int x=0;x<width*4;x++) hash=(hash^row[x])*16777619u;
            for(int x=0;x<width;x++) lit+=row[4*x+2]>30;
        }
        ctx->Unmap(stage,0);
        if(validate && (lit<unsigned(width)*height/100 || lit>unsigned(width)*height*9/10)) { fprintf(stderr,"Invalid image: %u lit pixels\n",lit); exit(3); }
        return hash;
    };
    if(warm){
        for(int k=0;k<variants;k++) draw(0,k);
        read(false);
    }
    // Separate profiling pass. Collect query data after the timed loop only.
    ID3D11Query *range=nullptr;
    std::vector<ID3D11Query*> stamps;
    if(gpu){
        if(frames>360) return 64;
        D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT,0};
        OK(dev->CreateQuery(&q,&range));
        stamps.resize(2*frames);
        q.Query=D3D11_QUERY_TIMESTAMP;
        for(auto &stamp: stamps) OK(dev->CreateQuery(&q,&stamp));

    }
    ShowWindow(window,SW_SHOWNOACTIVATE);
    std::vector<double> times;
    times.reserve(frames);
    if(stress){
        for(int f=0;f<30;++f){
            draw(f,f%variants);
            OK(chain->Present(0,0));
        }
    }
    double previous=clockMs(),startup=previous-start;
    for(int f=0;f<frames;f++){
        MSG msg;
        while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT || (msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE)) return 4;
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        if(!IsWindow(window)) return 4;
        draw(f,f*variants/frames);
        OK(chain->Present(stress?0:1,0));
        double now=clockMs();
        times.push_back(now-previous);
        previous=now;
    }
    if(gpu){
        // Keep swap-chain waits outside the timestamp pairs.
        ID3D11Texture2D *target;
        ID3D11RenderTargetView *screen=rt;
        td.Usage=D3D11_USAGE_DEFAULT;
        td.CPUAccessFlags=0;
        td.BindFlags=D3D11_BIND_RENDER_TARGET;
        OK(dev->CreateTexture2D(&td,nullptr,&target));
        OK(dev->CreateRenderTargetView(target,nullptr,&rt));
        ctx->Begin(range);
        for(int f=0;f<frames;f++){
            ctx->End(stamps[2*f]);
            draw(f,f*variants/frames);
            ctx->End(stamps[2*f+1]);
        }
        ctx->End(range);
        rt->Release();
        target->Release();
        rt=screen;
    }
    unsigned hash=0;
    for(int k=0;k<variants;k++){ draw(3*k,k); hash=hash*31u+read(true); }
    DestroyWindow(window);
    printf("{\"workload\":\"%s\",",stress?"stress":"scene");
    printf("\"mode\":\"%s\",\"startup_ms\":%.4f,\"shader_setup_ms\":%.4f,\"create_ps_ms\":%.4f,\"image\":\"%08x\",\"intervals_ms\":[",
        argv[1],startup,compileMs,createMs,hash);
    for(int i=0;i<frames;i++) printf("%s%.4f",i?",":"",times[i]);
    if(gpu){
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT result{};
        OK(ctx->GetData(range,&result,sizeof result,0));
        if(result.Disjoint || !result.Frequency) return 5;
        printf("],\"frequency_hz\":%llu,\"offscreen_gpu_ms\":[",result.Frequency);
        for(int f=0;f<frames;f++){
            UINT64 a=0,b=0;
            OK(ctx->GetData(stamps[2*f],&a,sizeof a,0));
            OK(ctx->GetData(stamps[2*f+1],&b,sizeof b,0));
            if(b<=a) printf("%snull",f?",":"");
            else printf("%s%.6f",f?",":"",1000.0*(b-a)/result.Frequency);
        }
        for(auto stamp: stamps) stamp->Release();
        range->Release();
    }
    puts("]}");
    ctx->ClearState();
    for(int i=0;i<variants;i++){ if(ps[i]) ps[i]->Release(); shaders[i]->Release(); }
    layout->Release(); vs->Release(); cb->Release(); vb->Release(); stage->Release();
    ds->Release(); depth->Release(); rt->Release(); buffer->Release();
    chain->Release(); ctx->Release(); dev->Release();
}
