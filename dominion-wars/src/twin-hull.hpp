#pragma once
#include "catalog.hpp"
#include <unordered_map>

namespace hull {
// The Keldon is drawn with the sheets of the Galor, so a texture alone cannot
// tell them apart. Each hull also reads corners of those sheets that the other
// never uses. Count these in a draw to know which of the two it belongs to.
class Twins {
    std::unordered_map<uint64_t,int> corners; // 1 first hull, 2 second, 3 both
    static uint64_t corner(float u,float v){
        auto step=[](float x){return uint64_t(uint32_t(int32_t(std::lround(x*65536))));};
        return step(u)<<32|step(v);
    }
public:
    void add(const catalog::Model &model,bool second){
        for(auto &part:model.parts)for(auto &v:part.triangles)corners[corner(v.u,v.v)]|=second?2:1;
    }
    bool empty()const{return corners.empty();}
    // Positive for the first hull, negative for the second and zero if unknown.
    template<class Point> int vote(const Point *points,size_t count)const{
        int sum=0;
        for(size_t i=0;i<count;++i){
            auto it=corners.find(corner(points[i].u,points[i].v));
            if(it!=corners.end())sum+=it->second==1?1:it->second==2?-1:0;
        }
        return sum;
    }
};
}
