#pragma once
#include "impacts.hpp"
#include "protocol.h"
#include "visual/gl.hpp"
#include <unordered_map>
#include <type_traits>

namespace combat {
using damage::V3;
struct Ship {
    unsigned tick=0;
    bool visible=false;
    V3 origin{},axes[3]{};
    ShipPose projection{};
    float scale=0;
    damage::Impacts hits;
    std::vector<ImpactEvent> pending;
    void pose(const ShipPose &pose){
        auto row=[&](int i){auto r=pose.rows[i];return V3{r[0],r[1],r[2]};};
        V3 a=row(0),b=row(1),c=row(2);
        float determinant=a.dot(b.cross(c));
        // The determinant scales cubically with the model units. DS9 can
        // have a small, perfectly orthogonal transform at tactical zoom.
        double volume=std::sqrt(double(a.dot(a))*b.dot(b)*c.dot(c));
        visible=std::isfinite(determinant)&&std::abs(determinant)>1e-6*volume;
        if(!visible)return;
        projection=pose;
        origin={pose.rows[0][3],pose.rows[1][3],pose.rows[2][3]};
        axes[0]=b.cross(c)*(1/determinant);
        axes[1]=c.cross(a)*(1/determinant);
        axes[2]=a.cross(b)*(1/determinant);
    }
    // Neutral exposure for replacement hulls, below the highlight roll-off.
    static constexpr float litHull=.62f;
    // A damaged BOLT section can change both its UVs and triangle count.
    // SHIP_POSE still supplies the exact X, Y and W rows. Recover Z from
    // screen depth = A + B / W, using the two most widely separated samples.
    bool hullPose(const retro::gl::Point *points,unsigned count,retro::gl::HullPose &out)const{
        if(!visible||!count)return false;
        auto [near,far]=std::minmax_element(points,points+count,[](auto &a,auto &b){return a.q<b.q;});
        if(!(near->q>0&&far->q>near->q))return false;
        float b=(far->z-near->z)/(far->q-near->q);
        float a=near->z-b*near->q;
        for(unsigned i=0;i<count;++i){
            auto &v=points[i];
            if(!(std::abs(a+b*v.q-v.z)<.0001f))return false;
        }
        out={};
        out.center[0]=400;out.center[1]=223;
        for(int k=0;k<4;++k){
            out.rows[0][k]=projection.rows[0][k];
            out.rows[1][k]=projection.rows[1][k];
            out.rows[3][k]=projection.rows[2][k];
            out.rows[2][k]=a*out.rows[3][k]+(k==3?b:0);
        }
        // Vertex-lit draws carry shading, not a mission tint. The first vertex
        // would darken the whole hull and flicker with nearby flashes.
        bool uniform=std::all_of(points,points+count,[&](auto &v){return v.color==points->color;});
        for(int k=0;k<3;++k)out.tint[k]=uniform?float((points->color>>(16-8*k))&255)/255:litHull;
        return true;
    }
    V3 local(const retro::gl::Point &v)const{
        V3 d=V3{v.x-400,223-v.y,1}*(1/v.q)-origin;
        return axes[0]*d.x+axes[1]*d.y+axes[2]*d.z;
    }
    // Contact sprites can be just outside the plating. Snap in object space
    // to the nearest face or edge, including on the far side of the ship.
    void apply(const std::vector<V3> &mesh,float seconds){
        applySurface(mesh,seconds);
    }
    template<class Vertex>
    void applySurface(const std::vector<Vertex> &mesh,float seconds){
        if(mesh.empty()||pending.empty())return;
        auto point=[&](size_t i){auto &v=mesh[i];return V3{v.x,v.y,v.z};};
        if(!scale){
            float radius2=0;
            for(size_t i=0;i<mesh.size();++i)radius2=std::max(radius2,point(i).dot(point(i)));
            if(!(radius2>1&&std::isfinite(radius2)))return;
            scale=1/std::sqrt(radius2);
        }
        for(auto &event:pending){
            V3 p{event.local[0],event.local[1],event.local[2]};
            damage::Hit hit{};
            float best=.36f/(scale*scale);
            for(size_t i=0;i+2<mesh.size();i+=3){
                V3 a=point(i),b=point(i+1),c=point(i+2);
                V3 n=(b-a).cross(c-a);
                float nn=n.dot(n);
                if(nn<1e-9f)continue;
                auto consider=[&](V3 q){
                    float d=(p-q).dot(p-q);
                    if(d<best){
                        best=d;
                        V3 facing=q;
                        if constexpr(std::is_same_v<Vertex,catalog::Vertex>){
                            auto &v=mesh[i];
                            facing={v.nx,v.ny,v.nz};
                        }
                        hit={q*scale,n*((n.dot(facing)<0?-1.f:1.f)/std::sqrt(nn)),seconds,0,
                             event.loss>=2?2:1};
                    }
                };
                bool inside=true;
                for(int k=0;k<3;k++){
                    V3 u=point(i+k),edge=point(i+(k+1)%3)-u;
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
