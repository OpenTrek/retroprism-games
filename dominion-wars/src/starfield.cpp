#include "chart.hpp"
#include "motion.hpp"
#include <array>
#include <cmath>

namespace hud::chart {
namespace {
constexpr int w=800,h=600;
constexpr double scale=1.8;
struct Rect {int x,y,width,height;};
// Buttons, faction strips and the pointer belong to the game. Compare all
// other pixels, including black sky, before enabling the static plate.
constexpr Rect windows[]={
    {230,48,366,32},{230,94,366,32},{146,140,180,32},{472,140,180,32},
    {132,187,95,22},{516,439,153,22},{153,456,101,22},{195,523,82,21},{40,558,140,32}
};
bool window(int x,int y){
    for(auto r:windows)if(x>=r.x&&x<r.x+r.width&&y>=r.y&&y<r.y+r.height)return true;
    return false;
}
struct Light {
    float r=0,g=0,b=0;
    Light operator+(Light c)const{return {r+c.r,g+c.g,b+c.b};}
    Light operator-(Light c)const{return {r-c.r,g-c.g,b-c.b};}
    Light operator*(float a)const{return {r*a,g*a,b*a};}
    float value()const{return (r+2*g+b)*.25f;}
    unsigned pixel()const{
        auto channel=[](float x){return unsigned(std::clamp(x+.5f,0.f,255.f));};
        return 0xff000000u|(channel(r)<<16)|(channel(g)<<8)|channel(b);
    }
};
using Field=std::vector<Light>;
Light unpack(uint16_t c){
    return {(c>>11)*(255.f/31),((c>>5)&63)*(255.f/63),(c&31)*(255.f/31)};
}
Light mix(Light a,Light b,float t){return a+(b-a)*t;}
int index(int x,int y){return std::clamp(y,0,h-1)*w+std::clamp(x,0,w-1);}
bool badge(int x,int y){
    return (x<121&&x>=24&&y>29&&y<118)||(x>66&&x<126&&y>=180&&y<221)||
           (x>=106&&x<=137&&y>=443&&y<493)||(x>=141&&x<181&&y>=515&&y<554)||
           (x>=675&&x<713&&y>=420&&y<469);
}
// Replace old ink only within the traced footprint. Look in both directions
// across each line, so its own color never becomes a duplicate edge.
Field separate(const std::vector<uint16_t> &src,const catalog::Image &art,std::vector<uint8_t> &mask){
    Field base(w*h);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int i=y*w+x;
        base[i]=unpack(src[i]);
        unsigned peak=0;
        for(int v=y*9/5;v<((y+1)*9+4)/5;++v)for(int u=x*9/5;u<((x+1)*9+4)/5;++u)
            peak=std::max(peak,art.pixels[v*art.w+u]>>24);
        mask[i]=peak>18;
        // The original dashes start at a different phase on the guest grid.
        if(y>272&&y<463&&std::abs(x-162.9-(y-270)*.82)<1.5&&
           base[i].b-base[i].g>12&&base[i].value()<100)mask[i]=1;
    }
    Field clean=base;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int k=y*w+x;
        if(!mask[k])continue;
        bool solid=badge(x,y);
        // Keep the original light of stars passing through the graticule.
        if(!solid&&base[k].value()>210)continue;
        Light sum{};
        float weight=0;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            if(!dx&&!dy)continue;
            for(int d=1;d<=(solid?12:6);++d){
                int i=index(x+dx*d,y+dy*d);
                if(mask[i])continue;
                float f=1.f/((dx*dx+dy*dy)*d*d);
                sum=sum+base[i]*f;weight+=f;
                break;
            }
        }
        if(weight){
            auto estimate=sum*(1/weight);
            if(!solid&&base[k].value()>estimate.value()+65&&base[k].b>base[k].r+12)continue;
            clean[k]=estimate;
        }
    }
    return clean;
}
// Separate local maxima from the diffuse component. Estimate the centroid
// and widths from the original samples, including the asymmetric flares.
// Nothing is seeded procedurally and no clock is involved.
struct Star {double x,y,sx,sy;Light color;};
std::vector<Star> stars(Field &sky,const std::vector<uint8_t> &mask){
    std::vector<Star> points;
    const Field original=sky;
    for(int y=2;y<h-2;++y)for(int x=2;x<w-2;++x){
        int k=y*w+x;
        float v=original[k].value();
        if(v<29||mask[k]||badge(x,y)||window(x,y)||std::hypot(x-435,y-325)<35)continue;
        bool peak=true;
        for(int d:{-w-1,-w,-w+1,-1,1,w-1,w,w+1}){
            float other=original[k+d].value();
            if(other>v||(d<0&&other==v))peak=false;
        }
        if(!peak)continue;
        Light floor{};
        for(int d:{-2*w-1,-2*w+1,2*w-1,2*w+1,-w-2,w-2,-w+2,w+2})floor=floor+original[k+d]*.125f;
        Light color=original[k]-floor;
        float contrast=color.value();
        if(contrast<24||contrast<.22f*v)continue;
        double sum=0,dx=0,dy=0,xx=0,yy=0;
        for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a){
            double m=std::max(0.f,original[k+b*w+a].value()-floor.value()-.08f*contrast);
            sum+=m;dx+=m*a;dy+=m*b;xx+=m*a*a;yy+=m*b*b;
        }
        dx/=sum;dy/=sum;
        double sx=std::sqrt(.105+xx/sum-dx*dx),sy=std::sqrt(.105+yy/sum-dy*dy);
        points.push_back({x+.5+dx,y+.5+dy,sx,sy,color});
        for(int b=-2;b<=2;++b)for(int a=-2;a<=2;++a){
            int j=k+b*w+a;
            double u=(a-dx)/sx,t=(b-dy)/sy;
            float amount=std::min(float(std::exp(-.5*(u*u+t*t))),
                                  std::max(0.f,(sky[j]-floor).value()/contrast));
            sky[j]=sky[j]-color*amount;
        }
    }
    return points;
}
Light cubic(Light a,Light b,Light c,Light d,float t){
    return b+((c-a)+((a*2-b*5+c*4-d)+(b*3-a-c*3+d)*t)*t)*(.5f*t);
}
// Reduce palette steps on smooth gradients without blurring the edges
// of the dust lanes. Reconstruct each channel on the final pixel grid.
Field nebula(const Field &sky){
    Field field(w*h);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        auto center=sky[y*w+x];
        Light sum{};
        float n=0;
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
            auto p=sky[index(x+i,y+j)];
            float delta=(p-center).value();
            float weight=1.f/(1.f+.02f*delta*delta);
            sum=sum+p*weight;n+=weight;
        }
        auto mean=sum*(1.f/n);
        field[y*w+x]=mix(center,mean,n>6?.53f:-.24f);
    }
    return field;
}
// Sample the actual galactic core in annuli, then blend into the original
// asymmetric clouds. This removes the 8-bit palette rings at the center.
std::array<Light,48> profile(const Field &sky){
    std::array<Light,48> rings{};
    int counts[48]={};
    for(int y=277;y<373;++y)for(int x=387;x<484;++x){
        int r=int(std::hypot(x+.5-435.5,y+.5-325));
        if(r>=48)continue;
        rings[r]=rings[r]+sky[y*w+x];++counts[r];
    }
    for(int i=0;i<48;++i)rings[i]=rings[i]*(1.f/std::max(1,counts[i]));
    return rings;
}
}
bool matches(const std::vector<uint16_t> &source,const std::vector<uint16_t> &frame,
             const PointerMask &pointer){
    if(source.size()!=w*h||frame.size()!=source.size())return false;
    // Only the changing parts need a coordinate test.
    for(int i=0;i<w*h;++i)if(source[i]!=frame[i]&&!window(i%w,i/w)&&!pointer.covers(i%w,i/w))return false;
    return true;
}
catalog::Image background(const std::vector<uint16_t> &src){
    catalog::require(src.size()==w*h);
    auto out=decorations();
    std::vector<uint8_t> mask(w*h);
    auto sky=separate(src,out,mask);
    auto points=stars(sky,mask);
    auto clouds=nebula(sky);
    auto core=profile(clouds);
    Field pixels(out.w*out.h);
    for(int v=0;v<out.h;++v){
        double y=(v+.5)/scale-.5;
        int iy=int(std::floor(y));
        for(int u=0;u<out.w;++u){
            double x=(u+.5)/scale-.5;
            int ix=int(std::floor(x));
            auto row=[&](int j){
                return cubic(clouds[index(ix-1,j)],clouds[index(ix,j)],clouds[index(ix+1,j)],
                             clouds[index(ix+2,j)],x-ix);
            };
            Light c=cubic(row(iy-1),row(iy),row(iy+1),row(iy+2),y-iy);
            if(std::abs(x-435)<45&&std::abs(y-324.5)<45){
                double r=std::hypot(x-435,y-324.5);
                if(r<44){
                    int t=int(r);
                    auto radial=(core[t]+core[t+1]+core[t+2])*float(1./3);
                    auto previous=(core[std::max(0,t-1)]+core[t]+core[t+1])*float(1./3);
                    c=mix(c,mix(previous,radial,r-t),std::min(1.,(44-r)/21.));
                }
            }
            pixels[v*out.w+u]=c;
        }
    }
    for(auto &p:points){
        int x=int(p.x*scale),y=int(p.y*scale);
        for(int v=std::max(0,y-6);v<=std::min(out.h-1,y+6);++v)
            for(int u=std::max(0,x-6);u<=std::min(out.w-1,x+6);++u){
                double dx=((u+.5)/scale-p.x)/p.sx,dy=((v+.5)/scale-p.y)/p.sy;
                float level=std::exp(-.5*(dx*dx+dy*dy));
                auto &c=pixels[v*out.w+u];
                c=c+p.color*level;
            }
    }
    for(int v=0;v<out.h;++v)for(int u=0;u<out.w;++u){
        int k=v*out.w+u;
        auto &p=out.pixels[k];
        if(window((u*5+2)/9,(v*5+2)/9)){p=0;continue;}
        Light drawing{float((p>>16)&255),float((p>>8)&255),float(p&255)};
        float alpha=(p>>24)/255.f;
        Light result=drawing+pixels[k]*(1.f-alpha);
        // The printed grid is luminous. A guide crossing a stellar flare
        // must not cut a dark notch through its bright center.
        if(alpha>0&&alpha<.59f&&!badge((u*5+2)/9,(v*5+2)/9)){
            float light=std::clamp((pixels[k].value()-76)/150,0.f,1.f);
            result=mix(result,pixels[k],light);
        }
        p=result.pixel();
    }
    return out;
}
}
