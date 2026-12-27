#pragma once
#include "planet-filter.hpp"
#include <array>
#include <string>
#include <string_view>

namespace hd {
enum Slot { Earth, Sabre, Moon, Defiant, DefiantA, Akira, AkiraA, Hideki, HidekiPanels, Freighter,
    Achilles, AchillesA,
    Galaxy, GalaxyB, GalaxyPanels,
    DS9, DS9A,
    Galor, GalorB, GalorA, GalorPanels,
    Brel,
    Vorcha, VorchaPanels,
    Neghvar,
    JemhadarWarship,
    JemhadarFighter,
    JemhadarStrike, Steamrunner,
    Luna, Mars, Bajor, Cardassia, AR588, Storm, GasA, GasB, GasC,
    Brown, Green, Purple, Count };
constexpr const char *names[]={"earth","sabre","badland-moon",
    "defiant","defiant-a","akira","akira-a","hideki","hideki-panels","freighter",
    "achilles","achilles-a",
    "galaxy","galaxy-b","galaxy-panels",
    "ds9","ds9a",
    "galor","galor-b","galor-a","galor-panels",
    "brel",
    "vorcha","vorcha-panels",
    "neghvar",
    "jemhadar-warship",
    "jemhadar-fighter",
    "jemhadar-strike","steamrunner",
    "luna","mars","bajor","cardassia","ar-588","storm-planet",
    "gas-planet-a","gas-planet-b","gas-planet-c","brown-planet","green-planet","purple-planet"};
constexpr int groups[]={102,55,106,32,32,34,34,40,40,64,31,31,36,36,36,38,38,39,39,39,39,41,43,43,52,44,45,49,48,
    103,104,105,134,133,114,111,112,113,127,129,130};
inline int slotForGroup(int group){
    for(int i=0;i<Count;++i)if(groups[i]==group)return i;
    return -1;
}
// Original game texture identities, before user overrides (ps2-native's material selection).
constexpr std::string_view keys[]={
    planet::keyForGroup(groups[Earth]),
    "256x256-ad41ceb337cbb2ac7c5255350b7bf68c5d99184d104c4b8802259310f1de837d",
    planet::keyForGroup(groups[Moon]),
    "256x256-2be2ac52ad7ee3ebaed4d34a342c642844aa5191108dfa0d4e179421fe951f71",
    "256x256-e37ea5af27ec6c2fe617fddc7c9d2cde6d6ceb7f327f5a0704dcdc1b4e5b685e",
    "256x256-a9241639ac19d599a63530eeb03ead4a587bf1578c8814efbad647a1db46b349",
    "256x256-e2f6ecaa1e09c898747c9701b6dc34198ebc60610f6a819fcbf74559090f9f07",
    "256x256-071110af9e959885ad9c06b84a3170b5cca97b398339e366c009a844fecca95a",
    "256x256-9ec4054ad0b234ebcf827beebc3c24a48ddcb2be1afa8917e6116b33cba1d1ee",
    "256x256-2eecdde27f2636afcb6e8174a11440448871d0f8bbc69472022a738a859681da",
    "256x256-6868edefa533f618710bc7e19d3abd7b34417a710890becf877dc23fcc593189",
    "256x256-e68879595e69ce4cf2dc3f840e2b507cb82b91a611d2e8e42628d789423f852e",
    "256x256-a6e7db8515e8f38f644512fcedc1863dde1c5d486201740156e4fec8cacd64fc",
    "256x256-ce0d9cf4d4b1a52d52b4345605812ad66b02324b9d0e0e0ae2d76901b088cd64",
    "256x256-c07b487f4e3834c00ae9313986184169f8b21eaa7eee5aa2302f4dfcd1e93eae",
    "256x256-7a98e36355cd63f314341879ff8ccaf2f37385685c67b68cb5222654af7f5c2e",
    "256x256-e644f7b0b7b4141aaf81a806dca595f010322c742dc52ce48ea3555195e3acf2",
    "128x128-39ba5402f3e5e96f69de45c5804fd2adac872a2e81a70c7a4eef2e47ea428502",
    "128x128-d341ed871e03596f6eb8f062ac9f0150fa7c565b8a88730b6de586b4929c5cd5",
    "128x128-39a6a89d9d1b29578c1087c2c35d4ee671f362691c923d711c761b9667a18abd",
    "128x128-a572b1ab7d239e4971f9cbaa63e260d606cfd155ec5bb9ceff635e2ec7eea494",
    "256x256-27cf050edf1ba2846b1e2e6a4084d9be73042ecb3cecfb9a50090ace40a715ec",
    "256x256-7b392b216324ab9aabcea52e21e1b7c708cfbc939b39207d9e720eecadf2b992",
    "256x256-b890b8778fbfe56e594807a87141c76b8b6e71195f2afa7e1765f5eda205829c",
    "256x256-417f4c269450960954b0648a551ed776604b352bf49c73de00deba3844914434",
    "256x256-87f33947a86935ec0f5cf7a8aac602dc82b95122f131a4e61a8767dde2e7b590",
    "256x256-e8e1c922db65ab5dcc2f4bb23d8268c03fdf6423d4cb5ca5f5ad823f63de4c64",
    "256x256-18f413d24a2ad6502e3da5239cd761a5cda3e72189feeb32ab6e6c51d75199a5",
    "256x256-0fde3c55e5478904e7f1a69498683f1fcf520f711197c733b56142da2d01c417",
    planet::keyForGroup(groups[Luna]), planet::keyForGroup(groups[Mars]),
    planet::keyForGroup(groups[Bajor]), planet::keyForGroup(groups[Cardassia]),
    planet::keyForGroup(groups[AR588]), planet::keyForGroup(groups[Storm]),
    planet::keyForGroup(groups[GasA]), planet::keyForGroup(groups[GasB]),
    planet::keyForGroup(groups[GasC]), planet::keyForGroup(groups[Brown]),
    planet::keyForGroup(groups[Green]), planet::keyForGroup(groups[Purple])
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
inline bool ship(int slot){return slot==Sabre||(slot>=Defiant&&slot<=Steamrunner);}
inline bool oceanWorld(int slot){return slot==Earth||slot==Bajor||slot==Cardassia;}
inline bool gasWorld(int slot){return slot>=GasA&&slot<=GasC;}
inline int primary(int slot){return slotForGroup(groups[slot]);}
inline int sheets(int slot){
    int end=slot+1;
    while(end<Count&&groups[end]==groups[slot])++end;
    return end-slot;
}
struct Pack {
    retro::gl::Maps maps{};
    unsigned mask=0,saved=0;
    int size=0;
    bool tried=false,atlasLamps=false;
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
        // Generated ship packs use the same UV mask for F7, animated lights
        // and hull spill, even if an older emission.png is still on disk.
        if(flags&&atlasLamps&&lamps){
            const int group=groups[slot];
            if(group==32||group==34||group==36)flags|=512u;
            if(flags&64u){
                selected.texture[3]=lamps;
                flags|=1024u;
                if(group==39||group==40)flags|=2048u;
                if(group==44||group==45||group==49)flags|=4096u;
            }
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
