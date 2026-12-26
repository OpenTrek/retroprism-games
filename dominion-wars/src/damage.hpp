#pragma once
#include "catalog.hpp"
#include <array>

namespace damage {
enum Effect : unsigned { Scorch=1, Structure=2, Heat=4, Sparks=8 };
constexpr unsigned all=Scorch|Structure|Heat|Sparks;
constexpr const char *labels[]={"Quemaduras","Metal expuesto","Incandescencia","Chispas"};
constexpr const char *stages[]={"Intacto","Leve","Grave","Crítico"};

// Compare matching UV atlases, never slots. The order of the draw calls
// and even the number of textures can change when a section breaks off.
inline const catalog::Image *reference(const catalog::Model &source,std::string name){
    if(name.size()<5||name.compare(0,3,"vts")||name[3]=='0')return nullptr;
    name[3]='0';
    for(size_t i=0;i<source.names.size();++i)
        if(source.names[i]==name)return &source.images[i];
    return nullptr;
}

// R = scar coverage, G = hot seams, B = exposed frame. Filtering this
// field after classification preserves subpixel glowing lines at a distance.
inline catalog::Image mask(const catalog::Image &base,const catalog::Image &variant){
    if(base.w!=variant.w||base.h!=variant.h)return {};
    catalog::Image out{base.w,base.h,{}};
    out.pixels.reserve(base.pixels.size());
    for(size_t i=0;i<base.pixels.size();++i){
        unsigned a=base.pixels[i],b=variant.pixels[i];
        int r=b&255,g=b>>8&255,blue=b>>16&255;
        int dr=r-int(a&255),dg=g-int(a>>8&255),db=blue-int(a>>16&255);
        int delta=std::max({abs(dr),abs(dg),abs(db)});
        int cut=std::clamp(4*(delta-20),0,255);
        int hot=std::clamp(3*(r-std::max(g,blue)-18),0,255)*cut/255;
        int rib=std::clamp((dr+2*dg+db)/2+35,0,255)*cut/255;
        out.pixels.push_back(0xff000000u|(rib<<16)|(hot<<8)|cut);
    }
    return out;
}

struct Vent {
    float score=0;
    float x=0,y=0,z=0,nx=0,ny=0,nz=0;
};
// Pick a single hot spot on the actual surface per damaged section.
// Sample interior points so split UV islands cannot place sparks in space.
inline void locate(Vent &vent,const catalog::Part &part,const catalog::Image &field){
    if(!field.w)return;
    for(size_t i=0;i<part.triangles.size();i+=3){
        auto &a=part.triangles[i],&b=part.triangles[i+1],&c=part.triangles[i+2];
        for(int j=0;j<8;++j)for(int k=0;k<8-j;++k){
            float u=(j+.33f)/8,v=(k+.33f)/8;
            auto mix=[&](float x,float y,float z){return x+(y-x)*u+(z-x)*v;};
            auto pixel=[](float t,int n){return std::min(n-1,int((t-std::floor(t))*n));};
            int x=pixel(mix(a.u,b.u,c.u),field.w),y=pixel(mix(a.v,b.v,c.v),field.h);
            auto texel=field.pixels[y*field.w+x];
            float nx=mix(a.nx,b.nx,c.nx),ny=mix(a.ny,b.ny,c.ny),nz=mix(a.nz,b.nz,c.nz);
            float len=std::sqrt(nx*nx+ny*ny+nz*nz);
            if(len<.01f)continue;
            float score=((texel>>8&255)+.12f*(texel>>16&255))*(1+.55f*nz/len);
            if(score>vent.score)
                vent={score,mix(a.x,b.x,c.x),mix(a.y,b.y,c.y),mix(a.z,b.z,c.z),nx/len,ny/len,nz/len};
        }
    }
}
}
