#pragma once
#include "catalog.hpp"
#include "visual/gl.hpp"
#include "visual/hull.hpp"
#include <array>
#include <map>

namespace hull {
constexpr const char *file="hull-sabre.conf";
constexpr const char *keys[]={"subdivision","normals","bounce","spill"};
constexpr const char *labels[]={"Geometría curva","Normales suaves","Luz indirecta","Reflejos locales"};
struct Settings {
    unsigned mask=0;
    std::array<int,4> amount{2,100,100,100};
    bool operator==(const Settings &b)const{return mask==b.mask&&amount==b.amount;}
    Settings forSession(bool allHD)const{
        Settings result=*this;
        if(allHD){
            result.mask=(1u<<std::size(keys))-1;
            result.amount[0]=3;
        }
        return result;
    }
    int level()const{return mask&1?amount[0]:0;}
    void adjust(int row,int sign){
        amount[row]=std::clamp(amount[row]+sign*(row?10:1),row?10:1,row?200:3);
        mask|=1u<<row;
    }
    std::array<float,3> factors()const{
        return {mask&2?amount[1]*.01f:0.f,mask&4?amount[2]*.01f:0.f,mask&8?amount[3]*.01f:0.f};
    }
};
struct Profile {
    Settings saved{},preview{};
    std::string path;
    Profile(std::string name="sabre");
    bool apply(bool reset);
};
std::vector<retro::gl::HullVertex> build(const catalog::Model &model,int level);

// The game can reorder the four sections of the hull. Fit its current
// projection from unambiguous UV triangles, then verify every corner.
class Alignment {
    using Key=std::array<float,6>;
    using Triangle=std::array<catalog::Vertex,3>;
    std::map<Key,std::vector<Triangle>> lookup;
    size_t count=0;
  public:
    explicit Alignment(const catalog::Model &model,int image=-1);
    bool fit(const retro::gl::Point *points,size_t size,float cx,float cy,bool viewer,
             retro::gl::HullPose &pose)const;
};
struct Model {
    catalog::Model source;
    Alignment alignment;
    retro::gl::HullMesh mesh;
    int level=-1;
    std::vector<Alignment> sheets;
    explicit Model(catalog::Archive &archive,catalog::Item item=catalog::ships[0]):
        source(archive.load(item)),alignment(source){
        for(unsigned i=0;i<source.images.size();++i)sheets.emplace_back(source,i);
    }
    template<class Draw> void ranges(Draw draw)const{
        unsigned offset=0;
        for(const auto &part:source.parts){
            unsigned count=part.triangles.size()<<(2*level);
            if(count)draw(part.image,offset,count);
            offset+=count;
        }
    }
    void prepare(int detail){
        if(level!=detail){
            mesh.upload(build(source,detail));
            level=detail;
        }
    }
};
}
