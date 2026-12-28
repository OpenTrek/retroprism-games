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
    AsteroidPlatform, SuperCarrier, SuperCarrierB, Ketracel,
    KetracelAsteroid, Hutet, HutetB, Tonga,
    TongaPanels, Ktinga, Kvort, KvortPanels,
    Deridex, Norin, NorinPanels, Raider,
    Marauder, CardassianFreighter, Breen, KlingonFreighter,
    BajoranAssault, Oberth, OberthPanels, Starbase,
    StarbaseB, FleetDock, KlingonDock, CardassianArray,
    DominionArray, SensorArray, WeaponPlatform, FederationPlatform,
    KlingonPlatform, SuperCruiser,
    Luna, Mars, Bajor, Cardassia, AR588, Storm, GasA, GasB, GasC,
    Brown, Green, Purple, Debris, DebrisCore, Count };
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
    "asteroid-platform", "super-carrier", "super-carrier-b", "ketracel-base",
    "ketracel-base-asteroid", "hutet", "hutet-b", "tonga",
    "tonga-panels", "ktinga", "kvort", "kvort-panels",
    "deridex", "norin", "norin-panels", "raider",
    "marauder", "cardassian-freighter", "breen", "klingon-freighter",
    "bajoran-assault", "oberth", "oberth-panels", "starbase",
    "starbase-b", "fleet-dock", "klingon-dock", "cardassian-array",
    "dominion-array", "sensor-array", "weapon-platform", "federation-platform",
    "klingon-platform", "super-cruiser",
    "luna","mars","bajor","cardassia","ar-588","storm-planet",
    "gas-planet-a","gas-planet-b","gas-planet-c","brown-planet","green-planet","purple-planet",
    "debris-planet","debris-planet-core"};
constexpr int groups[]={102,55,106,32,32,34,34,40,40,64,31,31,36,36,36,38,38,39,39,39,39,41,43,43,52,44,45,49,48,
    28,29,29,30,30,46,46,47,47,50,51,51,53,54,54,56,57,58,59,60,61,62,62,65,65,66,67,68,69,70,71,72,73,74,
    103,104,105,134,133,114,111,112,113,127,129,130,108,108};
