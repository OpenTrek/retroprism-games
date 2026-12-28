#pragma once
#include "catalog.hpp"

// A paused mission stops sending the 3D scene: the game composites its own
// low resolution picture and the dialog into the 800x600 menu surface. These
// helpers find the dialog windows and decide whether the last mission frame
// still belongs behind them.
namespace hud {
struct Rect {int x,y,w,h;};

class Dialogs {
public:
    static constexpr int width=100,height=32;
    using Piece=std::vector<uint16_t>; // width x height, RGB565

    // Every window of the common dialog kit shares these three corners.
    void prepare(const catalog::Archive &archive){
        const auto palette=archive.resource(0,8,15);
        auto load=[&](int index){
            const auto b=archive.resource(0,index,19);
            catalog::require(b.read<uint16_t>(10)==width&&b.read<uint16_t>(12)==height&&
                             b.size()==24+size_t(width*height));
            Piece piece;
            piece.reserve(width*height);
            for(size_t k=24;k<b.size();++k){
                size_t c=6+3*b[k];
                piece.push_back(((palette.at(c)>>3)<<11)|((palette.at(c+1)>>2)<<5)|(palette.at(c+2)>>3));
            }
            return piece;
        };
        set(load(9),load(11),load(12));
    }
    void set(Piece topLeft,Piece topRight,Piece bottomLeft){
        left=std::move(topLeft);right=std::move(topRight);base=std::move(bottomLeft);
    }
    // The progress box is the one window the game opens at this position.
    // It comes before every restart or saved game, whose ships must not
    // inherit the scars of the mission left behind.
    static bool loading(const std::vector<Rect> &found){
        return std::any_of(found.begin(),found.end(),[](const Rect &r){
            return r.x==200&&r.y==245&&r.w==400;
        });
    }
    std::vector<Rect> find(const std::vector<uint16_t> &frame)const{
        std::vector<Rect> found;
        if(left.empty()||frame.size()!=800*600)return found;
        for(int y=0;y+2*height<=600;++y)for(int x=0;x+2*width<=800;++x){
            if(!corner(frame,left,x,y))continue;
            int end=x+width;
            while(end+width<=800&&!corner(frame,right,end,y))++end;
            if(end+width>800)continue;
            int foot=y+height;
            // The side tiles and buttons cover part of the lower corner, but
            // its last row always stays visible.
            while(foot+height<=600&&!bar(frame,x,foot))++foot;
            if(foot+height>600)continue;
            found.push_back({x,y,end+width-x,foot+height-y});
            x=end+width-1;
        }
        return found;
    }

private:
    Piece left,right,base;
    // A pointer covers at most 22x22 pixels, so three quarters must agree.
    // Probes reject almost every position before the full comparison.
    static bool corner(const std::vector<uint16_t> &frame,const Piece &piece,int x,int y){
        static constexpr int probes[][2]={{1,8},{2,20},{3,28},{20,1},{35,2},{50,1},{65,2},{80,1},{95,2}};
        int hits=0;
        for(auto &p:probes){
            // The right corner keeps its side bar in the last columns.
            int u=p[0],v=p[1];
            if(frame[(y+v)*800+x+u]==piece[v*width+u])++hits;
        }
        if(hits<6)return false;
        int equal=0;
        for(int v=0;v<height;++v)for(int u=0;u<width;++u)
            equal+=frame[(y+v)*800+x+u]==piece[v*width+u];
        return equal*4>=width*height*3;
    }
    bool bar(const std::vector<uint16_t> &frame,int x,int y)const{
        int equal=0;
        constexpr int last=height-1;
        for(int u=0;u<width;++u)equal+=frame[(y+last)*800+x+u]==base[last*width+u];
        return equal*4>=width*3;
    }
};

// Armed by each mission frame. The first menu with a dialog afterwards fixes
// the reference picture. A later menu holds the mission frame only if the
// pixels around its dialogs still match, so other screens keep their own.
// The Badlands clouds keep moving behind a paused menu. The combat HUD does
// not, so its outlines are enough to recognize the same mission.
class PauseHold {
public:
    void mission(){armed=true;shown=false;reference.clear();}
    bool active()const{return shown;}
    const std::vector<Rect> &dialogs()const{return current;}
    bool menu(const std::vector<uint16_t> &frame,const std::vector<Rect> &found){
        shown=false;
        if(found.empty()||frame.size()!=800*600){armed=false;return false;}
        if(reference.empty()){
            if(!armed)return false;
            armed=false;
            reference=frame;
            covered=current=found;
            return shown=true;
        }
        auto areas=covered;
        areas.insert(areas.end(),found.begin(),found.end());
        size_t total=0,equal=0,panel=0,detail=0,same=0;
        for(int y=0;y<600;++y)for(int x=0;x<800;++x){
            if(std::any_of(areas.begin(),areas.end(),[&](const Rect &r){
                return x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;
            }))continue;
            const auto now=frame[y*800+x],before=reference[y*800+x];
            ++total;
            equal+=now==before;
            if(y<panelTop)continue;
            ++panel;
            if(!x||before==reference[y*800+x-1])continue;
            ++detail;
            same+=now==before;
        }
        const bool still=equal*50>=total*49;
        // Flat areas can agree between unrelated screens and prove nothing.
        const bool hud=detail*8>=panel&&detail>0&&same*20>=detail*19;
        if(!still&&!hud)return false;
        current=found;
        return shown=true;
    }
    // Erase everything the held mission frame replaces.
    void clip(std::vector<uint16_t> &frame)const{
        if(frame.size()!=800*600)return;
        std::vector<uint16_t> out(frame.size());
        for(auto &r:current)for(int y=r.y;y<r.y+r.h;++y)
            std::copy_n(frame.begin()+y*800+r.x,r.w,out.begin()+y*800+r.x);
        frame.swap(out);
    }

private:
    static constexpr int panelTop=420; // radar, ship status and command wheel
    bool armed=false,shown=false;
    std::vector<uint16_t> reference;
    std::vector<Rect> covered,current;
};
}
