/* Native ARM64EC Wine handoff for the frozen, project-owned editor only. */
#include <stdint.h>
#include "winuser.h"
#include "wingdi.h"
struct gui_context { uintptr_t base; uint64_t imports[26]; unsigned depth; unsigned calls,paints; };
struct gui_frame { struct gui_context *g; unsigned char stack[4096]; };
static struct gui_context *gui_active;
static int gui_in(uint64_t v,unsigned n,uint64_t start,unsigned len){return v>=start && n<=len && v-start<=len-n;}
static void gui_abort(const char *reason){ERR("Throttle GUI rejected: %s\n",reason);NtTerminateProcess(GetCurrentProcess(),87);}
static uint64_t gui_read(void *cv,uint64_t a,unsigned n){
 struct gui_frame *f=cv;uint64_t b=f->g->base,v=0;
 if(n>8||!n||!(gui_in(a,n,b+0x1000,0x530)||gui_in(a,n,b+0x2000,0xd0)||gui_in(a,n,b+0x5000,16)||
 gui_in(a,n,b+0x6118,26*8)||gui_in(a,n,(uintptr_t)f->stack,sizeof(f->stack)))){gui_abort("read bounds");return 0;}
 memcpy(&v,(void*)(uintptr_t)a,n);return v;
}
static void gui_write(void *cv,uint64_t a,unsigned n,uint64_t v){
 struct gui_frame *f=cv;
 if(n>8||!n||!(gui_in(a,n,f->g->base+0x5000,16)||gui_in(a,n,(uintptr_t)f->stack,sizeof(f->stack)))){gui_abort("write bounds");return;}
 memcpy((void*)(uintptr_t)a,&v,n);
}
static uint64_t gui_call(void*,uint64_t,uint64_t*);
@GUI_CPU@
static LRESULT CALLBACK gui_proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 struct gui_context *g=gui_active;struct gui_frame f={0};uint64_t r[16]={0};
 if(!g||g->depth>=12){gui_abort("callback depth");return 0;}
 f.g=g;r[4]=(((uintptr_t)f.stack+sizeof(f.stack)-64)&~(uintptr_t)15)-8;
 gui_write(&f,r[4],8,0x475549525445524eULL);
 r[1]=(uintptr_t)w;r[2]=m;r[8]=wp;r[9]=lp;g->depth++;
 if(m==WM_PAINT){g->paints++;ERR("Throttle GUI real WM_PAINT dispatch\n");}
 if(gui_exec(&f,g->base+0x1000,r,g->base+0x1000,g->base+0x145b))gui_abort("callback guest instructions");
 g->depth--;return (LRESULT)r[0];
}
#define A r[1]
#define B r[2]
#define C r[8]
#define D r[9]
#define S(i) gui_read(f,r[4]+32+8*((i)-5),8)
#define P(x) ((void*)(uintptr_t)(x))
#define FN(x) ((__typeof__(&x))(uintptr_t)t)
static uint64_t gui_call(void *cv,uint64_t t,uint64_t *r){
 struct gui_frame *f=cv;struct gui_context *g=f->g;unsigned i;
 for(i=0;i<26;i++)if(g->imports[i]&&g->imports[i]==t)break;
 if(++g->calls>20000){gui_abort("call budget");return 0;}
 switch(i){
 case 0:return FN(CloseHandle)(P(A));
 case 1:return (uintptr_t)FN(CreateFileA)(P(A),B,C,P(D),S(5),S(6),P(S(7)));
 case 2:ERR("Throttle GUI real ExitProcess(%u), native calls=%u paints=%u\n",(unsigned)A,g->calls,g->paints);FN(ExitProcess)((UINT)A);return 0;
 case 3:return (uintptr_t)FN(GetModuleHandleA)(P(A));
 case 4:return FN(WriteFile)(P(A),P(B),C,P(D),P(S(5)));
 case 5:return FN(lstrcmpA)(P(A),P(B));
 case 7:return (uintptr_t)FN(BeginPaint)(P(A),P(B));
 case 8:return (uintptr_t)FN(CreateWindowExA)(A,P(B),P(C),D,S(5),S(6),S(7),S(8),P(S(9)),P(S(10)),P(S(11)),P(S(12)));
 case 9:return FN(DefWindowProcA)(P(A),B,C,D);
 case 10:return FN(DispatchMessageA)(P(A));
 case 11:return FN(EndPaint)(P(A),P(B));
 case 12:return FN(GetClientRect)(P(A),P(B));
 case 13:return (uintptr_t)FN(GetDlgItem)(P(A),B);
 case 14:return FN(GetMessageA)(P(A),P(B),C,D);
 case 15:return FN(GetWindowTextA)(P(A),P(B),C);
 case 16:return FN(GetWindowTextLengthA)(P(A));
 case 17:return FN(IsWindowVisible)(P(A));
 case 18:return FN(KillTimer)(P(A),B);
 case 19:FN(PostQuitMessage)(A);return 0;
 case 20:{
  WNDCLASSA x;
  if(!gui_in(A,sizeof x,(uintptr_t)f->stack,sizeof f->stack)){gui_abort("wndclass stack");return 0;}
  memcpy(&x,P(A),sizeof x);
  if((uintptr_t)x.lpfnWndProc!=g->base+0x1000){gui_abort("wndproc RVA");return 0;}
  x.lpfnWndProc=gui_proc;return FN(RegisterClassA)(&x);}
 case 21:return FN(SendMessageA)(P(A),B,C,D);
 case 22:if(D){gui_abort("unrecognized timer callback");return 0;}return FN(SetTimer)(P(A),B,C,NULL);
 case 23:return FN(ShowWindow)(P(A),B);
 case 24:return FN(TranslateMessage)(P(A));
 case 25:return FN(UpdateWindow)(P(A));
 default:gui_abort("unknown import");return 0;
 }
}
#undef FN
#undef P
#undef S
#undef D
#undef C
#undef B
#undef A
@GUI_BYTES@
static int gui_try_entry(void *base,uint64_t rip){
 static const char *const names[26]={"CloseHandle","CreateFileA","ExitProcess","GetModuleHandleA","WriteFile","lstrcmpA",NULL,"BeginPaint","CreateWindowExA","DefWindowProcA","DispatchMessageA","EndPaint","GetClientRect","GetDlgItem","GetMessageA","GetWindowTextA","GetWindowTextLengthA","IsWindowVisible","KillTimer","PostQuitMessage","RegisterClassA","SendMessageA","SetTimer","ShowWindow","TranslateMessage","UpdateWindow"};
 struct gui_context g={0};struct gui_frame f={0};uint64_t r[16]={0};unsigned i;void *h[2]={0},*p;UNICODE_STRING us;ANSI_STRING as;
 unsigned char check[sizeof(gui_owned_text)]; 
 g.base=(uintptr_t)base;
 if(rip!=g.base+0x124b)return 0;
 if(NtReadVirtualMemory(GetCurrentProcess(),(char*)base+0x1000,check,sizeof gui_owned_text,NULL)||memcmp(check,gui_owned_text,sizeof gui_owned_text)||
    NtReadVirtualMemory(GetCurrentProcess(),(char*)base+0x2000,check,sizeof gui_owned_rdata,NULL)||memcmp(check,gui_owned_rdata,sizeof gui_owned_rdata))return 0;
 if(NtReadVirtualMemory(GetCurrentProcess(),(char*)base+0x6118,g.imports,sizeof g.imports,NULL))return 0;
 for(i=0;i<2;i++){RtlInitUnicodeString(&us,i?L"user32.dll":L"kernel32.dll");if(LdrGetDllHandle(NULL,0,&us,(HMODULE*)&h[i]))return 0;}
 for(i=0;i<26;i++)if(names[i]){
  RtlInitAnsiString(&as,names[i]);if(LdrGetProcedureAddress(h[i>6],&as,0,&p)||(uintptr_t)p!=g.imports[i]){ERR("Throttle GUI actual IAT mismatch: %s\n",names[i]);return 0;}
 }
 if(gui_active){gui_abort("nested entry");return 0;}
 gui_active=&g;f.g=&g;r[4]=(((uintptr_t)f.stack+sizeof(f.stack)-64)&~(uintptr_t)15)-8;
 gui_write(&f,r[4],8,0x475549525445524eULL);
 ERR("Throttle GUI owned x64 editor entered via native ARM64EC; 25 Wine imports verified\n");
 if(gui_exec(&f,rip,r,g.base+0x1000,g.base+0x145b))gui_abort("entry guest instructions");
 gui_active=NULL;gui_abort("entry unexpectedly returned");return 1;
}
