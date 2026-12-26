#pragma once
#include "visual/gl.hpp"
#include <array>
#include <string>
#include <string_view>

namespace hd {
enum Slot { Earth, Sabre, Moon, Defiant, DefiantA, Akira, AkiraA, Hideki, HidekiPanels, Freighter, Count };
constexpr const char *names[]={"earth","sabre","badland-moon",
    "defiant","defiant-a","akira","akira-a","hideki","hideki-panels","freighter"};
constexpr int groups[]={102,55,106,32,32,34,34,40,40,64};
inline int slotForGroup(int group){
    for(int i=0;i<Count;++i)if(groups[i]==group)return i;
    return -1;
}
// Original game texture identities, before user overrides (ps2-native's material selection).
constexpr std::string_view keys[]={
    "256x256-0ef571aac77dd532eb085429114c4f36afd5aa007244cbd00c8efd4bfc055511",
    "256x256-ad41ceb337cbb2ac7c5255350b7bf68c5d99184d104c4b8802259310f1de837d",
    "256x256-d3dea8d142aee72d9a0e6ab9b736dfc26a3e42da43a4f69ae59761712cd06abf",
    "256x256-2be2ac52ad7ee3ebaed4d34a342c642844aa5191108dfa0d4e179421fe951f71",
    "256x256-e37ea5af27ec6c2fe617fddc7c9d2cde6d6ceb7f327f5a0704dcdc1b4e5b685e",
    "256x256-a9241639ac19d599a63530eeb03ead4a587bf1578c8814efbad647a1db46b349",
    "256x256-e2f6ecaa1e09c898747c9701b6dc34198ebc60610f6a819fcbf74559090f9f07",
    "256x256-071110af9e959885ad9c06b84a3170b5cca97b398339e366c009a844fecca95a",
    "256x256-9ec4054ad0b234ebcf827beebc3c24a48ddcb2be1afa8917e6116b33cba1d1ee",
    "256x256-2eecdde27f2636afcb6e8174a11440448871d0f8bbc69472022a738a859681da"
};
static_assert(std::size(keys)==Count&&std::size(names)==Count&&std::size(groups)==Count);
constexpr const char *files[]={"diffuse","normal","roughness","metallic","ao","height","emission"};
constexpr const char *labels[]={"Color HD","Normales","Rugosidad","Metal / Fresnel","Oclusión","Relieve","Emisión"};
constexpr unsigned fourK=128,scaled=256,variants=fourK|scaled;
constexpr unsigned all=(1u<<std::size(files))-1;
inline int match(std::string_view key){
    for(int i=0;i<Count;++i)if(key==keys[i])return i;
    return -1;
}
inline bool ship(int slot){return slot>=0&&slot<Count&&slot!=Earth&&slot!=Moon;}
inline int primary(int slot){return slotForGroup(groups[slot]);}
inline int sheets(int slot){return slot+1<Count&&groups[slot+1]==groups[slot]?2:1;}
struct Pack {
    retro::gl::Maps maps{};
    unsigned mask=0,saved=0;
    int size=0;
    bool tried=false,painted=false;
    unsigned color4K=0,clouds4K=0,lamps=0;
    void prepareLamps(int slot,const uint32_t *pixels);
    bool reduced=false,prefer2K=false;
    bool useClouds4K()const{return (mask&variants)&&clouds4K;}
    int colorSize()const{return mask&scaled?2048:mask&fourK?4096:size;}
    std::string colorLabel(unsigned selection)const{
        if(selection&scaled)return "1080p (2K)";
        if(selection&fourK)return prefer2K?"2K (auto)":"4K";
        return selection&1?std::to_string(size):"Original";
    }
    void bindClouds(retro::gl::Canvas &canvas)const{
        auto selected=maps;
        selected.texture[0]=clouds4K;
        canvas.material(selected,1,false);
    }
    bool available4K=false;
    std::string proceduralSource;
    bool load4K(int slot,bool reduce=false);
    void bind(retro::gl::Canvas &canvas,int slot,bool viewer)const{
        auto selected=maps;
        if((mask&variants)&&color4K)selected.texture[0]=color4K;
        unsigned flags=mask&all;
        // Replace legacy baked emission in memory, including existing installs.
        if(flags&&painted&&lamps){
            selected.texture[3]=lamps;
            flags|=512u;
        }
        canvas.material(selected,flags,!ship(slot),viewer);
    }
    ~Pack();
    Pack()=default;
    Pack(const Pack &)=delete;
    Pack& operator=(const Pack &)=delete;
    void read(int slot,bool use2K);
    bool save(int slot,unsigned value);
    bool load(int slot);
};
struct Library {
    Pack pack[Count];
    explicit Library(int width=0,int height=0);
};
void bake();
void bake2K();
}
