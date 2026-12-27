#include "hud.hpp"
#include "artwork.hpp"
#include <cairo.h>

namespace hud {
void expandTextLayer(const std::vector<uint16_t> &source,std::vector<uint32_t> &pixels){
    static const auto palette=[]{
        std::array<uint32_t,65536> colors{};
        for(unsigned c=1;c<colors.size();++c)
            colors[c]=0xff000000u|((c>>11)*255/31)|((((c>>5)&63)*255/63)<<8)|((c&31)*255/31<<16);
        return colors;
    }();
    pixels.resize(source.size());
    std::transform(source.begin(),source.end(),pixels.begin(),[](uint16_t c){return palette[c];});
}

catalog::Image lettering(const std::vector<uint16_t> &source,int w,int h,bool keyed){
    catalog::require(w>0&&w<=320&&h>0&&h<=256&&source.size()==size_t(w*h));
    catalog::Image original{w,h,{}};
    original.pixels.reserve(source.size());
    for(unsigned c:source){
        unsigned color=0xff000000u|(((c>>11)*255/31)<<16)|
                       ((((c>>5)&63)*255/63)<<8)|((c&31)*255/31);
        original.pixels.push_back(keyed&&!c?0:color);
    }
    // The 3x grid has a sample at every original pixel center. Only the
    // intermediate samples are interpolated, preserving stroke positions.
    return enlargeIcon(original,true);
}

// Only redraw the unlettered end caps. Labeled controls go through the
// original sprite pipeline so their artwork and text stay registered.
enum class Shape { Speed, Tip };
struct Button {
    std::string_view key;
    Shape shape;
    unsigned fill;
};
constexpr Button buttons[]={
    {"64x32-0ae00bd7fe9209411954fe6f741e169c71fa05de8622e27c6d76651659a9fbec",Shape::Speed,0x8b8b20},
    {"64x32-52c07370aa288e4b41edeaf841ad8f52a1345d88ab1ee20a75037ebee56152bc",Shape::Speed,0x83c5de},
    {"64x32-08606296797bdf884863a6e6780c3b1d2d8bf11937188669b63de76f0223b509",Shape::Speed,0x4a738b},
    {"64x32-c536725600c1f87ebc531f7cc0e51adbf21d6961c7074e796c9b8c727182e0fd",Shape::Speed,0x830008},
    {"64x32-55761fe677dfa24af6d38423e33c1f2cc6068ce4eff8f56a7415869c4e89d9f8",Shape::Tip,0x10945a},
    {"64x32-a0725c53c323316063edbbc200688312f0619a4dfc1d8c5a8010958649171e2f",Shape::Tip,0xf6ff41},
    {"64x32-5f175398d87468e264cce1f980fc2ca961706e9d64c30b51be67e984acd498d8",Shape::Tip,0x830008}
};
static void color(cairo_t *cr,unsigned c){
    cairo_set_source_rgb(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.);
}
bool button(std::string_view key,std::vector<uint32_t> &pixels,int &w,int &h){
    auto b=std::find_if(std::begin(buttons),std::end(buttons),[&](auto &item){return item.key==key;});
    if(b==std::end(buttons)||w!=64||h!=32||pixels.size()!=size_t(w*h))return false;
    constexpr double pi=3.141592653589793;
    const int scale=3;
    auto surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w*scale,h*scale);
    auto cr=cairo_create(surface);
    cairo_scale(cr,scale,scale);
    auto cap=[&](double x,double width,double height,bool right,unsigned fill){
        double r=height*.5;
        color(cr,fill);
        if(right){
            cairo_move_to(cr,x,0);
            cairo_arc(cr,x+width-r,r,r,-pi/2,pi/2);
            cairo_line_to(cr,x,height);
        }else{
            cairo_move_to(cr,x+width,height);
            cairo_arc(cr,x+r,r,r,pi/2,3*pi/2);
            cairo_line_to(cr,x+width,0);
        }
        cairo_close_path(cr);
        cairo_fill(cr);
    };
    switch(b->shape){
    case Shape::Speed: cap(.5,37,16,false,b->fill);break;
    case Shape::Tip: cap(39,8,16,true,b->fill);break;
    }
    cairo_surface_flush(surface);
    bool ok=cairo_status(cr)==CAIRO_STATUS_SUCCESS;
    if(ok){
        w*=scale;h*=scale;
        pixels.resize(w*h);
        auto src=cairo_image_surface_get_data(surface);
        // Convert little-endian Cairo BGRA to the renderer's straight RGBA8.
        for(int i=0;i<w*h;++i,src+=4){
            unsigned a=src[3];
            pixels[i]=a?(a<<24)|(src[0]*255u/a<<16)|(src[1]*255u/a<<8)|(src[2]*255u/a):0;
        }
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return ok;
}

}
