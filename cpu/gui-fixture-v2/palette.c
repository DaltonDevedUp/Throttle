#include <windows.h>
static unsigned painted, ticks;

__declspec(dllexport) LRESULT CALLBACK procedure(HWND w, UINT msg, WPARAM a, LPARAM b) {
    if(msg == WM_PAINT) {
        PAINTSTRUCT ps;
        RECT swatch = {12, 12, 132, 52};
        HDC dc = BeginPaint(w, &ps);
        /* COLOR_HIGHLIGHT follows the host theme rather than a fixed RGB. */
        if(dc && FillRect(dc, &swatch, GetSysColorBrush(COLOR_HIGHLIGHT)))
            painted = 1;
        EndPaint(w, &ps);
        return 0;
    }
    if(msg == WM_TIMER && a == 31) {
        RECT r;
        DWORD written = 0;
        if(++ticks > 30) { PostQuitMessage(5); return 0; }
        if(!painted || !IsWindowVisible(w) || !GetClientRect(w,&r)
           || r.right < 132 || r.bottom < 52) return 0;
        KillTimer(w,31);
        HANDLE f = CreateFileA("C:\\ThrottlePaletteOutput.txt",GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
        if(f == INVALID_HANDLE_VALUE) { PostQuitMessage(6); return 0; }
        BOOL ok = WriteFile(f,"palette:blue",12,&written,0);
        CloseHandle(f);
        PostQuitMessage(ok && written == 12 ? 0 : 7);
        return 0;
    }
    if(msg == WM_CLOSE) { PostQuitMessage(8); return 0; }
    return DefWindowProcA(w,msg,a,b);
}
void entry(void) {
    WNDCLASSA c = {0};
    c.hInstance = GetModuleHandleA(NULL);
    c.lpfnWndProc = procedure;
    c.lpszClassName = "ThrottlePaletteClass";
    if(!RegisterClassA(&c)) ExitProcess(1);
    HWND w = CreateWindowExA(0,c.lpszClassName,"Throttle | palette test",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,340,150,0,0,c.hInstance,0);
    if(!w) ExitProcess(2);
    ShowWindow(w,SW_SHOWNOACTIVATE);
    UpdateWindow(w);
    if(!SetTimer(w,31,200,0)) ExitProcess(3);
    MSG msg; BOOL got;
    while((got=GetMessageA(&msg,0,0,0))>0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    ExitProcess(got<0?9:(UINT)msg.wParam);
}
