#pragma once
#include "catalog.hpp"
#include <optional>

namespace damage {
struct V3 {
    float x,y,z;
    V3 operator-(V3 b)const{return {x-b.x,y-b.y,z-b.z};}
    V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}
    V3 operator*(float f)const{return {x*f,y*f,z*f};}
    float dot(V3 b)const{return x*b.x+y*b.y+z*b.z;}
    V3 cross(V3 b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
};

struct Hit {
    V3 center,normal;
    float time;
    unsigned section;
    int strength=1;
    float radius()const{return .052f+.026f*(strength-1);}
};

// Nearest visible triangle in the same logical viewport used for drawing.
// Depth interpolates in screen space. Local positions need reciprocal W.
template<class Points>
std::optional<Hit> pick(const catalog::Model &model,const Points &points,V3 origin,float scale,
                        float x,float y,float seconds){
    std::optional<Hit> best;
    float nearest=1;
    size_t offset=0;
    for(auto &part:model.parts){
        for(size_t j=0;j<part.triangles.size();j+=3,offset+=3){
            auto p=points.data()+offset;
            float ax=p[1].x-p[0].x,ay=p[1].y-p[0].y,bx=p[2].x-p[0].x,by=p[2].y-p[0].y;
            float det=ax*by-ay*bx;
            if(std::abs(det)<1e-6f)continue;
            float u=((x-p[0].x)*by-(y-p[0].y)*bx)/det;
            float v=(ax*(y-p[0].y)-ay*(x-p[0].x))/det;
            float w=1-u-v;
            if(w<0||u<0||v<0)continue;
            float depth=w*p[0].z+u*p[1].z+v*p[2].z;
            if(depth<0||depth>nearest)continue;
            w*=p[0].q;u*=p[1].q;v*=p[2].q;
            auto vertex=[&](int k){
                auto &t=part.triangles[j+k];
                return (V3{t.x,t.y,t.z}-origin)*scale;
            };
            V3 a=vertex(0),b=vertex(1),c=vertex(2);
            V3 n=(b-a).cross(c-a);
            float length=std::sqrt(n.dot(n));
            if(length<1e-10f)continue;
            auto &t=part.triangles[j];
            if(n.dot({t.nx,t.ny,t.nz})<0)length=-length;
            best=Hit{(a*w+b*u+c*v)*(1.f/(w+u+v)),n*(1.f/length),seconds,part.section};
            nearest=depth;
        }
    }
    return best;
}

struct Impacts {
    static constexpr unsigned limit=24;
    std::vector<Hit> history,scars;
    void add(Hit hit){
        if(history.size()==limit)return;
        history.push_back(hit);
        // A second round at the same site opens the first crater, including
        // when the click lands in its cutout. Never merge opposite surfaces.
        Hit *near=nullptr;
        float closest=1;
        for(auto &s:scars){
            V3 delta=hit.center-s.center;
            float d=delta.dot(delta);
            if(s.normal.dot(hit.normal)>.35f&&d<closest&&d<.49f*s.radius()*s.radius()){
                closest=d;
                near=&s;
            }
        }
        if(near){
            near->strength=std::min(5,near->strength+1);
            near->time=hit.time;
        }else scars.push_back(hit);
    }
    void undo(){
        if(history.empty())return;
        auto replay=history;
        replay.pop_back();
        history.clear();scars.clear();
        for(auto &hit:replay)add(hit);
    }
};
}
