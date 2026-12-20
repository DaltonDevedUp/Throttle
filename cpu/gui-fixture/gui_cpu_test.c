#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static uint8_t arena[8192]; static unsigned calls,tail_calls;
static uint64_t gui_read(void *ctx,uint64_t a,unsigned n){(void)ctx;assert(a<=sizeof arena&&n<=sizeof arena-a);uint64_t v=0;memcpy(&v,arena+a,n);return v;}
static void gui_write(void *ctx,uint64_t a,unsigned n,uint64_t v){(void)ctx;assert(a<=sizeof arena&&n<=sizeof arena-a);memcpy(arena+a,&v,n);}
static uint64_t gui_call(void *ctx,uint64_t to,uint64_t r[16]){(void)ctx;if(to==0x1077){assert(r[4]==4104);assert(gui_read(ctx,r[4]+32,8)==123);tail_calls++;return 88;}assert(to==0x1066);assert(r[1]==33);assert(r[4]==4096-8);calls++;return 77;}
#include "gui_cpu.h"
static void testcase(const unsigned char *code,size_t n,int rc,uint64_t out){
 memset(arena,0,sizeof arena);memcpy(arena+256,code,n);uint64_t r[16]={0};r[4]=4096;
 int got=gui_exec(0,256,r,256,256+n);if(got!=rc||r[0]!=out){fprintf(stderr,"got rc=%d rax=%llu expected rc=%d rax=%llu\n",got,(unsigned long long)r[0],rc,(unsigned long long)out);assert(0);}}
int main(void){
 const unsigned char a[]={0x53,0xb9,33,0,0,0,0xbb,0x66,0x10,0,0,0xff,0xd3,0x5b,0xc3};testcase(a,sizeof a,0,77);assert(calls==1);
 const unsigned char b[]={0xb8,0xff,0xff,0xff,0xff,0x83,0xf8,1,0x7e,5,0xb8,0,0,0,0,0xc3};testcase(b,sizeof b,0,UINT32_MAX);
 const unsigned char c[]={0x83,0x3d,1,0,0,0,0,0xc3,0,0,0,0};testcase(c,sizeof c,0,0);
 const unsigned char d[]={0xeb,0x7f};testcase(d,sizeof d,-1,0);
 const unsigned char e[]={0x81};testcase(e,sizeof e,-1,0);
 const unsigned char f[]={0x53,0xc3};testcase(f,sizeof f,-1,0);
 const unsigned char g[]={0xb9,2,0,0,0,0xbf,0,5,0,0,0xb8,0x45,0,0,0,0xf3,0xab,0x8b,0x47,0xfc,0xc3};testcase(g,sizeof g,0,0x45);
 /* Windows x64 tail-call frame: arg 5 follows saved return PC and home space. */
 const unsigned char h[]={0x48,0xc7,0x44,0x24,0x28,123,0,0,0,0xb8,0x77,0x10,0,0,0xff,0xe0};testcase(h,sizeof h,0,88);assert(tail_calls==1);
 /* palette.exe 1307: CMOVE ecx,[rsp+0x78] uses the earlier TEST eax,eax. */
 unsigned char i[]={0xc7,0x44,0x24,0x78,42,0,0,0,0xb8,0,0,0,0,0x85,0xc0,0xb9,9,0,0,0,0x0f,0x44,0x4c,0x24,0x78,0x89,0xc8,0xc3};
 testcase(i,sizeof i,0,42);memset(i+9,0xff,4);testcase(i,sizeof i,0,9);
 /* RegisterClassA returns an ATOM. A nonzero high half must not defeat TEST AX,AX. */
 unsigned char j[]={0xb8,0,0,1,0,0x66,0x85,0xc0,0x74,2,0x31,0xc0,0xc3};
 testcase(j,sizeof j,0,65536);j[1]=1;testcase(j,sizeof j,0,0);
 puts("12 bounded CPU cases pass");}
