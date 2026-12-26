#pragma once
#include "visual/gl.hpp"
#include <array>
#include <string>
#include <string_view>

namespace hd {
enum Slot { Earth, Sabre, Moon, Count };
constexpr const char *names[]={"earth","sabre","badland-moon"};
constexpr int groups[]={102,55,106};
inline int slotForGroup(int group){
    for(int i=0;i<Count;++i)if(groups[i]==group)return i;
    return -1;
}
// Original game texture identities, before user overrides (ps2-native's material selection).
constexpr std::string_view keys[]={
    "256x256-0ef571aac77dd532eb085429114c4f36afd5aa007244cbd00c8efd4bfc055511",
    "256x256-ad41ceb337cbb2ac7c5255350b7bf68c5d99184d104c4b8802259310f1de837d",
    "256x256-d3dea8d142aee72d9a0e6ab9b736dfc26a3e42da43a4f69ae59761712cd06abf"
};
static_assert(std::size(keys)==Count&&std::size(names)==Count&&std::size(groups)==Count);
constexpr const char *files[]={"diffuse","normal","roughness","metallic","ao","height","emission"};
constexpr const char *labels[]={"Color HD","Normales","Rugosidad","Metal / Fresnel","Oclusión","Relieve","Emisión"};
constexpr unsigned fourK=128;
constexpr unsigned all=(1u<<std::size(files))-1;
inline int match(std::string_view key){
    for(int i=0;i<Count;++i)if(key==keys[i])return i;
    return -1;
}
struct Pack {
    retro::gl::Maps maps{};
    unsigned mask=0,saved=0;
    int size=0;
    bool tried=false;
    unsigned color4K=0,clouds4K=0;
    bool useClouds4K()const{return (mask&fourK)&&clouds4K;}
    void bindClouds(retro::gl::Canvas &canvas)const{
        auto selected=maps;
        selected.texture[0]=clouds4K;
        canvas.material(selected,1,false);
    }
    bool available4K=false;
    bool load4K(int slot);
    void bind(retro::gl::Canvas &canvas,int slot,bool viewer)const{
        auto selected=maps;
        if((mask&fourK)&&color4K)selected.texture[0]=color4K;
        canvas.material(selected,mask&all,slot!=Sabre,viewer);
    }
    ~Pack();
    Pack()=default;
    Pack(const Pack &)=delete;
    Pack& operator=(const Pack &)=delete;
    void read(int slot);
    bool save(int slot,unsigned value);
    bool load(int slot);
};
struct Library {
    Pack pack[Count];
    Library(){for(int i=0;i<Count;++i)pack[i].read(i);}
};
void bake();
}
