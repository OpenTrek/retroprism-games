// Emulate the fixed-function geometry operations used by QUANTUM.
// Matrices use row-major order. Game coordinates can reach about 500,000.
typedef struct {float x,y,z,q; U color,spec;float u,v;} TL;
typedef struct {float x,y,z,w;} Clip;
typedef struct {U size,x,y,w,h;float left,top,width,height,z0,z1;} Viewport;
typedef struct {float m[4][4];} Matrix;
typedef struct {U *vt,refs,desc[4];B *data;U ship;}VB;
typedef struct {U *vt,refs;U desc[24];} Param;
static Viewport view={44,0,0,800,600,-1,1,2,2,0,1};
static Matrix transform[4],combined;
static int dirty=1;
static Param *lights[16],*material;
static U ambient=0x303030;
static Matrix multiply(Matrix a, Matrix b){
    Matrix result;
    for(int i=0;i<4;i++)for(int j=0;j<4;j++){
        double sum=0;
        for(int k=0;k<4;k++)sum+=(double)a.m[i][k]*b.m[k][j];
        result.m[i][j]=sum;
    }
    return result;
}
static Clip project(const float *xyz){
    if(dirty){
        combined=multiply(multiply(transform[1],transform[2]),transform[3]);
        dirty=0;
    }
    float p[4];
    for(int i=0;i<4;i++)p[i]=xyz[0]*combined.m[0][i]+xyz[1]*combined.m[1][i]+xyz[2]*combined.m[2][i]+combined.m[3][i];
    // Extend the horizontal field of view from 4:3 to 16:9.
    if(gpuScene() && view.w==800 && view.h==446)p[0]*=.75f;
    return (Clip){p[0],p[1],p[2],p[3]};
}
static TL screenVertex(Clip p){
    float q=fabsf(p.w)<1e-9f?1e8f:1.f/p.w;
    float x=view.x+(p.x*q-view.left)*view.w/view.width;
    float y=view.y+(view.top-p.y*q)*view.h/view.height;
    return (TL){x,y,view.z0+p.z*q*(view.z1-view.z0),q,0xffffffff,0,0,0};
}
static U clipFlags(Clip p){
    return (p.x<view.left*p.w) | ((p.x>(view.left+view.width)*p.w)<<1)
       | ((p.y>view.top*p.w)<<2) | ((p.y<(view.top-view.height)*p.w)<<3)
       | ((p.z<0)<<4) | ((p.z>p.w)<<5);
}
static void projectBounds(U count,U *t,U flags,U *offscreen){
    U all=63,any=0;int bounds[4]={999999,999999,-999999,-999999};
    for(U i=0;i<count;i++){
        float *in=P(t[1]+i*t[2]);
        Clip p=project(in);
        TL o=screenVertex(p);
        U f=clipFlags(p);all&=f;any|=f;
        if(t[3])memcpy(P(t[3]+i*t[4]),&o,16);
        if(t[5]){
            U *h=A(t[5])+4*i;h[0]=f;
            memcpy(h+1,&p,12);
        }
        if(fabsf(o.x)<1e7f && fabsf(o.y)<1e7f){
            if(o.x<bounds[0])bounds[0]=(int)o.x;
            if(o.y<bounds[1])bounds[1]=(int)o.y;
            if(o.x>bounds[2])bounds[2]=(int)o.x;
            if(o.y>bounds[3])bounds[3]=(int)o.y;
        }
    }
    t[7]=all;t[8]=any;
    memcpy(t+9,bounds,16);
    if(offscreen)*offscreen=flags==1?all:0;
}
static inline int clampi(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static U shade(float *v){
    float n[3],rgb[3];
    float *m=material?(float*)material->desc:NULL;
    for(int i=0;i<3;i++){
        n[i]=v[3]*transform[1].m[0][i]+v[4]*transform[1].m[1][i]+v[5]*transform[1].m[2][i];
        rgb[i]=((ambient>>(16-i*8))&255)/255.f*(m?m[5+i]:1)+(m?m[13+i]:0);
    }
    float inv=1.f/sqrtf(1e-18f+n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
    for(int j=0;j<16;j++)if(lights[j]){
        float *l=(float*)lights[j]->desc;
        float dot=-(n[0]*l[9]+n[1]*l[10]+n[2]*l[11])*inv;
        if(lights[j]->desc[1]==4)dot=1;
        if(dot>0)for(int k=0;k<3;k++)rgb[k]+=dot*l[k+2]*(m?m[k+1]:1);
    }
    U col=0xff000000;
    for(int i=0;i<3;i++)col|=clampi((int)(rgb[i]*255),0,255)<<(16-8*i);
    return col;
}
static TL vertex(const void *data,U fmt){
    if(fmt==0x1c4)return *(const TL*)data;
    float *v=(float*)data;
    TL o=screenVertex(project(v));
    if(fmt&16)o.color=shade(v);
    else if(fmt&64)o.color=A(data)[4];
    o.u=v[6];o.v=v[7];return o;
}
// Snapshot the main view before the simulation changes cameras for the HUD
// portrait. Keep the unmodified projection so the renderer can reconstruct
// the world ray and apply the same widescreen correction as project().
static void sendWorldCamera(void){
    static U sent;
    if(!gpuScene()||view.w!=800||view.h!=446||sent==frames+1)return;
    if(!(transform[3].m[0][0]>0&&transform[3].m[1][1]>0&&transform[3].m[2][3]==1))return;
    WorldCamera camera;
    memcpy(camera.view,transform[2].m,sizeof camera.view);
    memcpy(camera.projection,transform[3].m,sizeof camera.projection);
    flushBatch();
    sendPacket((Packet){.op=WORLD_CAMERA});
    fwrite(&camera,sizeof camera,1,gpu);
    sent=frames+1;
}
static void processVB(VB *dst,U first,U n,VB *src,U start){
    if(first>dst->desc[3]||start>src->desc[3]||n>dst->desc[3]-first||n>src->desc[3]-start)return;
    sendWorldCamera();
    for(U i=0;i<n;i++)
        ((TL*)dst->data)[first+i]=vertex(src->data+32*(start+i),src->desc[2]);
}
