// Salida RGB565, como la superficie original del juego.
static float depth[800*600];
static Surf *tex;
static U stageState[32];
static U tris,lines;
#include "stream.h"
static inline W pack565(unsigned r,unsigned g,unsigned b){
    return ((r&248)<<8)|((g&252)<<3)|(b>>3);
}
static inline W rgb565(U rgb){return pack565(rgb>>16,rgb>>8,rgb&255);}
static void clearArea(int *r,U flags,U rgb,float z){
    int l=clampi(r[0],0,800),right=clampi(r[2],0,800);
    int top=clampi(r[1],0,600),bottom=clampi(r[3],0,600);
    W color=rgb565(rgb);
    if(!target || target->w!=800 || target->h!=600 || right<=l || bottom<=top)return;
    if(gpuScene()){
        flushBatch();
        sendPacket((Packet){CLEAR,rgb,flags,0,l,top,right-l,bottom-top,z});
        return;
    }
    for(int y=top;y<bottom;y++){
        int k=y*800+l;
        if(flags&1)for(int x=l;x<right;x++)target->pixels[k+x-l]=color;
        if(flags&2)for(int x=l;x<right;x++)depth[k+x-l]=z;
    }
}
static U bitcopy(Surf *dst,int dx,int dy,int w,int h,Surf *src,int sx,int sy){
    if(!src||!dst||!src->pixels||!dst->pixels||sx<0||sy<0||dy<0||dx<0)return 0;
    dst->sent=0;
    if(dx+w>(int)dst->w)w=dst->w-dx;
    if(sx+w>(int)src->w)w=src->w-sx;
    if(dy+h>(int)dst->h)h=dst->h-dy;
    if(sy+h>(int)src->h)h=src->h-sy;
    if(w<1||h<1)return 0;
    for(int y=0;y<h;y++){
        W *out=dst->pixels+(dy+y)*dst->w+dx,*in=src->pixels+(sy+y)*src->w+sx;
        if(dst->pf[5]==src->pf[5])memmove(out,in,2*w);
        else for(int x=0;x<w;x++){
            W p=in[x];
            out[x]=src->pf[5]==0x7e0?((p&0xffc0)>>1)|(p&31):((p&0x7fe0)<<1)|(p&31);
        }
    }
    return 1;
}
static inline int texel(float uv,int n,int addr){
    int t=(int)(uv*n);
    return addr==3?clampi(t,0,n-1):t&(n-1);
}
static inline int chan(int p,int bit){return (p>>bit)&255;}
static inline W add565(W a,W b){
    U r=(a>>11)+(b>>11),g=((a>>5)&63)+((b>>5)&63),bl=(a&31)+(b&31);
    return ((r>31?31:r)<<11)|((g>63?63:g)<<5)|(bl>31?31:bl);
}
static inline void pix(int k,float z,float u,float v,U color){
    if(state[7] && (z<0 || z>1.00001f || z>depth[k]+1e-6f))return;
    W p;
    if(tex){
        int x=texel(u,tex->w,stageState[13]),y=texel(v,tex->h,stageState[14]);
        p=tex->pixels[y*tex->w+x];
        // La interfaz táctica compone marcadores y marcos con el índice transparente.
        if((state[41] || (!state[7] && tex->keyed)) && p==tex->key)return;
        if(tex->pf[5]==0x3e0)p=((p&0x7fe0)<<1)|(p&31);
        if((color&0xffffff)!=0xffffff){
            unsigned red=((p>>11)*chan(color,16)+128)>>8;
            unsigned green=(((p>>5)&63)*chan(color,8)+128)>>8;
            unsigned blue=((p&31)*chan(color,0)+128)>>8;
            p=(red<<11)|(green<<5)|blue;
        }
    }else p=rgb565(color);
    W *out=target->pixels+k;
    if(state[27] && state[20]==2){
        if(state[19]==5 && (color>>24)!=255){
            U alpha=color>>24;
            p=(((p>>11)*alpha/255)<<11)|((((p>>5)&63)*alpha/255)<<5)|((p&31)*alpha/255);
        }
        p=add565(*out,p);
    }
    *out=p;
    if(state[7]&&state[14])depth[k]=z;
}
static inline float low(float a,float b){return a<b?a:b;}
static inline float high(float a,float b){return a>b?a:b;}
static inline U mixColor(U a,U b,U c,float u,float v){
    U result=0;
    for(int shift=0;shift<=24;shift+=8){
        int val=chan(a,shift);
        int k=(int)(val+u*(chan(b,shift)-val)+v*(chan(c,shift)-val));
        result|=(U)clampi(k,0,255)<<shift;
    }
    return result;
}
static void triangle(TL a,TL b,TL c){
    float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
    float det=bx*cy-by*cx;
    if(!isfinite(det)||fabsf(det)<0.00001f)return;
    if((state[22]==3&&det<0)||(state[22]==2&&det>0))return;
    int left=(int)high(view.x,low(a.x,low(b.x,c.x)));
    int top=(int)high(view.y,low(a.y,low(b.y,c.y)));
    int right=(int)low(view.x+view.w-1,high(a.x,high(b.x,c.x)));
    int bottom=(int)low(view.y+view.h-1,high(a.y,high(b.y,c.y)));
    if(left>right||top>bottom||left<0||top<0||right>799||bottom>599)return;
    float du=cy/det,dv=-by/det,uy=-cx/det,vy=bx/det;
    int constant=a.color==b.color&&a.color==c.color;
    int persp=tex && (a.q!=b.q || b.q!=c.q);
    if(persp){a.u*=a.q;a.v*=a.q;b.u*=b.q;b.v*=b.q;c.u*=c.q;c.v*=c.q;}
    tris++;
    for(int y=top;y<=bottom;y++){
        float u=(left-a.x)*du+(y-a.y)*uy,v=(left-a.x)*dv+(y-a.y)*vy;
        for(int x=left;x<=right;x++,u+=du,v+=dv){
            if(u<-.00001f || v<-.00001f || u+v>1.00001f)continue;
            float w=1-u-v;
            float z=a.z*w+b.z*u+c.z*v;
            float s=a.u*w+b.u*u+c.u*v,t=a.v*w+b.v*u+c.v*v;
            if(persp){float q=1.f/(a.q*w+b.q*u+c.q*v);s*=q;t*=q;}
            pix(y*800+x,z,s,t,constant?a.color:mixColor(a.color,b.color,c.color,u,v));
        }
    }
}
// Recorte en coordenadas homogéneas. Los VB ya transformados guardan 1/w.
// Intersectar en z=0 antes de dividir evita agujeros al atravesar la cámara.
static void clippedTriangle(TL a,TL b,TL c){
    if(a.q>0 && b.q>0 && c.q>0){
        triangle(a,b,c);
        return;
    }
    if(!a.q || !b.q || !c.q)return;
    TL in[3]={a,b,c},out[4];
    int n=0;
    for(int i=0;i<3;i++){
        TL p=in[i],r=in[(i+1)%3];
        float wp=1/p.q,wr=1/r.q;
        float zp=p.z*wp,zr=r.z*wr;
        if(zp>=0)out[n++]=p;
        if((zp>=0)==(zr>=0))continue;
        float f=zp/(zp-zr),g=1-f;
        float w=wp*g+wr*f;
        if(!(w>0))return;
        out[n++]=(TL){(p.x*wp*g+r.x*wr*f)/w,(p.y*wp*g+r.y*wr*f)/w,0,1/w,
                      mixColor(p.color,r.color,0,f,0),0,p.u*g+r.u*f,p.v*g+r.v*f};
    }
    for(int j=1;j+1<n;j++)
        if(out[0].q>0&&out[j].q>0&&out[j+1].q>0)triangle(out[0],out[j],out[j+1]);
}
static void line(TL a,TL b){
    float dx=b.x-a.x,dy=b.y-a.y,dist=high(fabsf(dx),fabsf(dy));
    if(!(dist<=8192))return;
    int n=(int)dist+1;
    lines++;
    for(int i=0;i<n;i++){
        float f=(float)i/n;
        int x=(int)(a.x+dx*f+.5f),y=(int)(a.y+dy*f+.5f);
        if((U)x-view.x<view.w&&(U)y-view.y<view.h)
            pix(y*800+x,a.z+(b.z-a.z)*f,0,0,a.color);
    }
}
static void drawList(U kind,U fmt,B *ptr,U count,W *indices,U size){
    if(!target||target->w!=800||target->h!=600||!ptr||count>1000000||size>1000000)return;
    if(kind<2||kind>6)return;
    U nv=kind<=3?2:3;
    U step=(kind==2||kind==4)?nv:1;
    for(U j=0;j+nv<=size;j+=step){
        TL v[3];U k;
        for(k=0;k<nv;k++){
            U pos=kind==6&&!k?0:j+k;
            U idx=indices?indices[pos]:pos;
            if(idx>=count)break;
            v[k]=vertex(ptr+32*idx,fmt);
        }
        if(k!=nv)continue;
        if(gpuScene()){
            if(kind==5&&(j&1)){TL swap=v[1];v[1]=v[0];v[0]=swap;}
            submit(v,nv);
        }else if(nv==2)line(v[0],v[1]);
        else if(kind==5 && (j&1))clippedTriangle(v[1],v[0],v[2]);
        else clippedTriangle(v[0],v[1],v[2]);
    }
}
