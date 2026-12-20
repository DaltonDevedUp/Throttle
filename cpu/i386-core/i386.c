#include "i386.h"
#include <stddef.h>

typedef uint32_t U;
typedef struct { int reg; U index; } Op;
#define TRY(e) do {int err_=(e); if(err_) return err_;} while(0)

static int region(i386_cpu *c,U a,U n){
    return a>=c->base && n<=c->size && a-c->base<=c->size-n;
}
static int readn(i386_cpu *c,U a,U n,U *v){
    if(!region(c,a,n)) return I386_MEMORY;
    *v=0;
    for(U i=0;i<n;i++) *v|=(U)c->mem[a-c->base+i]<<(8*i);
    return 0;
}
static int fetch(i386_cpu *c,U n,U *v){
    TRY(readn(c,c->eip,n,v)); c->eip+=n; return 0;
}
static int write4(i386_cpu *c,U a,U v){
    if(!region(c,a,4)) return I386_MEMORY;
    for(U i=0;i<4;i++) c->mem[a-c->base+i]=(uint8_t)(v>>(8*i));
    return 0;
}
static U sx8(U b){return (b^128u)-128u;}
static int operand(i386_cpu *c,U m,Op *o){
    U mod=m>>6,rm=m&7,addr=0,d=0;
    o->reg=mod==3; o->index=rm;
    if(o->reg) return 0;
    if(rm==4){
        U s; TRY(fetch(c,1,&s));
        U i=(s>>3)&7;
        if(i!=4) addr+=c->r[i]<<(s>>6);
        rm=s&7;
    }
    if(mod==0 && rm==5) {TRY(fetch(c,4,&d));}
    else {
        addr+=c->r[rm];
        if(mod==1) {TRY(fetch(c,1,&d)); d=sx8(d);}
        if(mod==2) {TRY(fetch(c,4,&d));}
    }
    o->index=addr+d;
    return 0;
}
static int get(i386_cpu *c,Op o,U *v){
    if(o.reg){*v=c->r[o.index];return 0;}
    return readn(c,o.index,4,v);
}
static int put(i386_cpu *c,Op o,U v){
    if(o.reg){c->r[o.index]=v;return 0;}
    return write4(c,o.index,v);
}
static int push(i386_cpu *c,U v){
    c->r[4]-=4;return write4(c,c->r[4],v);
}
static int pop(i386_cpu *c,U *v){
    TRY(readn(c,c->r[4],4,v));c->r[4]+=4;return 0;
}
enum {CF=1,PF=4,AF=16,ZF=64,SF=128,OF=2048};
static U alu(i386_cpu *c,U a,U b,U group){
    U v=0,f=0;
    switch(group){
    case 0: v=a+b;if(v<a)f|=CF;if((~(a^b)&(a^v))>>31)f|=OF;break;
    case 5: case 7:v=a-b;if(a<b)f|=CF;if(((a^b)&(a^v))>>31)f|=OF;break;
    case 1:v=a|b;break;case 4:v=a&b;break;case 6:v=a^b;break;
    }
    if((group==0||group==5||group==7) && ((a^b^v)&16)) f|=AF;
    U x=v&255;x^=x>>4;x^=x>>2;x^=x>>1;
    if(!(x&1))f|=PF;
    if(!v)f|=ZF;
    if(v>>31)f|=SF;
    c->eflags=(c->eflags&~(U)(CF|PF|AF|ZF|SF|OF))|f|2;
    return v;
}
static int cond(U f,U cc){
    int sign=!!(f&SF),over=!!(f&OF),k=0;
    switch(cc>>1){
    case 0:k=over;break;case 1:k=!!(f&CF);break;case 2:k=!!(f&ZF);break;
    case 3:k=!!(f&(CF|ZF));break;case 4:k=sign;break;case 5:k=!!(f&PF);break;
    case 6:k=sign!=over;break;case 7:k=(sign!=over)||!!(f&ZF);break;
    }
    return k^(int)(cc&1);
}
static int run(i386_cpu *c){
    U op,a,b,m,reg,v,g; Op rm;
    TRY(fetch(c,1,&op));
    if(op>=0x50&&op<=0x57) return push(c,c->r[op&7]);
    if(op>=0x58&&op<=0x5f){TRY(pop(c,&a));c->r[op&7]=a;return 0;}
    if(op>=0xb8&&op<=0xbf){TRY(fetch(c,4,&a));c->r[op&7]=a;return 0;}
    if((op>=0x70&&op<=0x7f)||op==0x0f){
        U n=1;
        if(op==0x0f){TRY(fetch(c,1,&op));if(op<0x80||op>0x8f)return I386_UNSUPPORTED;n=4;}
        TRY(fetch(c,n,&a));if(cond(c->eflags,op&15))c->eip+=n==1?sx8(a):a;
        return 0;
    }
    switch(op){
    case 0x90:return 0;
    case 0xc9:c->r[4]=c->r[5];TRY(pop(c,&a));c->r[5]=a;return 0;
    case 0x68:case 0x6a:TRY(fetch(c,op==0x68?4:1,&a));return push(c,op==0x68?a:sx8(a));
    case 0xc2:case 0xc3:b=0;if(op==0xc2){TRY(fetch(c,2,&b));}TRY(pop(c,&a));c->eip=a;c->r[4]+=b;return 0;
    case 0xe8:case 0xe9:case 0xeb:TRY(fetch(c,op==0xeb?1:4,&a));if(op==0xe8){TRY(push(c,c->eip));}c->eip+=op==0xeb?sx8(a):a;return 0;
    case 0xa1:case 0xa3:TRY(fetch(c,4,&a));return op==0xa1?readn(c,a,4,&c->r[0]):write4(c,a,c->r[0]);
    case 0x05:case 0x0d:case 0x25:case 0x2d:case 0x35:case 0x3d:
        TRY(fetch(c,4,&b));g=op>>3;v=alu(c,c->r[0],b,g);if(g!=7)c->r[0]=v;return 0;
    case 0x8d:case 0x89:case 0x8b:case 0xc7:case 0xff:case 0x83:case 0x81:
    case 0x85:case 0x01:case 0x03:case 0x09:case 0x0b:case 0x21:case 0x23:
    case 0x29:case 0x2b:case 0x31:case 0x33:case 0x39:case 0x3b:break;
    default:return I386_UNSUPPORTED;
    }
    TRY(fetch(c,1,&m));reg=(m>>3)&7;TRY(operand(c,m,&rm));
    if(op==0x8d){if(rm.reg)return I386_UNSUPPORTED;c->r[reg]=rm.index;return 0;}
    if(op==0x89)return put(c,rm,c->r[reg]);
    if(op==0xc7){if(reg)return I386_UNSUPPORTED;TRY(fetch(c,4,&v));return put(c,rm,v);}
    TRY(get(c,rm,&a));
    if(op==0x8b){c->r[reg]=a;return 0;}
    if(op==0xff){
        if(reg==2){TRY(push(c,c->eip));c->eip=a;return 0;}
        if(reg==4){c->eip=a;return 0;}
        if(reg==6)return push(c,a);
        return I386_UNSUPPORTED;
    }
    if(op==0x85){(void)alu(c,a,c->r[reg],4);return 0;}
    if(op==0x83||op==0x81){
        g=reg;if(g==2||g==3)return I386_UNSUPPORTED;
        TRY(fetch(c,op==0x83?1:4,&b));if(op==0x83)b=sx8(b);
    }else{
        g=op>>3;b=c->r[reg];if(op&2){U t=a;a=b;b=t;rm=(Op){1,reg};}
    }
    v=alu(c,a,b,g);return g==7?0:put(c,rm,v);
}
int i386_step(i386_cpu *c){
    if(!c||!c->mem||c->size==0||c->base>UINT32_MAX-(c->size-1))return I386_ARGUMENT;
    i386_cpu next=*c;int result=run(&next);
    if(result==0)*c=next;
    return result;
}
