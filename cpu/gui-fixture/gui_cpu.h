/* Bounded direct-thread-independent x64 integer interpreter for the owned editor fixture.
 * Include after checked gui_read, gui_write and allowlisted gui_call declarations. */
#ifndef THROTTLE_GUI_CPU_H
#define THROTTLE_GUI_CPU_H
#include <stdint.h>
typedef struct {void *ctx;uint64_t p,hi;int err;} GuiCursor;
static inline uint64_t gui_fetch(GuiCursor *s,unsigned n){
 if(s->err||s->p>s->hi||n>s->hi-s->p){s->err=1;return 0;}
 uint64_t v=gui_read(s->ctx,s->p,n);s->p+=n;return v;
}
static inline uint64_t gui_mask(unsigned n){return n==8?UINT64_MAX:((UINT64_C(1)<<(n*8))-1);}
static inline void gui_setr(uint64_t *r,unsigned n,uint64_t v){
 uint64_t m=gui_mask(n);*r=(n>=4?0:(*r&~m))|(v&m);
}
static inline int gui_exec(void*ctx,uint64_t rip,uint64_t r[16],uint64_t lo,uint64_t hi){
 int z=0,c=0,sf=0,ov=0;uint64_t sp=r[4],return_sentinel=gui_read(ctx,sp,8);
 for(unsigned steps=0;steps<2000000;steps++){
 if(rip<lo||rip>=hi)return -1;
 GuiCursor q={ctx,rip,hi,0};unsigned op=(unsigned)gui_fetch(&q,1),rex=0,n=4,rep=0;
 if(op==0x66){n=2;op=(unsigned)gui_fetch(&q,1);}
 if(op==0xf3){rep=1;op=(unsigned)gui_fetch(&q,1);}
 if((op&0xf0)==0x40){rex=op;op=(unsigned)gui_fetch(&q,1);if(rex&8)n=8;}
 if(op==0x0f)op=0x100+(unsigned)gui_fetch(&q,1);
 if(q.err)return -1;
 if(rep){if(op!=0xab||r[1]>16384)return -1;while(r[1]){gui_write(ctx,r[7],n,r[0]);r[7]+=n;r[1]--;}rip=q.p;continue;}
 if(op==0x90){rip=q.p;continue;}
 if(op==0xc3)return r[4]==sp&&gui_read(ctx,sp,8)==return_sentinel?0:-1;
 if(op>=0x50&&op<=0x5f){unsigned k=(op&7)+8*(rex&1);if(op<0x58){uint64_t v=r[k];r[4]-=8;gui_write(ctx,r[4],8,v);}else{uint64_t v=gui_read(ctx,r[4],8);r[4]+=8;r[k]=v;}rip=q.p;continue;}
 if((op&0xf8)==0xb8){uint64_t v=gui_fetch(&q,n);if(q.err)return -1;gui_setr(&r[(op&7)+8*(rex&1)],n,v);rip=q.p;continue;}
 if(op==0xeb||op==0xe9||(op>=0x70&&op<=0x7f)||(op>=0x180&&op<=0x18f)){
 int32_t d=(op==0xe9||op>=0x180)?(int32_t)gui_fetch(&q,4):(int8_t)gui_fetch(&q,1);if(q.err)return -1;
 int take=1;if(op!=0xeb&&op!=0xe9){switch(op&15){case 4:take=z;break;case 5:take=!z;break;case 7:take=!c&&!z;break;case 14:take=z||(sf!=ov);break;default:return -1;}}
 rip=q.p+(take?(uint64_t)(int64_t)d:0);continue;}
 unsigned mr=(unsigned)gui_fetch(&q,1),mode=mr>>6,k=(mr&7)+8*(rex&1),f=(mr>>3)&7,g=f+((rex&4)?8:0);
 uint64_t addr=0;int rel=0;
 if(mode!=3){
 if((k&7)==4){unsigned sib=(unsigned)gui_fetch(&q,1),b=(sib&7)+8*(rex&1),i=((sib>>3)&7)+((rex&2)?8:0);
 if(i!=4)addr+=r[i]<<(sib>>6);
 if(mode==0&&(b&7)==5)addr+=(int32_t)gui_fetch(&q,4);else addr+=r[b];
 }else if(mode==0&&(k&7)==5){rel=1;addr=(int32_t)gui_fetch(&q,4);}else addr=r[k];
 if(mode==1)addr+=(int8_t)gui_fetch(&q,1);else if(mode==2)addr+=(int32_t)gui_fetch(&q,4);}
 uint64_t imm=0;
 if(op==0x81||op==0xc7)imm=(uint64_t)(int64_t)(int32_t)gui_fetch(&q,4);
 if(op==0x83||op==0xc1)imm=(uint64_t)(int64_t)(int8_t)gui_fetch(&q,1);
 if(q.err)return -1;if(rel)addr+=q.p;
 #define GUI_GET(W) ((mode==3?r[k]:gui_read(ctx,addr,(W)))&gui_mask(W))
 #define GUI_SET(W,V) do{uint64_t v_=(V);if(mode==3)gui_setr(&r[k],(W),v_);else gui_write(ctx,addr,(W),v_&gui_mask(W));}while(0)
 uint64_t a,b,res,m=gui_mask(n),sign=UINT64_C(1)<<(8*n-1);
 switch(op){
 case 0x8d: if(mode==3)return -1;gui_setr(&r[g],n,addr);break;
 case 0x8b:gui_setr(&r[g],n,GUI_GET(n));break;
 case 0x89:GUI_SET(n,r[g]);break;
 case 0xc7:if(f)return -1;GUI_SET(n,imm);break;
 case 0x63:if(n!=8)return -1;r[g]=(uint64_t)(int64_t)(int32_t)GUI_GET(4);break;
 case 0x144:a=GUI_GET(n);if(z)gui_setr(&r[g],n,a);break;
 case 0x195:if(mode==3&&!rex&&(k&7)>=4)return -1;GUI_SET(1,!z);break;
 case 0x31:case 0x85:a=GUI_GET(n);res=(op==0x31?(a^r[g]):(a&r[g]))&m;if(op==0x31){GUI_SET(n,res);}z=!res;sf=!!(res&sign);ov=c=0;break;
 case 0x81:case 0x83:case 0x39:
 a=GUI_GET(n);b=(op==0x39?r[g]:imm)&m;
 if(op!=0x39&&f==0){res=(a+b)&m;c=res<a;ov=!!((~(a^b)&(a^res))&sign);GUI_SET(n,res);}
 else if(op==0x39||f==5||f==7){res=(a-b)&m;c=a<b;ov=!!(((a^b)&(a^res))&sign);if(op!=0x39&&f==5){GUI_SET(n,res);}}else return -1;
 z=!res;sf=!!(res&sign);break;
 case 0xc1:{unsigned shift=(unsigned)imm&(n==8?63:31);if(f!=4||shift>=n*8)return -1;if(shift){a=GUI_GET(n);res=(a<<shift)&m;c=(a>>(n*8-shift))&1;sf=!!(res&sign);ov=sf^c;z=!res;GUI_SET(n,res);}break;}
 case 0xff:if(f==0){a=GUI_GET(n);res=(a+1)&m;GUI_SET(n,res);z=!res;sf=!!(res&sign);ov=a==sign-1;}
 else if(f==2||f==4){uint64_t dest=GUI_GET(8);if(f==4 && (r[4]!=sp||gui_read(ctx,sp,8)!=return_sentinel))return -1;
 if(f==4)r[4]+=8; /* Normalize tail JMP's caller frame to pre-CALL convention. */
 r[0]=gui_call(ctx,dest,r);if(f==4){r[4]-=8;return 0;}}
 else return -1;break;
 default:return -1;
 }
 #undef GUI_GET
 #undef GUI_SET
 rip=q.p;
 }return -1;
}
#endif
