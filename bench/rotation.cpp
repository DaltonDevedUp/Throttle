// Require the D3D11 renderer explicitly. Do not let SDL silently select D3D9.
#include <windows.h>
#include <cstdio>
#include <cstring>
#define SDL_MAIN_HANDLED
#include <SDL.h>
static int failure(const char *stage) {
    fprintf(stderr,"%s failed: %s\n",stage,SDL_GetError());
    return 1;
}
int main() {
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)!=0) return failure("video");
    auto w=SDL_CreateWindow("Throttle / Direct3D 11 resize test",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,360,SDL_WINDOW_RESIZABLE);
    if(!w) return failure("window");
    int index=-1;
    SDL_RendererInfo info{};
    for(int j=0;j<SDL_GetNumRenderDrivers();j++)
        if(!SDL_GetRenderDriverInfo(j,&info) && !strcmp(info.name,"direct3d11")) index=j;
    if(index<0) return failure("missing D3D11 renderer");
    auto r=SDL_CreateRenderer(w,index,0);
    if(!r) return failure("D3D11");
    if(SDL_GetRendererInfo(r,&info)) return failure("renderer info");
    const char *name=info.name;
    if(!name || strcmp(name,"direct3d11")) return failure("renderer selection");
    for(int i=0;i<2;i++){
        int width=i?800:640, height=i?450:360;
        if(i) SDL_SetWindowSize(w,width,height);
        int x=0,y=0;
        for(int f=0;f<60;f++){
            SDL_PumpEvents();
            if(SDL_SetRenderDrawColor(r,15,46,80,255) || SDL_RenderClear(r) ||
               SDL_GetRendererOutputSize(r,&x,&y)) return failure("present");
            SDL_RenderPresent(r);
            if(x==width && y==height && f>=3) break;
            Sleep(10);
        }
        if(x!=width || y!=height) return failure("size check");
        printf("PASS %s %dx%d\n",name,x,y);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_Quit();
}
