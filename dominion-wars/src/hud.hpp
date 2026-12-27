#pragma once
#include "catalog.hpp"
#include <string_view>
#include "visual/gl.hpp"
#include <array>

namespace hud {
// RGB565 with a zero color key, as sent by the mission text surface.
void expandTextLayer(const std::vector<uint16_t> &source,std::vector<uint32_t> &pixels);
bool button(std::string_view key,std::vector<uint32_t> &pixels,int &w,int &h);
// Expand original RGB565 lettering without converting it to characters.
// Zero is a color key only on transparent sprite layers.
catalog::Image lettering(const std::vector<uint16_t> &source,int width,int height,bool keyed);
struct Glyph {
    char code;
    int font,w,h,top,ax,ay,peak,probe;
    std::vector<uint8_t> mask;
    // One raster per subpixel origin in each of the two game viewports.
    struct Tile {int u,v,w,h;};
    std::array<Tile,50> tiles{};
};
struct Letter {
    const Glyph *glyph;
    int x,y;
    uint16_t color;
};
class Fonts {
    // Index by the neighbors of the first full-ink pixel. The source color
    // varies with the state of each control, but the coverage pattern does not.
    std::array<std::vector<Glyph>,256> index;
    std::vector<uint8_t> used;
    std::vector<Letter> matches;
    std::vector<uint16_t> previousMenu,cleanMenu;
    unsigned atlas=0;
    std::vector<retro::gl::Point> quads;
public:
    Fonts()=default;
    Fonts(const Fonts&)=delete;
    Fonts &operator=(const Fonts&)=delete;
    ~Fonts();
    void add(int font,const catalog::Bytes &data);
    void prepare(const catalog::Archive &archive);
    const std::vector<Letter>& extract(std::vector<uint16_t> &src,bool menu);
    void update(std::vector<uint16_t> &src,bool menu);
    unsigned draw(retro::gl::Canvas &canvas);
};
}
