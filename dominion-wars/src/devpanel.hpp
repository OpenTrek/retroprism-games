#pragma once
#include "protocol.h"
#include "visual/gl.hpp"
#include "visual/i18n.hpp"
#include <SDL.h>
#include <cairo.h>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <algorithm>
#include <array>
#include <string>

// Development panel (DW_DEV): F4 lists the campaign missions and asks the game
// to jump to one of them.
namespace dw {
class DevPanel {
    static constexpr int W=520,H=520,Top=116,Row=33,Column=244,Left=12,Gap=8;
    bool opened=false,dirty=true;
    int side=0,mission=0;             // Highlighted entry.
    int currentSide=0,currentMission=0;
    std::array<bool,SDL_NUM_SCANCODES> captured{};
    unsigned capturedButtons=0;
    int left=0,top=0,screenW=W,screenH=H; // Placement of the last drawn panel.
    cairo_surface_t *surface=nullptr;
    cairo_t *cr=nullptr;
    GLuint texture=0;

    bool entry(SDL_Window *window,int x,int y,int &s,int &m)const{
        int w,h;
        SDL_GetWindowSize(window,&w,&h);
        x=x*screenW/std::max(1,w)-left-Left;
        y=y*screenH/std::max(1,h)-top-Top;
        if(x<0||y<0||x%(Column+Gap)>=Column)return false;
        s=x/(Column+Gap);m=y/Row;
        return s<CampaignSides&&m<CampaignMissions;
    }
    bool jump(Input &request){
        request={DevJump,side,mission,0};
        opened=false;
        return true;
    }
    void box(int x,int y,int w,int h,unsigned c,double a=1){
        cairo_set_source_rgba(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.,a);
        cairo_rectangle(cr,x,y,w,h);
        cairo_fill(cr);
    }
    void label(int x,int y,const std::string &str,int size,unsigned c,bool right=false){
        cairo_set_source_rgb(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.);
        cairo_set_font_size(cr,size);
        cairo_text_extents_t bounds;
        cairo_text_extents(cr,str.c_str(),&bounds);
        cairo_move_to(cr,right?x-bounds.x_advance:x,y);
        cairo_show_text(cr,str.c_str());
    }
    void label(int x,int y,retro::i18n::Id id,unsigned c,bool right=false){
        label(x,y,retro::i18n::text(id),retro::i18n::entries[id].size,c,right);
    }
    void paint(){
        namespace i18n=retro::i18n;
        constexpr unsigned white=0xf1f5f9,muted=0x8aa0b8,gold=0xf2c14e,cyan=0x58d6e8;
        cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
        box(0,0,W,H,0x081322,.96);
        cairo_set_operator(cr,CAIRO_OPERATOR_OVER);
        box(0,0,W,3,gold);
        label(24,34,i18n::DevHeader,gold);
        label(W-48,34,"F4",15,gold);
        label(24,70,i18n::DevTitle,white);
        label(Left+14,Top-12,i18n::Federation,cyan);
        label(Left+Column+Gap+14,Top-12,i18n::Dominion,cyan);
        for(int s=0;s<CampaignSides;++s)for(int m=0;m<CampaignMissions;++m){
            const int x=Left+s*(Column+Gap),y=Top+m*Row;
            const bool picked=s==side&&m==mission;
            box(x,y,Column,Row-3,picked?0x24435b:0x102338);
            if(picked)box(x,y,4,Row-3,gold);
            label(x+14,y+21,i18n::text(i18n::Mission,std::to_string(m+1)),i18n::entries[i18n::Mission].size,white);
            if(s==currentSide&&m==currentMission)label(x+Column-14,y+21,i18n::Current,gold,true);
        }
        label(24,464,i18n::DevKeys,white);
        label(24,494,i18n::DevNote,muted);
        cairo_surface_flush(surface);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,W,H,GL_BGRA,GL_UNSIGNED_BYTE,
                        cairo_image_surface_get_data(surface));
    }
public:
    DevPanel()=default;
    DevPanel(const DevPanel&)=delete;
    DevPanel &operator=(const DevPanel&)=delete;
    ~DevPanel(){
        if(texture)glDeleteTextures(1,&texture);
        if(cr)cairo_destroy(cr);
        if(surface)cairo_surface_destroy(surface);
    }
    bool open()const{return opened;}
    // Campaign position reported by the game with each frame.
    void current(int s,int m){
        if(s==currentSide&&m==currentMission)return;
        currentSide=s;currentMission=m;dirty=true;
    }
    // True when the event belongs to the panel. request.type is set for a jump.
    bool handle(SDL_Window *window,const SDL_Event &e,Input &request){
        request={};
        if(e.type==SDL_KEYDOWN||e.type==SDL_KEYUP){
            const auto key=e.key.keysym.sym;
            bool &mine=captured[e.key.keysym.scancode];
            // Releases follow their press, even if the panel closed in between.
            if(e.type==SDL_KEYUP){const bool was=mine;mine=false;return was;}
            if(key==SDLK_F12||(!opened&&key!=SDLK_F4))return false;
            mine=true;
            dirty=true;
            if(key==SDLK_F4&&!e.key.repeat){
                opened=!opened;
                if(opened&&currentSide>=0&&currentSide<CampaignSides&&
                   currentMission>=0&&currentMission<CampaignMissions){
                    side=currentSide;mission=currentMission;
                }
            }else if(key==SDLK_ESCAPE)opened=false;
            else if(key==SDLK_UP)mission=(mission+CampaignMissions-1)%CampaignMissions;
            else if(key==SDLK_DOWN)mission=(mission+1)%CampaignMissions;
            else if(key==SDLK_LEFT||key==SDLK_RIGHT)side=(side+1)%CampaignSides;
            else if((key==SDLK_RETURN||key==SDLK_KP_ENTER)&&!e.key.repeat)jump(request);
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONUP){
            const unsigned bit=SDL_BUTTON(e.button.button);
            const bool was=capturedButtons&bit;
            capturedButtons&=~bit;
            return was;
        }
        if(!opened)return false;
        if(e.type==SDL_MOUSEBUTTONDOWN){
            capturedButtons|=SDL_BUTTON(e.button.button);
            int s,m;
            if(e.button.button==SDL_BUTTON_LEFT&&entry(window,e.button.x,e.button.y,s,m)){
                side=s;mission=m;dirty=true;
                jump(request);
            }
            return true;
        }
        if(e.type==SDL_MOUSEMOTION){
            int s,m;
            if(entry(window,e.motion.x,e.motion.y,s,m)&&(s!=side||m!=mission)){
                side=s;mission=m;dirty=true;
            }
            return false; // The game still tracks its pointer.
        }
        return false;
    }
    void draw(retro::gl::Canvas &canvas,int width,int height){
        if(!opened)return;
        if(!surface){
            surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,W,H);
            cr=cairo_create(surface);
            cairo_select_font_face(cr,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
            glGenTextures(1,&texture);
            glBindTexture(GL_TEXTURE_2D,texture);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,W,H,0,GL_BGRA,GL_UNSIGNED_BYTE,nullptr);
        }
        if(dirty){paint();dirty=false;}
        screenW=width;screenH=height;
        left=(width-W)/2;top=(height-H)/2;
        static const retro::gl::Point quad[]={
            {0,0,0,1,~0u,0,0,0},{1,0,0,1,~0u,0,1,0},{1,1,0,1,~0u,0,1,1},
            {0,0,0,1,~0u,0,0,0},{1,1,0,1,~0u,0,1,1},{0,1,0,1,~0u,0,0,1}};
        glDisable(GL_SCISSOR_TEST);
        glViewport(left,height-top-H,W,H);
        canvas.begin(quad,6,1,1);
        canvas.draw(0,6,texture,retro::gl::Premultiplied|retro::gl::ClampU|retro::gl::ClampV);
    }
};
}
