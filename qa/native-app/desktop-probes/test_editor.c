#include <windows.h>
#include <string.h>
#include <stdio.h>
static HWND w;
BOOL CALLBACK find(HWND h,LPARAM x){wchar_t t[256],c[128];GetWindowTextW(h,t,256);GetClassNameW(h,c,128);if(wcsstr(t,L"throttle-smoke.txt - Visual Studio Code")==t&&!wcscmp(c,L"Chrome_WidgetWin_1")&&IsWindowVisible(h))w=h;return TRUE;}
int main(){EnumWindows(find,0);if(!w)return 2;SetForegroundWindow(w);Sleep(350);if(GetForegroundWindow()!=w)return 3;const wchar_t *s=L"VERIFIED-WINDOWS-EDITOR ";int n=wcslen(s);INPUT in[100]={0};int j=0;for(int i=0;i<n;i++){in[j].type=INPUT_KEYBOARD;in[j].ki.wScan=s[i];in[j++].ki.dwFlags=KEYEVENTF_UNICODE;in[j]=in[j-1];in[j++].ki.dwFlags|=KEYEVENTF_KEYUP;}if(GetForegroundWindow()!=w||SendInput(j,in,sizeof(INPUT))!=j)return 4;Sleep(500);INPUT save[4]={0};int codes[4]={VK_CONTROL,'S','S',VK_CONTROL};for(int i=0;i<4;i++){save[i].type=INPUT_KEYBOARD;save[i].ki.wVk=codes[i];if(i>=2)save[i].ki.dwFlags=KEYEVENTF_KEYUP;}if(GetForegroundWindow()!=w||SendInput(4,save,sizeof(INPUT))!=4)return 5;return 0;}
