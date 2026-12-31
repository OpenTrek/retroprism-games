#pragma once
#include "catalog.hpp"

// Classical enlargement for the 100x115 captain photographs. Palette noise is
// removed from brightness and color separately, and the result is corrected
// until it averages back to the cleaned photograph. Nothing is generated, so
// no facial feature can appear that the archive does not contain.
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

inline void blur(Plane &p,float sigma){
    const int r=int(3*sigma+.5f);
    std::vector<float> k(r+1);
    float total=0;
    for(int i=0;i<=r;++i){k[i]=std::exp(-float(i*i)/(2*sigma*sigma));total+=i?2*k[i]:k[i];}
    for(auto &v:k)v/=total;
    std::vector<Color> line;
    for(int axis=0;axis<2;++axis){
        const int n=axis?p.h:p.w,rows=axis?p.w:p.h,step=axis?p.w:1;
        line.resize(n+2*r);
        for(int row=0;row<rows;++row){
            Color *data=&p.data[axis?row:row*p.w];
            for(int i=0;i<n+2*r;++i)line[i]=data[std::clamp(i-r,0,n-1)*step];
            for(int i=0;i<n;++i){
                const Color *c=&line[i+r];
                Color sum;
                for(int m=0;m<4;++m)sum[m]=k[0]*c[0][m];
                for(int j=1;j<=r;++j)for(int m=0;m<4;++m)sum[m]+=k[j]*(c[-j][m]+c[j][m]);
                data[i*step]=sum;
            }
        }
    }
}
// The shared 256-color palette leaves blotches, mostly of hue. Clean the
// color over a wide area and the brightness over a small one, both guided by
// a softened copy, so that eyes, wrinkles and outlines keep their contrast.
inline Plane smooth(const Plane &in){
    Plane guide=in,tint=in,out{in.w,in.h,std::vector<Color>(in.data.size())};
    blur(guide,.7f);blur(tint,1.f);
    // exp(-x) for the weights. Anything beyond 8 is negligible.
    static const auto fade=[]{
        std::array<float,1025> t{};
        for(int i=0;i<1024;++i)t[i]=std::exp(-i/128.f);
        return t;
    }();
    auto weight=[&](float x){return fade[size_t(std::min(x*128,1024.f))];};
    // Hue without brightness, and the softened brightness in the last channel.
    Plane hues=in;
    for(size_t i=0;i<in.data.size();++i){
        const float l=luma(in.data[i]),lt=luma(tint.data[i]);
        for(int k=0;k<3;++k){hues.data[i][k]-=l;tint.data[i][k]-=lt;}
        tint.data[i][3]=luma(guide.data[i]);
        guide.data[i][0]=l;
    }
    for(int y=0;y<in.h;++y)for(int x=0;x<in.w;++x){
        const float alpha=in.at(x,y)[3];
        if(!alpha)continue;
        const Color t=tint.at(x,y);
        float light=0,lights=0,colors=0;
        Color hue{};
        for(int v=std::max(0,y-4);v<=std::min(in.h-1,y+4);++v)
            for(int u=std::max(0,x-4);u<=std::min(in.w-1,x+4);++u){
            const size_t at=v*in.w+u;
            // Transparent padding must not bleed into dark hair.
            if(!in.data[at][3])continue;
            const auto &q=tint.data[at],&p=hues.data[at];
            const int i=u-x,j=v-y;
            const float space=float(i*i+j*j),d=(q[3]-t[3])*(q[3]-t[3]);
            if(std::abs(i)<=2&&std::abs(j)<=2){
                const float w=weight(space/(2*1.1f*1.1f)+d/(2*14.f*14.f));
                light+=w*guide.data[at][0];lights+=w;
            }
            const float e=d+(q[0]-t[0])*(q[0]-t[0])+(q[1]-t[1])*(q[1]-t[1])+(q[2]-t[2])*(q[2]-t[2]);
            const float w=weight(space/(2*2.2f*2.2f)+e/(2*4*20.f*20.f));
            for(int k=0;k<3;++k)hue[k]+=w*p[k];
            colors+=w;
        }
        auto &o=out.data[y*in.w+x];
        for(int k=0;k<3;++k)o[k]=std::clamp(light/lights+hue[k]/colors,0.f,alpha);
        o[3]=alpha;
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
    Plane large{out.w,out.h,std::vector<Color>(out.pixels.size())},lowest=large,highest=large;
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
        auto &pixel=large.data[v*out.w+u];
        // Holding the surrounding range removes the halos of the kernel.
        for(int k=0;k<4;++k)pixel[k]=std::clamp(sum[k]/total,low[k],high[k]);
        lowest.data[v*out.w+u]=low;highest.data[v*out.w+u]=high;
    }
    // Return the contrast lost by the kernel: what the enlargement no longer
    // shows when reduced to the size of the photograph is added back.
    for(int pass=0;pass<3;++pass){
        Plane seen=large;
        blur(seen,1.15f);
        Plane lost{im.w,im.h,std::vector<Color>(im.pixels.size())};
        for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)for(int k=0;k<3;++k){
            float mean=0;
            for(int j=0;j<scale;++j)for(int i=0;i<scale;++i)mean+=seen.at(x*scale+i,y*scale+j)[k];
            lost.data[y*im.w+x][k]=clean.at(x,y)[k]-mean/(scale*scale);
        }
        for(int v=0;v<out.h;++v)for(int u=0;u<out.w;++u){
            const float px=(u+.5f)/scale-.5f,py=(v+.5f)/scale-.5f;
            const int x=int(std::floor(px)),y=int(std::floor(py));
            const float f=px-x,g=py-y;
            auto &pixel=large.data[v*out.w+u];
            for(int j=0;j<2;++j)for(int i=0;i<2;++i)for(int k=0;k<3;++k)
                pixel[k]+=.8f*lost.at(x+i,y+j)[k]*(i?f:1-f)*(j?g:1-g);
        }
    }
    // Local contrast, and a fine film grain so that skin does not look painted.
    Plane base=large;
    blur(base,2.2f);
    static const auto film=[]{
        Plane grain{128,128,std::vector<Color>(128*128)};
        uint32_t seed=0x9e3779b9u;
        for(auto &c:grain.data)for(auto &n:c){
            n=-6;
            for(int i=0;i<12;++i){
                seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
                n+=seed/4294967296.f;
            }
        }
        blur(grain,.75f);
        return grain;
    }();
    for(size_t i=0;i<large.data.size();++i){
        const auto &c=large.data[i];
        const float alpha=std::clamp(c[3],0.f,255.f),l=std::clamp(luma(c)/255,0.f,1.f);
        if(!alpha)continue;
        const float detail=.3f*(luma(c)-luma(base.data[i]));
        const float noise=6.5f*film.data[(i/out.w%128)*128+i%out.w%128][i%out.w/128%4]*std::sqrt(4*l*(1-l));
        unsigned value=unsigned(alpha+.5f)<<24;
        // Premultiplied color never exceeds its alpha.
        for(int k=0;k<3;++k){
            // A small margin over the surrounding range sharpens without halos.
            const float tone=std::clamp(c[k]+detail,lowest.data[i][k]-8,highest.data[i][k]+8);
            value|=unsigned(std::clamp(tone+noise,0.f,alpha)+.5f)<<(8*k);
        }
        out.pixels[i]=value;
    }
    return out;
}
}
}
