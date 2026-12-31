#pragma once
#include "captains.hpp"
#include "motion.hpp"
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace retro::gl {class Canvas;}
namespace hud {
// The archive is released after startup. Keep only source signatures, menu
// comparison pixels and the larger artwork needed to reconstruct thumbnails.
// The game composites results directly into the 800x600 menu surface.
class Results {
    std::array<std::vector<uint16_t>,2> plates;
    std::vector<uint16_t> previous;
    catalog::Image output{};
public:
    void prepare(const catalog::Archive &archive);
    bool matches(const std::vector<uint16_t> &frame)const;
    const catalog::Image &render(const std::vector<uint16_t> &frame);
};

class Artwork {
    struct Sprite {int group,index,w,h;};
    struct Patch {
        int x,y,w,h;
        std::vector<uint16_t> source;
        std::string label; // Archive-verified caption or diagnostic name.
        int image=0;
        bool keyed=false;
        int inset=0;
        const char *signature=nullptr;
        bool replaced=false; // Private HD art covers these pixels.
        bool captioned=false; // The ship class is written over its corner.
        bool caption(int i,int j)const{return captioned&&i<56&&j>=116;}
        bool chartLabel()const{
            return (image>=400&&image<416)||(image>=480&&image<488)||(image>=500&&image<505);
        }
        bool matches(const std::vector<uint16_t> &frame,const PointerMask &pointer)const;
    };
    std::unordered_map<std::string,Sprite> sprites;
    struct Panels { catalog::Image standard,classic; };
    std::unordered_map<std::string,Panels> prepared;
    std::map<int,catalog::Image> images;
    // Captain photographs are enlarged when a screen first shows them.
    std::unordered_set<int> photographs;
    const catalog::Image &photograph(int id);
    std::unordered_map<unsigned,unsigned> variants;
    std::unordered_set<unsigned> pointers; // Textures holding a mission pointer.
    std::vector<Patch> patches;
    std::vector<size_t> visible;
    std::vector<int> written; // Caption pixels left uncovered by ship art.
    std::vector<uint16_t> sky,readout;
    std::vector<TitleTrack> titles;
    std::vector<int> phases;
    struct Cursor {
        PointerMask mask;
        catalog::Image hd;
        unsigned texture=0;
    };
    std::array<Cursor,2> cursors;
    Cursor *cursor=nullptr;
    bool active=false;
    unsigned texture=0;
    bool trace=false;
public:
    Artwork()=default;
    Artwork(const Artwork&)=delete;
    Artwork &operator=(const Artwork&)=delete;
    ~Artwork();
    // remasters holds optional private captain, ship, device and crew art.
    void prepare(const catalog::Archive &archive,const std::filesystem::path &remasters={});
    bool upgrade(const std::string &key,std::vector<uint32_t> &pixels,int &w,int &h,unsigned original=0);
    void invalidate(unsigned original);
    unsigned classicTexture(unsigned original)const;
    bool pointer(unsigned texture)const{return pointers.count(texture);}
    void menu(std::vector<uint16_t> &frame,int w,int h);
    bool drawCursor(retro::gl::Canvas &canvas);
    unsigned overlay()const{return active?texture:0;}
};
catalog::Image traceTrim(const catalog::Image &image);
catalog::Image enlargeIcon(const catalog::Image &image,bool lettering=false);
catalog::Image thumbnail(const catalog::Image &shape,const catalog::Image &art);
catalog::Image fitted(const catalog::Image &shape,const catalog::Image &original,
                      const catalog::Image &art);
catalog::Image framed(const catalog::Image &photo,const captains::Crop &part,int w,int h,int k);
// folder/name.png as premultiplied BGRA, only if it is a multiple of original.
catalog::Image remaster(const std::filesystem::path &folder,const std::string &name,
                        const catalog::Image &original);
}
