#pragma once
#include "impacts.hpp"
#include "protocol.h"
#include "visual/gl.hpp"
#include <unordered_map>

namespace combat {
using damage::V3;
struct Ship {
    unsigned tick=0;
    bool visible=false;
    V3 origin{},axes[3]{};
    float scale=0;
    damage::Impacts hits;
    std::vector<ImpactEvent> pending;
    void pose(const ShipPose &pose){
        auto row=[&](int i){auto r=pose.rows[i];return V3{r[0],r[1],r[2]};};
        V3 a=row(0),b=row(1),c=row(2);
        float determinant=a.dot(b.cross(c));
        visible=std::isfinite(determinant)&&std::abs(determinant)>1e-8f;
        if(!visible)return;
        origin={pose.rows[0][3],pose.rows[1][3],pose.rows[2][3]};
        axes[0]=b.cross(c)*(1/determinant);
        axes[1]=c.cross(a)*(1/determinant);
        axes[2]=a.cross(b)*(1/determinant);
    }
    V3 local(const retro::gl::Point &v)const{
        V3 d=V3{v.x-400,223-v.y,1}*(1/v.q)-origin;
        return axes[0]*d.x+axes[1]*d.y+axes[2]*d.z;
    }
    // Contact sprites can be just outside the plating. Snap in object space
    // to the nearest face or edge, including on the far side of the ship.
    void apply(const std::vector<V3> &mesh,float seconds){
        if(mesh.empty())return;
        if(!scale){
            float radius2=0;
            for(auto v:mesh)radius2=std::max(radius2,v.dot(v));
            if(!(radius2>1&&std::isfinite(radius2)))return;
            scale=1/std::sqrt(radius2);
        }
        for(auto &event:pending){
            V3 p{event.local[0],event.local[1],event.local[2]};
            damage::Hit hit{};
            float best=.36f/(scale*scale);
            for(size_t i=0;i+2<mesh.size();i+=3){
                V3 a=mesh[i],b=mesh[i+1],c=mesh[i+2];
                V3 n=(b-a).cross(c-a);
                float nn=n.dot(n);
                if(nn<1e-9f)continue;
                auto consider=[&](V3 q){
                    float d=(p-q).dot(p-q);
                    if(d<best){
                        best=d;
                        hit={q*scale,n*((n.dot(q)<0?-1.f:1.f)/std::sqrt(nn)),seconds,0,
                             event.loss>=2?2:1};
                    }
                };
                bool inside=true;
                for(int k=0;k<3;k++){
                    V3 u=mesh[i+k],edge=mesh[i+(k+1)%3]-u;
                    if(n.dot(edge.cross(p-u))<0)inside=false;
                    consider(u+edge*std::clamp(edge.dot(p-u)/edge.dot(edge),0.f,1.f));
                }
                if(inside)consider(p-n*(n.dot(p-a)/nn));
            }
            if(hit.normal.dot(hit.normal)<.5f)continue;
            hits.history.clear(); // no undo stack in combat
            hits.add(hit);
            if(hits.scars.size()>damage::Impacts::limit)hits.scars.erase(hits.scars.begin());
        }
        pending.clear();
    }
    void bind(retro::gl::Canvas &canvas,float seconds)const{
        float data[damage::Impacts::limit*8],basis[9];
        int index=0;
        for(auto v:axes)for(float f:{v.x,v.y,v.z})basis[index++]=f;
        index=0;
        for(auto &hit:hits.scars)
            for(float f:{hit.center.x,hit.center.y,hit.center.z,hit.radius(),
                         hit.normal.x,hit.normal.y,hit.normal.z,
                         std::exp(-1.5f*std::max(0.f,seconds-hit.time))})data[index++]=f;
        canvas.damage(0,0,seconds);
        canvas.impacts(hits.scars.size(),data,basis,origin.x,origin.y,origin.z,7,scale);
    }
};
struct Battle {
    std::unordered_map<unsigned,Ship> ships;
    Ship &get(unsigned id,unsigned tick){
        if(!id||id>1224)throw std::runtime_error("Invalid ship slot");
        auto &ship=ships[id];
        if(tick!=ship.tick){ship=Ship{};ship.tick=tick;}
        return ship;
    }
    Ship *owner(const Packet &cmd){
        if(cmd.op!=DRAW||cmd.w!=800||cmd.h!=446||!(cmd.flags&retro::gl::Depth)||
           cmd.flags&(retro::gl::Add|retro::gl::AlphaAdd|retro::gl::Lines)||
           !(cmd.depth>=1&&cmd.depth<=1224))return nullptr;
        auto it=ships.find(unsigned(cmd.depth));
        return it!=ships.end()&&it->second.visible?&it->second:nullptr;
    }
    template<class Draws> void resolve(const Draws &draws,const std::vector<retro::gl::Point> &vertices,float seconds){
        for(auto &[id,ship]:ships){
            if(!ship.visible||ship.pending.empty())continue;
            std::vector<V3> mesh;
            for(auto &draw:draws)if(owner(draw.cmd)==&ship){
                for(unsigned j=0;j<draw.cmd.count;j++)mesh.push_back(ship.local(vertices[draw.offset+j]));
            }
            ship.apply(mesh,seconds);
            if(getenv("DW_TRACE"))fprintf(stderr,"Combat ship=%u triangles=%zu scars=%zu\n",id,mesh.size()/3,ship.hits.scars.size());
        }
    }
};
}
