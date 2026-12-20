#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static HWND found;
static BOOL CALLBACK check(HWND w,LPARAM data){WCHAR t[512]={0},c[256]={0},p[1024]={0}; DWORD pid=0,n=1024;GetWindowThreadProcessId(w,&pid);HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,0,pid);if(h && QueryFullProcessImageNameW(h,0,p,&n) && n>8 && !_wcsicmp(p+n-8,L"Code.exe") && IsWindowVisible(w)){GetWindowTextW(w,t,512);GetClassNameW(w,c,256);RECT r;GetClientRect(w,&r);wprintf(L"pid=%lu hwnd=%p class=%ls title=%ls client=%ldx%ld\n",pid,w,c,t,r.right,r.bottom);if(wcsstr(t,L"throttle-smoke.txt - Visual Studio Code") && !wcscmp(c,L"Chrome_WidgetWin_1")) {found=w;PostMessageW(w,WM_CLOSE,0,0);}}if(h)CloseHandle(h);return TRUE;}
int main(){EnumWindows(check,0);return found?0:1;}
