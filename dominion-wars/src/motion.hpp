#pragma once
#include "catalog.hpp"
#include <array>

namespace hud {
struct PointerMask {
    static constexpr int side=22;
    std::array<uint16_t,side*side> ink{};
    int x=-1,y=-1;
    bool covers(int u,int v)const{
        return x>=0&&u>=x&&u<x+side&&v>=y&&v<y+side&&ink[(v-y)*side+u-x];
    }
    bool locate(const std::vector<uint16_t> &src){
        x=y=-1;
        if(src.size()!=800*600)return false;
        auto first=std::find_if(ink.begin(),ink.end(),[](auto v){return v!=0;});
        if(first==ink.end())return false;
        int k=int(first-ink.begin());
        for(auto p=src.begin();(p=std::find(p,src.end(),*first))!=src.end();++p){
            int u=int(p-src.begin())%800-k%side,v=int(p-src.begin())/800-k/side;
            if(u<0||v<0||u+side>800||v+side>600)continue;
            int j=k;
            for(;j<side*side;++j)
                if(ink[j]&&ink[j]!=src[(v+j/side)*800+u+j%side])break;
            if(j==side*side){x=u;y=v;return true;}
        }
        return false;
    }
};

// Measured extents of the six 180 x 100 title sequences. Multiplayer has
// one extra held frame and ends with a flash instead of a transparent cel.
struct TitlePose {double width,height,lift,face,rim;};
inline TitlePose titlePose(size_t row,int phase){
    constexpr double wide[]={1.17,1.14,1.09,1.12,1.46,1.44};
    constexpr double high[]={.82,.82,.90,.84,.68,.70};
    constexpr double shift[]={1.25,1.15,0.,.15,0.,0.};
    constexpr double growth[]={0,0,.12,.23,.36,.5,.63,.75,.84,.91,.96,.99,1};
    constexpr double collapse[]={1,.96,.85,.66,.45};
    constexpr double intensity[]={1,.89,.72,.49,.28};
    catalog::require(row<std::size(wide)&&phase>=0&&phase<35);
    int step=std::max(0,phase-(row==2?26:25));
    if(step>=5)return {};
    double t=growth[std::min(phase,12)];
    return {(1+(wide[row]-1)*t)*collapse[step],
            (1+(high[row]-1)*t)*collapse[step],shift[row]*t,
            std::clamp((13.-phase)/11.,0.,1.),intensity[step]};
}

// A title is already composited with the starfield and software cursor when
// it reaches the renderer. Match the guest frame, never advance a local clock.
class TitleTrack {
public:
    static constexpr int width=180,height=100,left=320;
    struct Frame {
        std::vector<uint16_t> pixels;
        std::array<unsigned,48> probes{};
    };
    int top=0;
    std::vector<Frame> frames;
    void add(std::vector<uint16_t> pixels){
        catalog::require(pixels.size()==width*height);
        std::vector<unsigned> ink;
        for(unsigned k=0;k<pixels.size();++k)if(pixels[k])ink.push_back(k);
        Frame f{std::move(pixels)};
        if(!ink.empty())for(size_t i=0;i<f.probes.size();++i)
            f.probes[i]=ink[i*ink.size()/f.probes.size()];
        frames.push_back(std::move(f));
    }
    // Check the sprite mask, ignoring only a verified software pointer.
    // The surrounding starfield and adjacent animation margins are transparent.
    int detect(const std::vector<uint16_t> &src,const PointerMask &pointer)const{
        if(src.size()!=800*600||top<0||top>500)return -1;
        for(size_t i=0;i<frames.size();++i){
            auto &f=frames[i];
            if(!f.pixels[f.probes[0]])continue; // blank final frame
            auto matches=[&](unsigned k){
                int u=left+k%width,v=top+k/width;
                return src[v*800+u]==f.pixels[k]||pointer.covers(u,v);
            };
            if(!std::all_of(f.probes.begin(),f.probes.end(),matches))continue;
            unsigned k=0;
            for(;k<f.pixels.size();++k)if(f.pixels[k]&&!matches(k))break;
            if(k==f.pixels.size())return int(i);
        }
        return -1;
    }
    void restore(std::vector<uint16_t> &src,const std::vector<uint16_t> &sky,int index)const{
        const auto &pixels=frames.at(index).pixels;
        for(int j=0;j<height;++j)for(int u=0;u<width;++u){
            int at=(top+j)*800+left+u;
            if(pixels[j*width+u])src[at]=sky[at];
        }
    }
};
}
