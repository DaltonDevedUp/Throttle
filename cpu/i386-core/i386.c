#include "i386.h"
#include <stddef.h>

typedef uint32_t U;
typedef struct { int reg; U index; } Op;
#define TRY(e) do {int err_=(e); if(err_) return err_;} while(0)

typedef struct { i386_cpu cpu; const i386_bus *bus; U segment; i386_xstate *x; } Exec;
static uint8_t *span(Exec *c,U a,U n,int access){
    if(!n || a>UINT32_MAX-(n-1)) return NULL;
    return c->bus->map(c->bus->ctx,a,n,access);
}
static int load(Exec *c,U a,U n,U *v,int access){
    const uint8_t *p=span(c,a,n,access);
    if(!p) return I386_MEMORY;
    *v=0;
    for(U i=0;i<n;i++) *v|=(U)p[i]<<(8*i);
    return 0;
}
static int readn(Exec *c,U a,U n,U *v){return load(c,a,n,v,I386_READ);}
static int fetch(Exec *c,U n,U *v){
    TRY(load(c,c->cpu.eip,n,v,I386_EXEC)); c->cpu.eip+=n; return 0;
}
static int write4(Exec *c,U a,U v){
    uint8_t *p=span(c,a,4,I386_WRITE);
    if(!p) return I386_MEMORY;
    for(U i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
    return 0;
}
static U sx8(U b){return (b^128u)-128u;}
static int operand(Exec *c,U m,Op *o){
    U mod=m>>6,rm=m&7,addr=0,d=0;
    o->reg=mod==3; o->index=rm;
    if(o->reg) return 0;
    if(rm==4){
        U s; TRY(fetch(c,1,&s));
        U i=(s>>3)&7;
        if(i!=4) addr+=c->cpu.r[i]<<(s>>6);
        rm=s&7;
    }
    if(mod==0 && rm==5) {TRY(fetch(c,4,&d));}
    else {
        addr+=c->cpu.r[rm];
        if(mod==1) {TRY(fetch(c,1,&d)); d=sx8(d);}
        if(mod==2) {TRY(fetch(c,4,&d));}
    }
    o->index=addr+d;
    return 0;
}
static int get(Exec *c,Op o,U *v){
    if(o.reg){*v=c->cpu.r[o.index];return 0;}
    return readn(c,c->segment+o.index,4,v);
}
static int put(Exec *c,Op o,U v){
    if(o.reg){c->cpu.r[o.index]=v;return 0;}
    return write4(c,c->segment+o.index,v);
}
static int get8(Exec *c,Op o,U *v){
    if(o.reg){*v=(c->cpu.r[o.index&3]>>(o.index<4?0:8))&255;return 0;}
    return readn(c,c->segment+o.index,1,v);
}
static int put8(Exec *c,Op o,U v){
    if(o.reg){
        U shift=o.index<4?0:8, *reg=&c->cpu.r[o.index&3];
        *reg=(*reg&~(255u<<shift))|((v&255)<<shift);
    }else{
        uint8_t *p=span(c,c->segment+o.index,1,I386_WRITE);
        if(!p)return I386_MEMORY;
        *p=(uint8_t)v;
    }
    return 0;
}
static int push(Exec *c,U v){
    c->cpu.r[4]-=4;return write4(c,c->cpu.r[4],v);
}
static int pop(Exec *c,U *v){
    TRY(readn(c,c->cpu.r[4],4,v));c->cpu.r[4]+=4;return 0;
}
enum {CF=1,PF=4,AF=16,ZF=64,SF=128,OF=2048};
static U alu(Exec *c,U a,U b,U group){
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
    c->cpu.eflags=(c->cpu.eflags&~(U)(CF|PF|AF|ZF|SF|OF))|f|2;
    return v;
}
static U logic8(Exec *c,U v){
    (void)alu(c,v,v,4);if(v&128)c->cpu.eflags|=SF;
    return v;
}
static U sub8(Exec *c,U a,U b,U borrow){
    U v=(a-b-borrow)&255,f=0,x=v;
    if(a<b+borrow)f|=CF;
    if((a^b^v)&16)f|=AF;
    if((a^b)&(a^v)&128)f|=OF;
    if(!v)f|=ZF;
    if(v&128)f|=SF;
    x^=x>>4;x^=x>>2;x^=x>>1;if(!(x&1))f|=PF;
    c->cpu.eflags=(c->cpu.eflags&~(U)(CF|PF|AF|ZF|SF|OF))|f|2;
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
/* Only naturally aligned, lock-free 32-bit operations are supported. */
static int locked(Exec *c){
    U op,m;Op rm;
    TRY(fetch(c,1,&op));
    int cas=op==0x0f;
    if(cas){TRY(fetch(c,1,&op));if(op!=0xb1)return I386_UNSUPPORTED;}
    else if(op!=0xff)return I386_UNSUPPORTED;
    TRY(fetch(c,1,&m));U g=(m>>3)&7;
    if(!cas&&g!=0 && g!=1)return I386_UNSUPPORTED;
    TRY(operand(c,m,&rm));
    if(rm.reg)return I386_UNSUPPORTED;
    U addr=c->segment+rm.index;
    uint8_t *r=span(c,addr,4,I386_READ),*w=span(c,addr,4,I386_WRITE);
    if(!r||!w||r!=w)return I386_MEMORY;
    if((addr&3)||((uintptr_t)w&3)||!__atomic_always_lock_free(4,0))return I386_UNSUPPORTED;
    U *p=(U*)(void*)w;
    if(cas){
        U expected=c->cpu.r[0], actual=expected;
        __atomic_compare_exchange_n(p,&actual,c->cpu.r[g],0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);
        (void)alu(c,expected,actual,7);
        c->cpu.r[0]=actual;
    }else{
        U cf=c->cpu.eflags&CF;
        U old=__atomic_fetch_add(p,g==0?1u:UINT32_MAX,__ATOMIC_SEQ_CST);
        (void)alu(c,old,1,g==0?0:5);
        c->cpu.eflags=(c->cpu.eflags&~(U)CF)|cf;
    }
    return 0;
}
/* Legacy SSE move instructions only. Scalar register loads preserve the
 * destination upper lanes; scalar memory loads clear them. */
static int xmm_move(Exec *c,U op,U n){
    if(!c->x || (op!=0x10 && op!=0x11))return I386_UNSUPPORTED;
    U m; Op rm;TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));
    uint8_t *reg=c->x->xmm[(m>>3)&7];
    uint8_t *other=rm.reg?c->x->xmm[rm.index]:
        span(c,c->segment+rm.index,n,op==0x10?I386_READ:I386_WRITE);
    if(!other)return I386_MEMORY;
    uint8_t *src=op==0x10?other:reg,*dest=op==0x10?reg:other;
    for(U i=0;i<n;i++)dest[i]=src[i];
    if(!rm.reg && op==0x10)for(U i=n;i<16;i++)reg[i]=0;
    return 0;
}
static U lane(const uint8_t *p){return (U)p[0]|(U)p[1]<<8|(U)p[2]<<16|(U)p[3]<<24;}
static void setlane(uint8_t *p,U v){for(U i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static int xmm_integer(Exec *c,U op){
    U m,v,imm=0;Op rm;
    if(!c->x)return I386_UNSUPPORTED;
    TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));
    uint8_t *dst=c->x->xmm[(m>>3)&7], copy[16];
    if(op==0x6e){
        TRY(get(c,rm,&v));setlane(dst,v);
        for(U i=4;i<16;i++)dst[i]=0;
        return 0;
    }
    if(op==0x70){TRY(fetch(c,1,&imm));}
    const uint8_t *src=rm.reg?c->x->xmm[rm.index]:span(c,c->segment+rm.index,16,I386_READ);
    if(!src)return I386_MEMORY;
    for(U i=0;i<16;i++)copy[i]=src[i];
    if(op==0xef){for(U i=0;i<16;i++)dst[i]^=copy[i];}
    else for(U i=0;i<4;i++){
        v=op==0x70?lane(copy+4*((imm>>(2*i))&3)):lane(dst+4*i)+lane(copy+4*i);
        setlane(dst+4*i,v);
    }
    return 0;
}
static int run(Exec *c){
    U op,a,b,m,reg,v,g; Op rm;
    TRY(fetch(c,1,&op));
    if(op==0x64){c->segment=c->bus->fs_base; TRY(fetch(c,1,&op));}
    if(op==0xf2||op==0xf3){
        U n=op==0xf2?8:4;TRY(fetch(c,1,&op));
        if(op!=0x0f)return I386_UNSUPPORTED;
        TRY(fetch(c,1,&op));if(n==4 && (op==0x6f||op==0x7f))return xmm_move(c,op==0x6f?0x10:0x11,16);return xmm_move(c,op,n);
    }
    if(op==0xf0)return locked(c);
    if(op==0x66){
        TRY(fetch(c,1,&op));
        if(op==0x2b){
            TRY(fetch(c,1,&m));reg=(m>>3)&7;TRY(operand(c,m,&rm));
            a=c->cpu.r[reg]&65535;
            if(rm.reg)b=c->cpu.r[rm.index]&65535;
            else TRY(readn(c,c->segment+rm.index,2,&b));
            v=(a-b)&65535;
            U f=0;
            if(a<b)f|=CF;
            if((a^b^v)&16)f|=AF;
            if((a^b)&(a^v)&0x8000)f|=OF;
            if(!v)f|=ZF;
            if(v&0x8000)f|=SF;
            U x=v&255;x^=x>>4;x^=x>>2;x^=x>>1;if(!(x&1))f|=PF;
            c->cpu.eflags=(c->cpu.eflags&~(U)(CF|PF|AF|ZF|SF|OF))|f|2;
            c->cpu.r[reg]=(c->cpu.r[reg]&0xffff0000)|v;
            return 0;
        }
        if(op==0xc7||op==0x89){
            TRY(fetch(c,1,&m));reg=(m>>3)&7;TRY(operand(c,m,&rm));
            if(op==0xc7){if(reg)return I386_UNSUPPORTED;TRY(fetch(c,2,&v));}
            else v=c->cpu.r[reg];
            if(rm.reg)c->cpu.r[rm.index]=(c->cpu.r[rm.index]&0xffff0000)|(v&0xffff);
            else {uint8_t *p=span(c,c->segment+rm.index,2,I386_WRITE);if(!p)return I386_MEMORY;p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
            return 0;
        }
        U prefix=2;
        while(op==0x66 || op==0x2e){TRY(fetch(c,1,&op));if(++prefix>7)return I386_UNSUPPORTED;}
        if(op==0x90)return 0;
        if(op!=0x0f)return I386_UNSUPPORTED;
        TRY(fetch(c,1,&op));if(prefix==2 && (op==0x6e||op==0x70||op==0xfe||op==0xef))return xmm_integer(c,op);if(op!=0x1f)return I386_UNSUPPORTED;
        TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));return (m&56)?I386_UNSUPPORTED:0;
    }
    if(op>=0x40&&op<0x50){
        U cf=c->cpu.eflags&CF;reg=op&7;
        c->cpu.r[reg]=alu(c,c->cpu.r[reg],1,(op&8)?5:0);
        c->cpu.eflags=(c->cpu.eflags&~(U)CF)|cf;return 0;
    }
    if(op>=0x50&&op<=0x57) return push(c,c->cpu.r[op&7]);
    if(op>=0x58&&op<=0x5f){TRY(pop(c,&a));c->cpu.r[op&7]=a;return 0;}
    if(op>=0xb0&&op<=0xb7){TRY(fetch(c,1,&a));return put8(c,(Op){1,op&7},a);}
    if(op>=0xb8&&op<=0xbf){TRY(fetch(c,4,&a));c->cpu.r[op&7]=a;return 0;}
    if((op>=0x70&&op<=0x7f)||op==0x0f){
        U n=1;
        if(op==0x0f){
            TRY(fetch(c,1,&op));
            if(op==0x10||op==0x11)return xmm_move(c,op,16);
            if(op==0xbd){
                TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));TRY(get(c,rm,&a));
                if(!a)c->cpu.eflags|=ZF;
                else {
                    U bit=0;while(a>>=1)bit++;
                    c->cpu.r[(m>>3)&7]=bit;c->cpu.eflags&=~(U)ZF;
                }
                return 0;
            }
            if(op==0xa3){
                TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));if(!rm.reg)return I386_UNSUPPORTED;
                U bit=(c->cpu.r[rm.index]>>(c->cpu.r[(m>>3)&7]&31))&1;
                c->cpu.eflags=(c->cpu.eflags&~(U)CF)|bit;return 0;
            }
            if(op==0xb6 || op==0xb7 || op==0xbe || (op>=0x90 && op<=0x9f) || op==0x1f){
                TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));
                if(op==0x1f)return (m&56)?I386_UNSUPPORTED:0;
                if(op>=0x90 && op<=0x9f)return put8(c,rm,(U)cond(c->cpu.eflags,op&15));
                if(op==0xb7){
                    if(rm.reg)a=c->cpu.r[rm.index]&65535;
                    else TRY(readn(c,c->segment+rm.index,2,&a));
                }else TRY(get8(c,rm,&a));
                c->cpu.r[(m>>3)&7]=op==0xbe?sx8(a):a;return 0;
            }
            if(op>=0x40&&op<=0x4f){
                TRY(fetch(c,1,&m));TRY(operand(c,m,&rm));TRY(get(c,rm,&a));
                if(cond(c->cpu.eflags,op&15))c->cpu.r[(m>>3)&7]=a;
                return 0;
            }
            if(op<0x80||op>0x8f)return I386_UNSUPPORTED;
            n=4;
        }
        TRY(fetch(c,n,&a));if(cond(c->cpu.eflags,op&15))c->cpu.eip+=n==1?sx8(a):a;
        return 0;
    }
    switch(op){
    case 0xa8:
        TRY(fetch(c,1,&b));(void)logic8(c,(c->cpu.r[0]&255)&b);return 0;
    case 0x24:case 0x0c:
        TRY(fetch(c,1,&b));a=c->cpu.r[0]&255;
        return put8(c,(Op){1,0},logic8(c,op==0x24?a&b:a|b));
    case 0x1c:TRY(fetch(c,1,&b));a=c->cpu.r[0]&255;
        v=sub8(c,a,b,c->cpu.eflags&CF);return put8(c,(Op){1,0},v);
    case 0x90:return 0;
    case 0xc9:c->cpu.r[4]=c->cpu.r[5];TRY(pop(c,&a));c->cpu.r[5]=a;return 0;
    case 0x68:case 0x6a:TRY(fetch(c,op==0x68?4:1,&a));return push(c,op==0x68?a:sx8(a));
    case 0xc2:case 0xc3:b=0;if(op==0xc2){TRY(fetch(c,2,&b));}TRY(pop(c,&a));c->cpu.eip=a;c->cpu.r[4]+=b;return 0;
    case 0xe8:case 0xe9:case 0xeb:TRY(fetch(c,op==0xeb?1:4,&a));if(op==0xe8){TRY(push(c,c->cpu.eip));}c->cpu.eip+=op==0xeb?sx8(a):a;return 0;
    case 0xa1:case 0xa3:TRY(fetch(c,4,&a));a+=c->segment;return op==0xa1?readn(c,a,4,&c->cpu.r[0]):write4(c,a,c->cpu.r[0]);
    case 0x05:case 0x0d:case 0x25:case 0x2d:case 0x35:case 0x3d:
        TRY(fetch(c,4,&b));g=op>>3;v=alu(c,c->cpu.r[0],b,g);if(g!=7)c->cpu.r[0]=v;return 0;
    case 0x8d:case 0x89:case 0x8b:case 0xc7:case 0xff:case 0x83:case 0x81:
    case 0x28:case 0xd3:case 0x20:case 0x08:case 0x3a:case 0xd1:case 0xc1:case 0x88:case 0x8a:case 0xc6:case 0x84:case 0xf7:case 0x80:case 0xf6:case 0x85:case 0x01:case 0x03:case 0x09:case 0x0b:case 0x21:case 0x23:
    case 0x29:case 0x2b:case 0x31:case 0x33:case 0x39:case 0x3b:break;
    default:return I386_UNSUPPORTED;
    }
    TRY(fetch(c,1,&m));reg=(m>>3)&7;TRY(operand(c,m,&rm));
    if(op==0x08||op==0x20){
        TRY(get8(c,(Op){1,reg},&a));TRY(get8(c,rm,&b));v=logic8(c,op==0x08?a|b:a&b);
        return put8(c,rm,v);
    }
    if(op==0x28){
        TRY(get8(c,rm,&a));TRY(get8(c,(Op){1,reg},&b));
        return put8(c,rm,sub8(c,a,b,0));
    }
    if(op==0x3a){TRY(get8(c,(Op){1,reg},&a));TRY(get8(c,rm,&b));(void)sub8(c,a,b,0);return 0;}
    if(op==0x88){TRY(get8(c,(Op){1,reg},&v));return put8(c,rm,v);}
    if(op==0x8a){TRY(get8(c,rm,&v));return put8(c,(Op){1,reg},v);}
    if(op==0xc6){if(reg)return I386_UNSUPPORTED;TRY(fetch(c,1,&v));return put8(c,rm,v);}
    if(op==0xc1||op==0xd1||op==0xd3){
        if(reg!=4 && reg!=5 && reg!=7)return I386_UNSUPPORTED;
        b=op==0xd3?c->cpu.r[1]:1;if(op==0xc1){TRY(fetch(c,1,&b));}TRY(get(c,rm,&a));b&=31;if(!b)return 0;
        v=reg==4?a<<b:a>>b;
        if(reg==7 && (a>>31))v|=UINT32_MAX<<(32-b);
        (void)alu(c,v,v,4);
        U carry=reg==4?(a>>(32-b))&1:(a>>(b-1))&1;c->cpu.eflags|=carry;
        if(b==1 && ((reg==4 && ((v>>31)^carry)) || (reg==5 && (a>>31))))c->cpu.eflags|=OF;
        return put(c,rm,v);
    }
    if(op==0x80||op==0xf6||op==0x84){
        if((op==0x80 && reg!=7 && reg!=1 && reg!=4)||(op==0xf6 && reg!=0))return I386_UNSUPPORTED;
        if(op==0x84){TRY(get8(c,(Op){1,reg},&b));}else{TRY(fetch(c,1,&b));}
        TRY(get8(c,rm,&a));
        if(op==0x80 && reg!=7)return put8(c,rm,logic8(c,reg==1?a|b:a&b));
        v=op==0x80?(a-b)&255:a&b;
        U f=0;
        if(op==0x80){
            if(a<b)f|=CF;
            if((a^b^v)&16)f|=AF;
            if((a^b)&(a^v)&128)f|=OF;
        }
        if(!v)f|=ZF;
        if(v&128)f|=SF;
        U x=v;x^=x>>4;x^=x>>2;x^=x>>1;if(!(x&1))f|=PF;
        c->cpu.eflags=(c->cpu.eflags&~(U)(CF|PF|AF|ZF|SF|OF))|f|2;
        return 0;
    }
    if(op==0x8d){if(rm.reg)return I386_UNSUPPORTED;c->cpu.r[reg]=rm.index;return 0;}
    if(op==0x89)return put(c,rm,c->cpu.r[reg]);
    if(op==0xc7){if(reg)return I386_UNSUPPORTED;TRY(fetch(c,4,&v));return put(c,rm,v);}
    TRY(get(c,rm,&a));
    if(op==0xf7){if(reg==2)return put(c,rm,~a);if(reg==3)return put(c,rm,alu(c,0,a,5));if(reg)return I386_UNSUPPORTED;TRY(fetch(c,4,&b));(void)alu(c,a,b,4);return 0;}
    if(op==0x8b){c->cpu.r[reg]=a;return 0;}
    if(op==0xff){
        if(reg==2){TRY(push(c,c->cpu.eip));c->cpu.eip=a;return 0;}
        if(reg==4){c->cpu.eip=a;return 0;}
        if(reg==6)return push(c,a);
        return I386_UNSUPPORTED;
    }
    if(op==0x85){(void)alu(c,a,c->cpu.r[reg],4);return 0;}
    if(op==0x83||op==0x81){
        g=reg;if(g==2||g==3)return I386_UNSUPPORTED;
        TRY(fetch(c,op==0x83?1:4,&b));if(op==0x83)b=sx8(b);
    }else{
        g=op>>3;b=c->cpu.r[reg];if(op&2){U t=a;a=b;b=t;rm=(Op){1,reg};}
    }
    v=alu(c,a,b,g);return g==7?0:put(c,rm,v);
}
int i386_step_ext(i386_cpu *c,const i386_bus *bus,i386_xstate *x){
    if(!c||!bus||!bus->map) return I386_ARGUMENT;
    Exec next={*c,bus,0,x};int result=run(&next);
    if(result==0)*c=next.cpu;
    return result;
}
int i386_step_mapped(i386_cpu *c,const i386_bus *bus){return i386_step_ext(c,bus,NULL);}
static uint8_t *flat(void *ctx,U a,U n,int access){
    const i386_cpu *c=ctx;(void)access;
    if(a<c->base||n>c->size||a-c->base>c->size-n)return NULL;
    return c->mem+(a-c->base);
}
int i386_step(i386_cpu *c){
    if(!c||!c->mem||!c->size||c->base>UINT32_MAX-(c->size-1))return I386_ARGUMENT;
    i386_bus bus={c,flat,0};
    return i386_step_mapped(c,&bus);
}
