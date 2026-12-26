#pragma once
#include "combat.hpp"
#include <algorithm>
#include <cmath>
#include <array>

namespace combat {
// Group 145 runs from the brightest frame down to transparent black.
// Both factions share the black frame, which needs no additional pass.
inline float shieldAge(int frame){return (10-frame%11)*.15f;}

// The shield UVs identify the six extrema of a transformed unit sphere.
// Recover its axes in homogeneous clip space, where projection is linear.
// The original orientation, perspective and depth survive subdivision.
using Shell=std::array<float,16>;
inline bool fitShell(Shell &matrix,const retro::gl::Point *p,unsigned count){
    if(count!=768)return false;
    const retro::gl::Point *ends[6]{};
    for(unsigned i=0;i<count;++i){
        auto &v=p[i];
        if(v.v==0)ends[2]=&v;
        if(v.v==1)ends[3]=&v;
        if(v.v!=.5f)continue;
        if(v.u==.75f)ends[0]=&v;
        if(v.u==.25f)ends[1]=&v;
        if(v.u==.5f)ends[4]=&v;
        if(v.u==0)ends[5]=&v;
    }
    for(auto v:ends)if(!v||!(v->q>0))return false;
    for(int axis=0;axis<3;axis++){
        auto clip=[](const retro::gl::Point &p){
            return std::array<float,4>{(p.x/400-1)/p.q,(1-p.y/300)/p.q,(2*p.z-1)/p.q,1/p.q};
        };
        auto a=clip(*ends[axis*2]),b=clip(*ends[axis*2+1]);
        for(int i=0;i<4;i++){
            matrix[4*axis+i]=(a[i]-b[i])*.5f;
            if(!axis)matrix[12+i]=(a[i]+b[i])*.5f;
        }
    }
    return std::all_of(matrix.begin(),matrix.end(),[](float v){return std::isfinite(v);});
}

// Only the F1 test needs a stand-in for the game-provided shield mesh.
// Find a visible tagged hull in the 800 x 446 world view.
struct Bounds {
    float left=1e9f,right=-1e9f,top=1e9f,bottom=-1e9f,front=1;
    void include(const retro::gl::Point *p,unsigned count){
        for(unsigned i=0;i<count;++i){
            auto &v=p[i];
            if(!(v.z>0&&v.z<1&&std::isfinite(v.x)&&std::isfinite(v.y)))continue;
            left=std::min(left,v.x);right=std::max(right,v.x);
            top=std::min(top,v.y);bottom=std::max(bottom,v.y);
            front=std::min(front,v.z);
        }
    }
    float x()const{return (left+right)*.5f;}
    float y()const{return (top+bottom)*.5f;}
    float rx()const{return (right-left)*.62f+2;}
    float ry()const{return std::max((bottom-top)*.68f,rx()*.55f)+2;}
    bool valid()const{
        return right>left&&bottom>top&&right>0&&bottom>0&&left<800&&top<446&&rx()<1100&&ry()<720;
    }
};
template<class Draws>
Bounds previewHull(Battle &battle,const Draws &draws,const std::vector<retro::gl::Point> &points){
    std::unordered_map<unsigned,Bounds> hulls;
    for(auto &d:draws)if(battle.owner(d.cmd))
        hulls[unsigned(d.cmd.depth)].include(points.data()+d.offset,d.cmd.count);
    Bounds largest;
    for(auto &[id,b]:hulls)
        if(b.valid()&&(!largest.valid()||b.rx()*b.ry()>largest.rx()*largest.ry()))largest=b;
    if(!largest.valid())largest={286,514,164,282,.1f};
    return largest;
}
}