inline int slotForGroup(int group){
    // The Keldon has its own hull but the same four sheets as the Galor.
    if(group==63)group=39;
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
    "256x256-4902512e1e58198fff3304091961179729a3c925123364f8da5da8742b2e3125",
    "256x256-86f6c74f337a39831b867189e5ed19687261f861cd51f2e04598b8827aebd362",
    "256x256-ef8ca40782c9881b3f31c31c92a36738abb2cb2f2f5635baa5f27b77b9bfbe39",
    "256x256-bf2bb0dce299fb77f5010bcc8db791068f681c4e2f6f1ff86e98edaf4c670c56",
    "256x256-5671a22fea121b0b6b10196aae1450c635e67a90597860c79d5e302c221a3558",
    "256x256-0c069fc7955f98774c6d00c449d77ae13e001720a6b9315a70f26ca6124b265d",
    "256x256-4440483a97fa8e1f735983f389006d2a670c2f80017aefcca24ffbd81cbd653b",
    "256x256-fef43d22ba2410b91ae1dac54265ec3568873c8b455a802c1ec1a61c944a7cb8",
    "256x256-7281e78173407d19c5a29d12eb37ecdc154208f25c198bad6f5bbd1496251677",
    "256x256-b447f2c1c302be13398562bead8faebcb70a83904de70eba6735d43e4534ce4c",
    "256x256-daa1fabbe27bc32bb2afa71241aade3af20009f3a4ace678c82bf6dc98e7ce28",
    "256x256-eba45413afd0222d2f28e4f95a52f811a72cc1726c4489f7330e41b472b880d3",
    "256x256-dea19977aed2eab8c73389bdf11331e3681721f991a3f2287ea2833a17eaa477",
    "256x256-a80bf4d299149a928b03087f541c04e51103952b74f4b68bdb5cf6936153bb0d",
    "256x256-dfd7bc83d79ae6021952e1859466d99078a6f6431af0d246227f031f9c412015",
    "256x256-86fb4e1c249be2a43da4996677c1ba2ca7865a96faf50f5e5978f4e480771a99",
    "256x256-780e67c6c4da0aac4f69b15dc2184e448007c010ebdca74954a408ef3eae77b9",
    "256x256-f6ef2e480693ff0ff669c751998714fcbf21538d6f26feefdc058924aa2cddc0",
    "256x256-8e89dd0a3b22e2549713e6b150ff9ee94ab9809357a3c4698540b78e838c0c1e",
    "256x256-e368a23584714325759287f21f192d01ef0ef9bf96a56ad54bdaf60e728b1e6a",
    "256x256-cba3ca997a95829b0b1b8399ff563513b0d2ce0d4d2087cd1c306fe8aed23d8e",
    "256x256-4f429bfdfdb3cc90e602f573944aa973fbe31e4b5fa23f9359a033e96ec8b481",
    "256x256-ea373c69d275a181ed32a64588617334d426fc7cc315c6ac3ae19e7262750f7c",
    "256x256-f20a89c10f2fe643d8f21d65978040e4a0317afecde2f38fedad4e2fb9af8d7a",
    "256x256-7c631e1afd0af818ef08e0ae76b13c9a9203063ba6f4a1b942b98012763b7a8a",
    "256x256-537886a3e6553c9d82497a342871421d4c7b2f03d758c20295c33bea7e2211f1",
    "256x256-0f8c9678c2d5c4c2e82592fe9f49508aa34b5e4e2524e3323be3a6cb8c890764",
    "256x256-47750d857a75aff370ac2d2686df2e21d0363c3bf0542e22e3f6543039b6df09",
    "256x256-20f0d68724bf17ddbfb433e5d04ccfca57cb82625522569a5092735dcb31572c",
    "256x256-aa6a2c24bee88ec55b10d738fafb441ae1cbe015f71f591606b39c6b65d1719e",
    "256x256-c13d668982d4534a170cb118899f230f1afaa2eecc56d7bd25b2ce9fcd46f13a",
    "256x256-82da0eb5472e09a7cddb80b39e8908eabf2730f4c311d007f01c95e5c82f7d99",
    "256x256-0a137d3a80d2d16eca36c3e1a60813452e4bbbf09e2b6fedbdb7f2fa4d7666e6",
    "256x256-c17f4db377f079e81b73d54936d7d2314c5eb9035523dfc94522d9e10ee75725",
    planet::keyForGroup(groups[Luna]), planet::keyForGroup(groups[Mars]),
    planet::keyForGroup(groups[Bajor]), planet::keyForGroup(groups[Cardassia]),
    planet::keyForGroup(groups[AR588]), planet::keyForGroup(groups[Storm]),
    planet::keyForGroup(groups[GasA]), planet::keyForGroup(groups[GasB]),
    planet::keyForGroup(groups[GasC]), planet::keyForGroup(groups[Brown]),
    planet::keyForGroup(groups[Green]), planet::keyForGroup(groups[Purple]),
    "256x256-c4635bb666b31f7d6a4118bc0c5f670787269298689d90850c16bd145c729075",
    "256x256-1d9f837deac33ec3d6dc2f13fa3795d32bab38fc0f4ef4e39c8eb18c58fb7744"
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
inline bool ship(int slot){return slot==Sabre||(slot>=Defiant&&slot<Luna);}
// A shattered planet is a solid mesh, so it never becomes a smooth globe.
inline bool wreck(int slot){return slot==Debris||slot==DebrisCore;}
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
    unsigned used=0;
    void unload();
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
                if(group==44||group==45||group==49||group==29||group==74)flags|=4096u;
            }
        }
        canvas.material(selected,flags,!ship(slot)&&!wreck(slot),viewer);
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
    // A mission uses a few packs of about 110 MB each. A campaign visits
    // almost all of them, so release the ones that are no longer drawn.
    static constexpr int limit=16;
    static constexpr unsigned idle=20000; // Milliseconds since the last draw.
    Pack pack[Count];
    bool use(int slot,unsigned now);
    static int oldest(const Pack *packs,int count,int keep,unsigned now);
    explicit Library(int width=0,int height=0);
};
void bake();
void bake2K();
}
