#pragma once
#include "orbit.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace planet {
using retro::gl::Point;
using retro::gl::Planet;
struct Vec {
    float x,y,z;
    Vec unit()const{
        float f=1/std::sqrt(std::max(1e-12f,x*x+y*y+z*z));
        return {x*f,y*f,z*f};
    }
    Vec operator+(Vec v)const{return {x+v.x,y+v.y,z+v.z};}
    unsigned pack()const{
        auto encode=[](float x){return unsigned(std::clamp(128.f+x*127.f,1.f,255.f));};
        return encode(x)|(encode(y)<<8)|(encode(z)<<16);
    }
};

// Recover the sphere in homogeneous space from a complete pretransformed
// draw. This keeps the original texture seams, orientation and camera depth.
struct Sphere {
    float cx,cy;
    Vec center{},radius{};
    bool fit(const Point *p,size_t count){
        Vec lo{1e20f,1e20f,1e20f},hi{-1e20f,-1e20f,-1e20f};
        for(size_t i=0;i<count;i++){
            if(!(p[i].q>0))return false;
            auto v=position(p[i]);
            if(!std::isfinite(v.x+v.y+v.z))return false;
            lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
            hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
        }
        center={(hi.x+lo.x)/2,(hi.y+lo.y)/2,(hi.z+lo.z)/2};
        radius={(hi.x-lo.x)/2,(hi.y-lo.y)/2,(hi.z-lo.z)/2};
        return radius.x>0&&radius.y>0&&radius.z>0&&center.z+radius.z<0;
    }
    Vec position(Point p)const{return {(p.x-cx)/p.q,(cy-p.y)/p.q,-1/p.q};}
    Vec normal(Point p)const{
        Vec v=position(p);
        return Vec{(v.x-center.x)/radius.x,(v.y-center.y)/radius.y,(v.z-center.z)/radius.z}.unit();
    }
    Point mid(Point a,Point b)const{
        Vec n=(normal(a)+normal(b)).unit();
        float q=-1/(center.z+radius.z*n.z);
        unsigned color=(a.color&b.color)+(((a.color^b.color)&0xfefefefeu)>>1);
        return {cx+(center.x+radius.x*n.x)*q,cy-(center.y+radius.y*n.y)*q,
                (a.z+b.z)*.5f,q,color,n.pack(),(a.u+b.u)*.5f,(a.v+b.v)*.5f};
    }
    void split(std::vector<Point> &out,Point a,Point b,Point c,int level)const{
        if(!level){out.push_back(a);out.push_back(b);out.push_back(c);return;}
        Point ab=mid(a,b),bc=mid(b,c),ca=mid(c,a);
        split(out,a,ab,ca,level-1);split(out,ab,b,bc,level-1);
        split(out,ca,bc,c,level-1);split(out,ab,bc,ca,level-1);
    }
};

inline Planet prepare(std::vector<Point> &points,unsigned first,unsigned count,
                      Settings settings,int group,float cx,float cy,bool needNormals=false,
                      orbit::Settings profile={}){
    if(profile.mask){
        needNormals=true;
        settings.angle=profile.angle;
        if(profile.mask&1)settings.effects&=~(group==106?Sun:Ocean);
        if(profile.mask&2)settings.effects&=~Air;
        if(profile.mask&4)settings.effects&=~Clouds;
        if(profile.mask&512)settings.effects&=~(Smooth|Relief);
    }
    if((!settings.effects&&!needNormals)||count<3||count%3||first+count>points.size())return {};
    Sphere sphere{cx,cy};
    if(!sphere.fit(points.data()+first,count))return {};
    float rx=-sphere.radius.x/sphere.center.z,ry=-sphere.radius.y/sphere.center.z;
    int level=0;
    if(settings.effects&Smooth)level=ry>340?3:ry>85?2:1;
    if((settings.effects&Relief)&&ry>85)level=std::max(level,1);
    size_t size=size_t(count)<<(2*level);
    if(size+points.size()>4000000)return {};
    points.reserve(points.size()+size);
    unsigned offset=points.size();
    for(unsigned i=first;i<first+count;i+=3){
        auto a=points[i],b=points[i+1],c=points[i+2];
        a.spare=sphere.normal(a).pack();b.spare=sphere.normal(b).pack();c.spare=sphere.normal(c).pack();
        sphere.split(points,a,b,c,level);
    }
    // Gas giants use warmer haze. Ocean detection uses the untinted texture.
    int kind=group==106?3:group>=111&&group<=113?2:(group==102||group==105||group==134)?1:0;
    return {offset,unsigned(size),settings.effects,kind,rx,ry,settings.angle*.01745329252f,profile.mask};
}
}
