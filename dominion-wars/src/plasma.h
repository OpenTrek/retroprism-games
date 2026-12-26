#pragma once
#include <math.h>
#include <stdint.h>

// Shared by the i386 simulation and the GL 3.3 column lookup texture.
// One 64x64 tile covers twice the full width of the USA 1.01 map.
enum { PlasmaGrid=64, PlasmaCell=32000, PlasmaOrigin=500000 };
typedef struct {float x,z,seed,height;} PlasmaColumn;
typedef struct {float x,y,z;} PlasmaPosition;

static inline float plasmaFract(float x){return x-floorf(x);}
static inline float plasmaHash(float x,float z){
    float a=plasmaFract(x*.1031f),b=plasmaFract(z*.1030f),c=plasmaFract(x*.0973f);
    float d=a*(b+33.33f)+b*(c+33.33f)+c*(a+33.33f);
    return plasmaFract(((a+d)+(b+d))*(c+d));
}
static inline PlasmaColumn plasmaColumn(int i,int j){
    float x=(float)(((unsigned)i+32)%PlasmaGrid)-32;
    float z=(float)(((unsigned)j+32)%PlasmaGrid)-32;
    PlasmaColumn col={.26f+.48f*plasmaHash(x+4.7f,z+4.7f),
                      .26f+.48f*plasmaHash(x-8.1f,z-8.1f),
                      plasmaHash(x+13,z+7),.27f+.12f*plasmaHash(x+1.53f,z+1.53f)};
    return col;
}
static inline float plasmaRamp(float a,float b,float value){
    float u=fminf(1,fmaxf(0,(value-a)/(b-a)));
    return u*u*(3-2*u);
}
// Match the curved centerline and flare in badlands-shader.hpp. Turbulent
// wisps outside the core are cosmetic, independent of view distance.
static inline float plasmaDensity(PlasmaPosition p){
    float x=(p.x-PlasmaOrigin)/PlasmaCell,z=(p.z-PlasmaOrigin)/PlasmaCell;
    if(!(fabsf(x)<32&&fabsf(z)<32&&isfinite(p.y)))return 0;
    PlasmaColumn c=plasmaColumn((int)floorf(x),(int)floorf(z));
    float y=(p.y-PlasmaOrigin)/(PlasmaCell*c.height);
    if(fabsf(y)>=1)return 0;
    float phase=c.seed*31;
    float dx=plasmaFract(x)-c.x-.017f*sinf(y*4+phase)-y*.032f*cosf(phase);
    float dz=plasmaFract(z)-c.z-.017f*cosf(y*5-phase)-y*.032f*sinf(phase);
    float cap=plasmaRamp(.3f+.2f*c.seed,1,fabsf(y));
    float radius=(.031f+.036f*c.seed)*(.78f+1.24f*cap);
    return (1-plasmaRamp(.18f,1,sqrtf(dx*dx+dz*dz)/radius))*(1-plasmaRamp(.85f,1,fabsf(y)));
}
// Integrate the swept path in simulation time. Ignore teleports, loads
// and long gaps, never charging a ship for elapsed menu or wall time.
static inline float plasmaDose(PlasmaPosition a,PlasmaPosition b,uint32_t ticks){
    if(!ticks||ticks>60)return 0;
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float length=sqrtf(x*x+y*y+z*z);
    if(!(length<PlasmaCell))return 0;
    int n=1+(int)(length/200);
    float total=0;
    for(int i=0;i<n;i++){
        float t=(i+.5f)/n;
        PlasmaPosition p={a.x+t*x,a.y+t*y,a.z+t*z};
        total+=plasmaDensity(p);
    }
    return total/n*ticks*(12.f/60.f);
}
