/* Native ARM64EC Wine handoff for hash-pinned, project-owned GUI applications only. */
#include <stdint.h>
#include "winuser.h"
#include "wingdi.h"
struct gui_slot {unsigned rva,module,id;const char *name;};
struct gui_profile {
 const char *name;unsigned entry,entry_end,callback,callback_end,text,text_len,ro,ro_len,bss,bss_len,count;
 const unsigned char *code,*data;const struct gui_slot *slots;
};
@GUI_PROFILES@
struct gui_context { uintptr_t base; const struct gui_profile *p; uint64_t imports[32]; unsigned depth; unsigned calls,paints; };
struct gui_frame { struct gui_context *g; unsigned char stack[4096]; };
static struct gui_context *gui_active;
static int gui_in(uint64_t v,unsigned n,uint64_t start,unsigned len){return v>=start && n<=len && v-start<=len-n;}
static void gui_abort(const char *reason){ERR("Throttle GUI rejected: %s\n",reason);NtTerminateProcess(GetCurrentProcess(),87);}
static uint64_t gui_read(void *cv,uint64_t a,unsigned n){
 struct gui_frame *f=cv;uint64_t b=f->g->base,v=0;
 const struct gui_profile *p=f->g->p;unsigned j;
 for(j=0;j<p->count;j++)if(n==8&&a==b+p->slots[j].rva)return f->g->imports[j];
 if(n>8||!n||!(gui_in(a,n,b+p->text,p->text_len)||gui_in(a,n,b+p->ro,p->ro_len)||gui_in(a,n,b+p->bss,p->bss_len)||gui_in(a,n,(uintptr_t)f->stack,sizeof(f->stack)))){gui_abort("read bounds");return 0;}
 memcpy(&v,(void*)(uintptr_t)a,n);return v;
}
static void gui_write(void *cv,uint64_t a,unsigned n,uint64_t v){
 struct gui_frame *f=cv;
 if(n>8||!n||!(gui_in(a,n,f->g->base+f->g->p->bss,f->g->p->bss_len)||gui_in(a,n,(uintptr_t)f->stack,sizeof(f->stack)))){gui_abort("write bounds");return;}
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
 if(gui_exec(&f,g->base+g->p->callback,r,g->base+g->p->callback,g->base+g->p->callback_end))gui_abort("callback guest instructions");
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
 for(i=0;i<g->p->count;i++)if(g->imports[i]&&g->imports[i]==t)break;
 if(++g->calls>20000){gui_abort("call budget");return 0;}
 if(i==g->p->count){gui_abort("unknown import");return 0;}
 switch(g->p->slots[i].id){
 case GUI_CloseHandle:return FN(CloseHandle)(P(A));
 case GUI_CreateFileA:return (uintptr_t)FN(CreateFileA)(P(A),B,C,P(D),S(5),S(6),P(S(7)));
 case GUI_ExitProcess:ERR("Throttle GUI real ExitProcess(%u), native calls=%u paints=%u\n",(unsigned)A,g->calls,g->paints);FN(ExitProcess)((UINT)A);return 0;
 case GUI_GetModuleHandleA:return (uintptr_t)FN(GetModuleHandleA)(P(A));
 case GUI_WriteFile:return FN(WriteFile)(P(A),P(B),C,P(D),P(S(5)));
 case GUI_lstrcmpA:return FN(lstrcmpA)(P(A),P(B));
 case GUI_BeginPaint:return (uintptr_t)FN(BeginPaint)(P(A),P(B));
 case GUI_CreateWindowExA:return (uintptr_t)FN(CreateWindowExA)(A,P(B),P(C),D,S(5),S(6),S(7),S(8),P(S(9)),P(S(10)),P(S(11)),P(S(12)));
 case GUI_DefWindowProcA:return FN(DefWindowProcA)(P(A),B,C,D);
 case GUI_DispatchMessageA:return FN(DispatchMessageA)(P(A));
 case GUI_EndPaint:return FN(EndPaint)(P(A),P(B));
 case GUI_GetClientRect:return FN(GetClientRect)(P(A),P(B));
 case GUI_GetDlgItem:return (uintptr_t)FN(GetDlgItem)(P(A),B);
 case GUI_GetMessageA:return FN(GetMessageA)(P(A),P(B),C,D);
 case GUI_GetWindowTextA:return FN(GetWindowTextA)(P(A),P(B),C);
 case GUI_GetWindowTextLengthA:return FN(GetWindowTextLengthA)(P(A));
 case GUI_IsWindowVisible:return FN(IsWindowVisible)(P(A));
 case GUI_KillTimer:return FN(KillTimer)(P(A),B);
 case GUI_PostQuitMessage:FN(PostQuitMessage)(A);return 0;
 case GUI_RegisterClassA:{
  WNDCLASSA x;
  if(!gui_in(A,sizeof x,(uintptr_t)f->stack,sizeof f->stack)){gui_abort("wndclass stack");return 0;}
  memcpy(&x,P(A),sizeof x);
  if((uintptr_t)x.lpfnWndProc!=g->base+g->p->callback){gui_abort("wndproc RVA");return 0;}
  x.lpfnWndProc=gui_proc;return FN(RegisterClassA)(&x);}
 case GUI_SendMessageA:return FN(SendMessageA)(P(A),B,C,D);
 case GUI_SetTimer:if(D){gui_abort("unrecognized timer callback");return 0;}return FN(SetTimer)(P(A),B,C,NULL);
 case GUI_ShowWindow:return FN(ShowWindow)(P(A),B);
 case GUI_TranslateMessage:return FN(TranslateMessage)(P(A));
 case GUI_UpdateWindow:return FN(UpdateWindow)(P(A));
 case GUI_FillRect:return FN(FillRect)(P(A),P(B),P(C));
 case GUI_GetSysColorBrush:return (uintptr_t)FN(GetSysColorBrush)(A);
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
static int gui_match(uintptr_t a,const unsigned char *expected,unsigned size){
 unsigned char buf[128];unsigned chunk;
 while(size){chunk=size>sizeof buf?sizeof buf:size;
  if(NtReadVirtualMemory(GetCurrentProcess(),(void*)a,buf,chunk,NULL)||memcmp(buf,expected,chunk))return 0;
  a+=chunk;expected+=chunk;size-=chunk;}
 return 1;
}
static int gui_try_entry(void *base,uint64_t rip){
 struct gui_context g={0};struct gui_frame f={0};uint64_t r[16]={0};unsigned i,j;
 HMODULE h[2]={0};void *p;UNICODE_STRING us;ANSI_STRING as;
 g.base=(uintptr_t)base;
 for(j=0;j<sizeof(gui_profiles)/sizeof(gui_profiles[0]);j++){
  const struct gui_profile *v=&gui_profiles[j];
  if(rip==g.base+v->entry && gui_match(g.base+v->text,v->code,v->text_len) &&
     gui_match(g.base+v->ro,v->data,v->ro_len)){g.p=v;break;}
 }
 if(!g.p)return 0;
 for(i=0;i<2;i++){RtlInitUnicodeString(&us,i?L"user32.dll":L"kernel32.dll");if(LdrGetDllHandle(NULL,0,&us,&h[i]))return 0;}
 for(i=0;i<g.p->count;i++){
  const struct gui_slot *s=&g.p->slots[i];
  RtlInitAnsiString(&as,s->name);
  if(NtReadVirtualMemory(GetCurrentProcess(),(char*)base+s->rva,&g.imports[i],8,NULL)||
     LdrGetProcedureAddress(h[s->module],&as,0,&p)||(uintptr_t)p!=g.imports[i]){
    ERR("Throttle GUI actual IAT mismatch: %s\n",s->name);return 0;}
 }
 if(gui_active){gui_abort("nested entry");return 0;}
 gui_active=&g;f.g=&g;r[4]=(((uintptr_t)f.stack+sizeof(f.stack)-64)&~(uintptr_t)15)-8;
 gui_write(&f,r[4],8,0x475549525445524eULL);
 ERR("Throttle GUI owned x64 %s entered via native ARM64EC; %u Wine imports verified\n",g.p->name,g.p->count);
 if(gui_exec(&f,rip,r,g.base+g.p->entry,g.base+g.p->entry_end))gui_abort("entry guest instructions");
 gui_active=NULL;gui_abort("entry unexpectedly returned");return 1;
}
