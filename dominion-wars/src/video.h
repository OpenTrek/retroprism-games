#include "window.h"
extern U table0[],table1[],table2[],table3[],table4[],table5[],table6[];
typedef struct Surf {U *vt,refs,w,h,caps,key,keyed,pf[8],serial,sent; W *pixels; struct Surf *back,*texture;} Surf;
static Surf *front,*target;
static U draw[]={ (U)table0,1 }, d3[]={ (U)table2,1 },device[]={ (U)table3,1 },vp[]={ (U)table4,1 };
static U pf[8]={32,64,0,16,0xf800,0x7e0,31,0};
static U hal[4]={0x84e63de0,0x11cf46aa,0x00006f81,0x6e1520c0};
static U enumDD(U a,U b){((U(WIN*)(U,char*,char*,U))a)(0,"Linux RGB","Display",b);return 0;}
static U createDD(U a,U b,U c){V(b)=(U)draw;return 0;}
static void describe(U *out,Surf *s){
    U size=out[0]==108?108:124;
    memset(out,0,size);
    out[0]=size;out[1]=0x100f;out[2]=s?s->h:600;out[3]=s?s->w:800;
    out[4]=out[3]*2;out[9]=s?(U)s->pixels:0;
    memcpy(out+18,s?s->pf:pf,32);
    out[26]=s?s->caps:0;
}
static Surf *surface(U w,U h,U caps,U*fmt){
    if(!w||!h||w>4096||h>4096){LOG("Dimensiones inválidas %u %u\n",w,h);exit(40);}
    Surf *s=calloc(1,sizeof(Surf));s->vt=table1;s->refs=1;s->w=w;s->h=h;s->caps=caps;
    static U serial; s->serial=++serial;
    memcpy(s->pf,fmt,32);s->pixels=calloc(w*h,2);
    if(trace>1)LOG("Superficie %p %ux%u caps=%x pf=%x\n",s,w,h,caps,fmt[1]);
    return s;
}
static void caps(U *o){
    if(!o)return;
    memset(o,0,252);
    o[0]=252;o[1]=0x7fff;o[2]=2;o[3]=0x1ffff;o[4]=8;o[5]=1;o[6]=1;o[7]=16;o[8]=7;o[9]=2;o[10]=8;
    for(int k=11;k<=25;k+=14){
        o[k]=56;o[k+1]=0x3f;o[k+2]=0x7fff;o[k+3]=255;o[k+4]=o[k+5]=0x1fff;
        o[k+6]=255;o[k+7]=0xfffff;o[k+8]=0x7;o[k+9]=0x3f;o[k+10]=0xff;o[k+11]=0xf;
    }
    o[39]=0x400;o[40]=0x400;o[42]=65535;o[43]=o[44]=1;o[45]=o[46]=2048;
    o[60]=0xffff;o[61]=0x3ffffff;o[62]=0x10001;
}
static void ddcaps(U *o){
    if(!o)return;
    U len=o[0];if(len<128 || len>380)return;
    memset(o+1,0,len-4);o[1]=0x9040e741;o[2]=0x80000;o[7]=0x400;
    o[15]=o[16]=128<<20;
}
static void flushBatch(void);
static void observeBattle(void);
static void present(Surf *s){
    if(!s)return;
    int paced=0;
    if(s->w==800&&s->h==600){
        if(gpu){observeBattle();flushBatch();paced=swapGPU(s->pixels);}
        else display(s->pixels);
        autoSave(0);
    }
    if(trace && frames%60==0)LOG("Cuadro %u %p estado %u\n",frames,s,V(0x4c99f8));
    frames++;
    // The CPU fallback and older renderers still need the host limiter.
    if(paced)return;
    static Q last;
    Q elapsed=usec()-last;
    if(elapsed<16667)usleep(16667-elapsed);
    last=usec();
}
static U state[256];
extern U table7[],table8[];
#include "geometry.h"
#include "combat.h"
#include "raster.h"

