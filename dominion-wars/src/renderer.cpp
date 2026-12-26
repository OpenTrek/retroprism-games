#include "protocol.h"
#include "visual/gl.hpp"
#include "visual/mods.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <sys/socket.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <stdexcept>
#include <unordered_map>
#include <memory>

using retro::gl::Point;
constexpr int W=1920,H=1080;
static_assert(sizeof(Point)==32 && sizeof(Packet)==36);
static void reply(const void *data, size_t size){
    if(send(0,data,size,MSG_NOSIGNAL)!=ssize_t(size))throw std::runtime_error("socket");
}
static void readData(void *dest, size_t size){
    if(fread(dest,1,size,stdin)!=size)throw std::runtime_error("frame incompleto");
}
static int keyCode(int key){
    if(key>='a'&&key<='z')return key-32;
    if(key>=SDLK_F1 && key<=SDLK_F12)return 112+key-SDLK_F1;
    switch(key){
    case SDLK_LSHIFT:case SDLK_RSHIFT:return 16;
    case SDLK_RCTRL:case SDLK_LCTRL:return 17;
    case SDLK_RALT:case SDLK_LALT:return 18;
    case SDLK_LEFT:return 37;case SDLK_UP:return 38;
    case SDLK_RIGHT:return 39;case SDLK_DOWN:return 40;
    case SDLK_DELETE:return 46;
    default:return key<128?key:0;
    }
}
struct Draw {Packet cmd;unsigned offset,texture;};

