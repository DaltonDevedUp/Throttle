#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static uint8_t arena[8192]; static unsigned calls;
static uint64_t gui_read(void *ctx,uint64_t a,unsigned n){(void)ctx;assert(a<=sizeof arena&&n<=sizeof arena-a);uint64_t v=0;memcpy(&v,arena+a,n);return v;}
static void gui_write(void *ctx,uint64_t a,unsigned n,uint64_t v){(void)ctx;assert(a<=sizeof arena&&n<=sizeof arena-a);memcpy(arena+a,&v,n);}
static uint64_t gui_call(void *ctx,uint64_t to,uint64_t r[16]){(void)ctx;assert(to==0x1066);assert(r[1]==33);assert(r[4]==4096-8);calls++;return 77;}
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
 puts("7 bounded CPU cases pass");}