U graphics(U method,U *r){
    U self=r[1],a=r[2],b=r[3],c=r[4],d=r[5];
    Surf *s=P(self);
    if(method%100==1)return ++s->refs;
    if(method%100==2){if(s->refs)s->refs--;return s->refs;}
    if(method%100==0){
        switch(V(a)){
        case 0x9c59509a:V(b)=(U)draw;break;
        case 0xbb223240:V(b)=(U)d3;break;
        case 0x93281502:case 0x57805885:case 0x3bba0080:
        case 0x0b2b8630:case 0x93281501:
            if(!s->texture){s->texture=calloc(1,sizeof(Surf));s->texture->vt=table5;s->texture->back=s;}
            V(b)=(U)s->texture;break;
        default:LOG("Interfaz %x\n",V(a));return 0x80004002;
        }
        A(V(b))[1]++;return 0;
    }
    switch(method){
    case 6:{
        U *desc=A(a),flags=desc[1],flags2=desc[26];
        Surf *x=surface(flags&4?desc[3]:800,flags&2?desc[2]:600,flags2,flags&4096?desc+18:pf);
        if(flags2&512){front=x;if(flags2&16)x->back=surface(x->w,x->h,4|0x2000,pf);}
        V(b)=(U)x;break;}
    case 8:{
        U desc[31]={124};describe(desc,NULL);
        ((U(WIN*)(U*,U))d)(desc,c);break;}
    case 11:ddcaps(P(a));ddcaps(P(b));break;
    case 12:describe(P(a),NULL);break;
    case 23:if(b)V(b)=128<<20;if(c)V(c)=120<<20;break;
    case 27:memset(P(a),0,1064);strcpy(S(a),"Linux");strcpy(S(a)+512,"Linux RGB");break;
    case 111:if(s->back){W *p=s->pixels;s->pixels=s->back->pixels;s->back->pixels=p;}present(s);break;
    case 112:V(b)=(U)s->back;return s->back?0:0x887600ff;
    case 114:V(a)=s->caps;break;
    case 121:memcpy(P(a),s->pf,32);break;
    case 122:describe(P(a),s);break;
    case 125:describe(P(b),s);break;
    case 132:s->sent=0;if(s==front)present(s);break;
    case 203:{
        U hw[63],sw[63]={252};caps(hw);
        ((U(WIN*)(U*,char*,char*,U*,U*,U))a)(hal,"Linux RGB","HAL",hw,sw,b);break;}
    case 204:{U *t=calloc(32,4);t[0]=(U)table8;t[1]=1;V(a)=(U)t;break;}
    case 804:memcpy(A(self)+2,P(a),V(a)>120?120:V(a));break;
    case 803:memcpy(P(a),A(self)+2,V(a)>120?120:V(a));break;
    case 205:{Param *m=calloc(1,sizeof(Param));m->vt=table6;m->refs=1;V(a)=(U)m;break;}
    case 206:V(a)=(U)vp;break;
    case 208:target=P(b);V(c)=(U)device;break;
    case 209:{
        VB *v=calloc(1,sizeof(VB));v->vt=table7;v->refs=1;
        memcpy(v->desc,P(a),16);
        if(v->desc[3]>1000000)exit(44);
        v->data=calloc(v->desc[3]+1,48);
        V(b)=(U)v;break;}
    case 703:V(b)=(U)((VB*)s)->data;if(c)V(c)=((VB*)s)->desc[3]*32;break;
    case 706:memcpy(P(a),((VB*)s)->desc,16);break;
    case 210:{U fmt[]={32,0x400,0,16,0,65535,0,0};
        ((U(WIN*)(U*,U))b)(fmt,c);break;}
    case 303:caps(P(a));if(b)V(b)=252;break;
    case 308:{
        U formats[][8]={{32,64,0,16,0x7c00,0x3e0,31,0},{32,64,0,16,0xf800,0x7e0,31,0},{32,65,0,16,0x7c00,0x3e0,31,0x8000},{32,65,0,16,3840,240,15,61440}};
        for(int k=0;k<4;k++)if(!((U(WIN*)(U*,U))a)(formats[k],b))break;
        break;}
    case 310:if(trace&&frames%120==0)LOG("malla %u lineas %u\n",tris,lines);tris=lines=0;break;
    case 314:target=P(a);break;
    case 315:V(a)=(U)target;break;
    case 321:V(b)=state[a&255];break;
    case 322:state[a&255]=b;break;
    case 341:V(a)=1;break;
#include "gfx.inc"
    }
    return 0;
}