static void input(SDL_Window *win,bool mission,bool &filter){
    int w,h;
    SDL_GetWindowSize(win,&w,&h);
    SDL_Event e;
    Input batch[128];
    uint32_t n=0;
    while(n<128 && SDL_PollEvent(&e)){
        if(e.type==SDL_QUIT)batch[n++]={18,0,0,0};
        if(e.type==SDL_KEYDOWN||e.type==SDL_KEYUP){
            int key=keyCode(e.key.keysym.sym);
            if(key==112){
                if(e.type==SDL_KEYDOWN&&!e.key.repeat){
                    filter=!filter;
                    fprintf(stderr,"Filtro 3D %s\n",filter?"activo":"inactivo");
                }
                continue;
            }
            if(key)batch[n++]={e.type==SDL_KEYDOWN?256:257,key,SDL_GetScancodeFromKey(e.key.keysym.sym),0};
        }
        if(e.type==SDL_MOUSEMOTION||e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){
            bool motion=e.type==SDL_MOUSEMOTION;
            int x=motion?e.motion.x:e.button.x, y=motion?e.motion.y:e.button.y;
            int type=512,key=0;
            if(!motion){
                if(e.button.button!=1&&e.button.button!=3)continue;
                key=e.button.button==1?1:2;
                type=(key==1?513:516)+(e.type==SDL_MOUSEBUTTONUP);
            }
            y=std::clamp(y*600/std::max(1,h),0,599);
            bool world=mission&&y<430;
            x=std::clamp(int((float(x)/std::max(1,w)-.5f)*(world?800:1066.667f)+400),0,799);
            if(motion&&n&&batch[n-1].type==512)--n;
            batch[n++]={type,key,x,y};
        }
    }
    reply(&n,sizeof(n));
    if(n)reply(batch,n*sizeof(Input));
}
static void region(int x,int y,int w,int h,bool world){
    int left=world?0:240;
    int width=world?1920:1440;
    glViewport(left,0,width,H);
    int low=H-std::lround((y+h)*1.8);
    glScissor(left+x*width/800,low,(x+w)*width/800-x*width/800,H-std::lround(y*1.8)-low);
}
static void run(SDL_Window *win){
    int ceiling=getenv("DW_GL33")?33:46;
    retro::gl::Context ctx(win,ceiling);
    retro::gl::Canvas canvas(ctx);
    int w,h;
    SDL_GL_GetDrawableSize(win,&w,&h);
    if(w!=W||h!=H)throw std::runtime_error("El framebuffer debe medir 1920x1080");
    SDL_GL_SetSwapInterval(0);
    fprintf(stderr,"RetroPrism GL %s (%d) %s %dx%d\n",glGetString(GL_VERSION),ctx.version,ctx.device.c_str(),w,h);
    bool filter=getenv("DW_DETAIL")!=nullptr;
    retro::Mods mods;
    int ready=1;
    reply(&ready,4);
    std::vector<Point> vertices;
    std::vector<Draw> draws;
    std::unordered_map<unsigned,GLuint> textures;
    std::vector<uint16_t> raw;
    std::vector<uint32_t> pixels;
    Packet p;
    unsigned frame=0;
    Uint64 start=0;
    auto capture=getenv("DW_CAPTURE");
    static const Point quad[]={{0,0,0,1,~0u,0,0,0},{800,0,0,1,~0u,0,1,0},{800,600,0,1,~0u,0,1,1},
                                {0,0,0,1,~0u,0,0,0},{800,600,0,1,~0u,0,1,1},{0,600,0,1,~0u,0,0,1}};
    while(fread(&p,sizeof(p),1,stdin)==1){
        if(p.op==MENU||p.op==UPLOAD){
            if(p.w<=0||p.h<=0||p.w>4096||p.h>4096)throw std::runtime_error("textura");
            raw.resize(p.w*p.h);
            readData(raw.data(),raw.size()*2);
            GLuint &tex=textures[p.id];
            if(!tex)glGenTextures(1,&tex);
            glBindTexture(GL_TEXTURE_2D,tex);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            if(p.op==MENU){
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,p.w,p.h,0,GL_RGB,GL_UNSIGNED_SHORT_5_6_5,raw.data());
                continue;
            }
            pixels.resize(raw.size());
            for(size_t i=0;i<raw.size();++i){
                unsigned c=raw[i],r=(c>>(p.flags?10:11))&31,g=(c>>5)&(p.flags?31:63),b=c&31;
                pixels[i]=(c==p.count?0:0xff000000)|(r*255/31)|((g*255/(p.flags?31:63))<<8)|((b*255/31)<<16);
            }
            if(p.id>1)mods.replace(pixels,p.w,p.h);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        }else if(p.op==DRAW||p.op==CLEAR){
            unsigned off=vertices.size();
            if(p.count>8192||off>4000000)throw std::runtime_error("geometría");
            if(p.op==DRAW){
                vertices.resize(off+p.count);
                readData(vertices.data()+off,p.count*sizeof(Point));
            }
            draws.push_back({p,off,p.op==DRAW&&p.id?textures.at(p.id):0});
        }else if(p.op==SWAP){

            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glClearColor(0,0,0,1);
            glClearDepth(1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glEnable(GL_SCISSOR_TEST);
            if(!p.flags){
                region(0,0,800,600,false);
                canvas.begin(quad,6,800,600);
                canvas.draw(0,6,textures.at(0),384);
                frame=0;
            }else{
                if(!frame)start=SDL_GetPerformanceCounter();
                ++frame;
                canvas.begin(vertices.data(),vertices.size(),800,600);
                for(const Draw &d:draws){
                    auto &c=d.cmd;
                    bool world=c.w==800 && c.h==446;
                    region(c.x,c.y,c.w,c.h,world);
                    if(c.op==CLEAR){
                        glDepthMask(GL_TRUE);
                        glClearDepth(c.depth);
                        glClearColor(((c.id>>16)&255)/255.f,((c.id>>8)&255)/255.f,(c.id&255)/255.f,1);
                        glClear((c.flags&1?GL_COLOR_BUFFER_BIT:0)|(c.flags&2?GL_DEPTH_BUFFER_BIT:0));
                    }else canvas.draw(d.offset,c.count,d.texture,c.flags | (filter&&world&&(c.flags&retro::gl::Depth)?retro::gl::Detail:0u));
                }
                canvas.begin(quad,6,800,600);
                region(0,0,800,414,true);
                canvas.draw(0,6,textures.at(1),384);
                region(0,414,800,186,false);
                canvas.draw(0,6,textures.at(1),384);
                if(frame%120==0){
                    double dt=double(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
                    fprintf(stderr,"Misión cuadro %u, %zu vértices, %zu lotes, %.1f FPS\n",frame,vertices.size(),draws.size(),frame/dt);
                }
            }

            if(capture&&(frame==100||frame==300)){
                std::vector<unsigned char> data(W*H*4);
                ctx.readBGRA(data.data(),W,H);
                auto s=SDL_CreateRGBSurfaceWithFormatFrom(data.data(),W,H,32,W*4,SDL_PIXELFORMAT_ARGB8888);
                auto file=std::string(capture)+std::to_string(frame)+".bmp";
                if(!s||SDL_SaveBMP(s,file.c_str()))throw std::runtime_error(SDL_GetError());
                SDL_FreeSurface(s);
            }
            if(auto err=glGetError()){fprintf(stderr,"GL error %x\n",err);throw std::runtime_error("GL");}
            SDL_GL_SwapWindow(win);
            input(win,p.flags,filter);
            draws.clear();vertices.clear();
        }else throw std::runtime_error("protocolo");
    }
}
int main(){
    if(SDL_Init(SDL_INIT_VIDEO))return 2;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    Uint32 flags=SDL_WINDOW_OPENGL|(getenv("DW_HIDDEN")?SDL_WINDOW_HIDDEN:SDL_WINDOW_BORDERLESS);
    auto win=SDL_CreateWindow("Dominion Wars | RetroPrism",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,flags);
    int rc=0;
    try{
        if(!win)throw std::runtime_error(SDL_GetError());
        run(win);
    }catch(const std::exception &e){fprintf(stderr,"OpenGL: %s\n",e.what());rc=1;}
    if(win)SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
