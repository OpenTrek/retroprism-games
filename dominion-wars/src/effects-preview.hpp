#pragma once
#include "catalog.hpp"
#include "badlands.hpp"
#include "visual/gl.hpp"

#include <unordered_map>

namespace preview {
// The viewer and the mission share the same archive frames and shaders.
using ShieldFrames=std::unordered_map<std::string,int>;
struct Area {
    int x,y,width,height;
    float depth;
};
class Effects {
    unsigned shader=0,plasma=0,columns=0,vao=0,clouds=0,shields=0;
    std::vector<unsigned> textures;
    std::vector<retro::gl::Point> points;
    std::vector<catalog::Part> parts;
    void sky(float seconds,float divider,const badlands::Camera &camera,bool mission);
    void pass(bool dominion,float seconds,float divider,float x,float y,const Area *area,
              const float *shell=nullptr,unsigned flags=0);
public:
    Effects(const retro::gl::Context &context,const catalog::Archive &archive,ShieldFrames *mission=nullptr);
    void storm(const Area &area,float seconds,const badlands::Camera &camera,unsigned depthTexture);
    static constexpr unsigned shellTriangles=64*32*2;
    void shell(const float *matrix,unsigned flags,bool dominion,float age);
    void wave(const Area &area,bool dominion,float age,float x,float y);
    ~Effects();
    Effects(const Effects&)=delete;
    Effects &operator=(const Effects&)=delete;
    void draw(retro::gl::Canvas &canvas,bool shield,bool dominion,float seconds,
              float divider,float hitX,float hitY,const badlands::Flight &flight);
};
}
