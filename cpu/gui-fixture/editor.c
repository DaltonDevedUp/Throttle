#include <windows.h>
static HWND edit;
static unsigned painted;
static unsigned ticks;
#define TIMER 42
#define SAVE 17
static LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b){
    switch(m){
    case WM_PAINT:{
        PAINTSTRUCT ps; BeginPaint(w,&ps); EndPaint(w,&ps); ++painted; return 0;
    }
    case WM_TIMER:{
        RECT r;
        if (++ticks > 25) { PostQuitMessage(5); return 0; }
        if(!painted || !IsWindowVisible(w) || !IsWindowVisible(edit) ||
           !GetClientRect(w,&r) || r.right<200 || r.bottom<70) return 0;
        KillTimer(w,TIMER);
        int end=GetWindowTextLengthA(edit);
        SendMessageA(edit,EM_SETSEL,end,end);
        SendMessageA(edit,EM_REPLACESEL,FALSE,(LPARAM)" ready");
        SendMessageA(w,WM_COMMAND,MAKEWPARAM(SAVE,BN_CLICKED),(LPARAM)GetDlgItem(w,SAVE));
        return 0;
    }
    case WM_COMMAND:
        if(LOWORD(a)==SAVE && HIWORD(a)==BN_CLICKED){
            char buf[80]; DWORD wrote=0;
            int n=GetWindowTextA(edit,buf,sizeof buf);
            if(lstrcmpA(buf,"Throttle editor ready")){PostQuitMessage(6); return 0;}
            HANDLE f=CreateFileA("C:\\ThrottleGuiFixtureOutput.txt",GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
            if(f==INVALID_HANDLE_VALUE){PostQuitMessage(7);return 0;}
            BOOL ok=WriteFile(f,buf,(DWORD)n,&wrote,0); CloseHandle(f);
            PostQuitMessage(ok && wrote==(DWORD)n ? 0 : 8); return 0;
        }
        break;
    case WM_CLOSE: PostQuitMessage(9);return 0;
    }
    return DefWindowProcA(w,m,a,b);
}
void entry(void){
    HINSTANCE i=GetModuleHandleA(NULL);
    WNDCLASSA c={0}; c.lpfnWndProc=procedure;c.hInstance=i;c.lpszClassName="ThrottleFixture";
    if(!RegisterClassA(&c))ExitProcess(1);
    HWND w=CreateWindowExA(0,c.lpszClassName,"Throttle | editor smoke test",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,380,160,NULL,NULL,i,NULL);
    if(!w)ExitProcess(2);
    edit=CreateWindowExA(WS_EX_CLIENTEDGE,"EDIT","Throttle editor",WS_VISIBLE|WS_CHILD|ES_AUTOHSCROLL,12,12,315,28,w,NULL,i,NULL);
    HWND button=CreateWindowExA(0,"BUTTON","Save",WS_VISIBLE|WS_CHILD|BS_PUSHBUTTON,12,52,80,28,w,(HMENU)SAVE,i,NULL);
    if(!edit||!button)ExitProcess(3);
    ShowWindow(w,SW_SHOWNOACTIVATE);UpdateWindow(w);
    if(!SetTimer(w,TIMER,250,NULL))ExitProcess(4);
    MSG msg; BOOL got;
    while((got=GetMessageA(&msg,0,0,0))>0){TranslateMessage(&msg);DispatchMessageA(&msg);}
    ExitProcess(got<0?10:(UINT)msg.wParam);
}
