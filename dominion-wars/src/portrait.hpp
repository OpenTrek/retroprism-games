#pragma once
#include "catalog.hpp"

// Classical enlargement for the 100x115 captain photographs. Every output
// pixel is a weighted mean of nearby source pixels held inside their range,
// so no facial detail can appear that the archive does not contain.
namespace hud {
namespace portrait {
constexpr int scale=3;
using Color=std::array<float,4>;
struct Plane {
    int w,h;
    std::vector<Color> data;
    const Color &at(int x,int y)const{
        return data[std::clamp(y,0,h-1)*w+std::clamp(x,0,w-1)];
    }
};
inline float luma(const Color &c){return .114f*c[0]+.587f*c[1]+.299f*c[2];}

// The shared 8-bit palette leaves bands and speckles a few levels apart.
// Average only neighbours that close, so outlines and wrinkles stay put.
inline Plane smooth(const Plane &in){
    static const auto near=[]{
        std::array<float,512> t{};
        for(size_t i=0;i<t.size();++i)t[i]=std::exp(-float(i)*4/(3*2*11.f*11.f));
        return t;
    }();
    float space[5][5];
    for(int j=0;j<5;++j)for(int i=0;i<5;++i)
        space[j][i]=std::exp(-float((i-2)*(i-2)+(j-2)*(j-2))/(2*1.1f*1.1f));
    Plane out{in.w,in.h,std::vector<Color>(in.data.size())};
    for(int y=0;y<in.h;++y)for(int x=0;x<in.w;++x){
        const Color c=in.at(x,y);
        if(!c[3])continue;
        Color sum{};
        float total=0;
        for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
            const auto &p=in.at(x+i,y+j);
            float d=0;
            for(int k=0;k<3;++k)d+=(p[k]-c[k])*(p[k]-c[k]);
            // Transparent padding must not bleed into dark hair.
            if(!p[3])continue;
            if(d>=2048)continue;
            const float weight=space[j+2][i+2]*near[size_t(d/4)];
            for(int k=0;k<4;++k)sum[k]+=weight*p[k];
            total+=weight;
        }
        for(int k=0;k<4;++k)out.data[y*in.w+x][k]=sum[k]/total;
    }
    return out;
}
// Local gradient directions, blurred so that single pixels do not steer.
inline Plane tensor(const Plane &in){
    Plane raw{in.w,in.h,std::vector<Color>(in.data.size())},out=raw;
    for(int y=0;y<in.h;++y)for(int x=0;x<in.w;++x){
        auto l=[&](int i,int j){return luma(in.at(x+i,y+j));};
        const float dx=(l(1,-1)+2*l(1,0)+l(1,1)-l(-1,-1)-2*l(-1,0)-l(-1,1))/8;
        const float dy=(l(-1,1)+2*l(0,1)+l(1,1)-l(-1,-1)-2*l(0,-1)-l(1,-1))/8;
        raw.data[y*in.w+x]={dx*dx,dx*dy,dy*dy,0};
    }
    constexpr float blur[]={1,4,6,4,1};
    for(int y=0;y<in.h;++y)for(int x=0;x<in.w;++x){
        Color sum{};
        for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i)for(int k=0;k<3;++k)
            sum[k]+=raw.at(x+i,y+j)[k]*blur[i+2]*blur[j+2]/256;
        out.data[y*in.w+x]=sum;
    }
    return out;
}
// Lanczos kernel by squared distance, zero beyond two source pixels.
inline float lanczos(float d2){
    if(d2>=4)return 0;
    if(d2<1e-6f)return 1;
    const float a=float(M_PI)*std::sqrt(d2);
    return 2*std::sin(a)*std::sin(a/2)/(a*a);
}
inline catalog::Image enlarge(const catalog::Image &im){
    catalog::require(im.w>0&&im.h>0&&im.w<=256&&im.h<=256&&im.pixels.size()==size_t(im.w*im.h));
    static const auto table=[]{
        std::array<float,1025> t{};
        for(size_t i=0;i<t.size();++i)t[i]=lanczos(i/256.f);
        return t;
    }();
    Plane source{im.w,im.h,{}};
    source.data.reserve(im.pixels.size());
    for(auto c:im.pixels)source.data.push_back(
        {float(c&255),float((c>>8)&255),float((c>>16)&255),float(c>>24)});
    const auto clean=smooth(source),edges=tensor(clean);
    catalog::Image out{im.w*scale,im.h*scale,std::vector<uint32_t>(im.pixels.size()*scale*scale)};
    for(int v=0;v<out.h;++v)for(int u=0;u<out.w;++u){
        const float px=(u+.5f)/scale-.5f,py=(v+.5f)/scale-.5f;
        const int x=int(std::floor(px)),y=int(std::floor(py));
        const float f=px-x,g=py-y;
        Color low=clean.at(x,y),high=low;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i)for(int k=0;k<4;++k){
            const float value=clean.at(x+i,y+j)[k];
            low[k]=std::min(low[k],value);high[k]=std::max(high[k],value);
        }
        if(!high[3])continue; // Empty backdrop.
        Color t{};
        for(int j=0;j<2;++j)for(int i=0;i<2;++i)for(int k=0;k<3;++k)
            t[k]+=edges.at(x+i,y+j)[k]*(i?f:1-f)*(j?g:1-g);
        // Stretch the kernel along an outline and tighten it across.
        const float spread=std::sqrt((t[0]-t[2])*(t[0]-t[2])+4*t[1]*t[1]);
        const float major=(t[0]+t[2]+spread)/2;
        const float coherence=spread/(t[0]+t[2]+6);
        // Unit eigenvector of the gradient, by the half angle identities.
        const float cosine=spread>0?(t[0]-t[2])/spread:1;
        const float nx=std::sqrt(std::max(0.f,(1+cosine)/2));
        const float ny=std::copysign(std::sqrt(std::max(0.f,(1-cosine)/2)),t[1]);
        const float strength=coherence*std::min(1.f,major/40);
        const float across=1+.12f*strength,along=1-.36f*strength;
        Color sum{};
        float total=0;
        for(int j=-2;j<=3;++j)for(int i=-2;i<=3;++i){
            const auto &p=clean.at(x+i,y+j);
            const float dx=i-f,dy=j-g;
            const float a=(dx*nx+dy*ny)*across,b=(dy*nx-dx*ny)*along;
            const float d2=a*a+b*b;
            if(d2<4){
                const float weight=table[size_t(d2*256)];
                for(int k=0;k<4;++k)sum[k]+=weight*p[k];
                total+=weight;
            }
        }
        unsigned pixel=0;
        // Holding the surrounding range removes the halos of the kernel.
        for(int k=0;k<4;++k)
            pixel|=unsigned(std::clamp(sum[k]/total,low[k],high[k])+.5f)<<(8*k);
        // Premultiplied color never exceeds its alpha.
        const unsigned alpha=pixel>>24;
        for(int k=0;k<24;k+=8)if(((pixel>>k)&255)>alpha)pixel=(pixel&~(255u<<k))|(alpha<<k);
        out.pixels[v*out.w+u]=pixel;
    }
    return out;
}
}
}
