#pragma once
#include "catalog.hpp"
#include "pause.hpp"
#include <cstdio>
#include <filesystem>
#include <png.h>

namespace hud {
// Straight BGRA, or an empty image if the file is missing or unreadable.
inline catalog::Image readPNG(const std::filesystem::path &path){
    catalog::Image out{0,0,{}};
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    if(png_image_begin_read_from_file(&image,path.c_str())&&
       image.width<=4096&&image.height<=4096){
        image.format=PNG_FORMAT_BGRA;
        std::vector<uint32_t> pixels(image.width*image.height);
        if(png_image_finish_read(&image,nullptr,pixels.data(),0,nullptr))
            out={int(image.width),int(image.height),std::move(pixels)};
    }
    png_image_free(&image);
    return out;
}
// Optional private remasters of the full screen pictures. NAME.png is shown
// wherever the 800x600 menu surface still holds the pixels of NAME.src.png,
// so dialogs, text and animations keep drawing over it. Both files stay out
// of the source tree.
class Plates {
public:
    struct Plate {
        std::string name;
        std::vector<uint16_t> source; // 800x600 RGB565
        std::vector<unsigned> lit;    // Sampled pixels that tell pictures apart.
        catalog::Image art;           // Straight BGRA
    };
    void load(const std::filesystem::path &folder){
        std::error_code error;
        for(auto &entry:std::filesystem::directory_iterator(folder,error)){
            const auto file=entry.path().filename().string();
            const auto end=file.rfind(".src.png");
            if(end==std::string::npos||end+8!=file.size())continue;
            const auto name=file.substr(0,end);
            auto source=readPNG(entry.path()),art=readPNG(folder/(name+".png"));
            if(source.w!=800||source.h!=600||art.w<800||art.w*3!=art.h*4){
                std::fprintf(stderr,"HD screen ignored: %s\n",name.c_str());
                continue;
            }
            std::vector<uint16_t> colors;
            colors.reserve(source.pixels.size());
            for(auto c:source.pixels)colors.push_back(((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31));
            add(name,std::move(colors),std::move(art));
        }
    }
    void add(std::string name,std::vector<uint16_t> source,catalog::Image art){
        catalog::require(source.size()==800*600);
        Plate plate{std::move(name),std::move(source),{},std::move(art)};
        // Black sky matches almost any screen, so only lit pixels vote.
        for(unsigned y=0;y<600;y+=2)for(unsigned x=0;x<800;x+=2){
            auto c=plate.source[y*800+x];
            if((c>>11)+(((c>>5)&63)>>1)+(c&31)>=12)plate.lit.push_back(y*800+x);
        }
        plates.push_back(std::move(plate));
    }
    const Plate &operator[](int i)const{return plates.at(i);}
    size_t size()const{return plates.size();}
    // A dialog can hide much of a picture. A third of its lit pixels is enough
    // to tell it from every other screen.
    int match(const std::vector<uint16_t> &frame)const{
        int best=-1;
        double score=.35;
        if(frame.size()!=800*600)return best;
        for(size_t i=0;i<plates.size();++i){
            const auto &p=plates[i];
            if(p.lit.size()<200)continue;
            size_t equal=0;
            for(auto at:p.lit)equal+=frame[at]==p.source[at];
            double value=double(equal)/p.lit.size();
            if(value>score){score=value;best=int(i);}
        }
        return best;
    }
    // Premultiplied BGRA menu layer with holes where the picture shows. Dialogs
    // keep every pixel, including those that happen to share its color.
    void cut(const std::vector<uint16_t> &frame,int plate,const std::vector<Rect> &dialogs,
             std::vector<uint32_t> &out)const{
        const auto &source=plates.at(plate).source;
        catalog::require(frame.size()==source.size());
        out.resize(frame.size());
        for(size_t i=0;i<frame.size();++i){
            unsigned c=frame[i];
            out[i]=c==source[i]?0:0xff000000u|(((c>>11)*255+15)/31<<16)|
                   ((((c>>5)&63)*255+31)/63<<8)|(((c&31)*255+15)/31);
        }
        for(auto &r:dialogs)for(int y=r.y;y<r.y+r.h;++y)for(int x=r.x;x<r.x+r.w;++x){
            size_t i=y*800+x;
            if(out[i])continue;
            unsigned c=frame[i];
            out[i]=0xff000000u|(((c>>11)*255+15)/31<<16)|((((c>>5)&63)*255+31)/63<<8)|
                   (((c&31)*255+15)/31);
        }
    }

private:
    std::vector<Plate> plates;
};
}
