/* Minimal owned PE half of a Wine 11 builtin/unixlib pair. */
#include <windows.h>
BOOL WINAPI enter(HINSTANCE self, DWORD reason, void *unused) {return TRUE;}
__declspec(dllexport) unsigned throttle_fixture_version(void){return 1;}
