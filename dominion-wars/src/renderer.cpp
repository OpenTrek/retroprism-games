#include "protocol.h"
#include "bink-video.hpp"
#include "frame-pacer.hpp"
#include "shields.hpp"
#include "sprites.hpp"
#include "backdrops.hpp"
#include "twin-hull.hpp"
#include "effects-preview.hpp"
#include "hud.hpp"
#include "artwork.hpp"
#include "pause.hpp"
#include "plates.hpp"
#include "planet-mesh.hpp"
#include "material.hpp"
#include "sabre-lights.hpp"
#include "sabre-hull.hpp"
#include "visual/icon.hpp"
#include "visual/overlay.hpp"
#include "devpanel.hpp"
#include "visual/gl.hpp"
#include "visual/post.hpp"
#include "visual/mods.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include "legacy.hpp"
#include "legacy-damage.hpp"
#include <sys/socket.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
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
// Local BOLT group 141. Keep the storm anchored to the original
// parallax layers, including rotations and the game's additive blend.
static int badlandsLayer(std::string_view key){
    constexpr std::string_view layers[]={
        "256x256-7c0fd981fe14e06d0bf674325960a7cc8e28446911373345247bdae96269c03d",
        "256x256-2bc05fcc22028554361455f36ecf39e8fd234de5a406f9288d07d577e78863f5",
        "256x256-307749793a12309e3c45cbb04aa6e632d896f23afcf4efa96de55ebd7de62b19",
        "256x256-7eaf38d6daed8479aeb70a2200702f12d95b836f0249b3a1fc17f874ab328065"
    };
    for(unsigned i=0;i<std::size(layers);++i)if(layers[i]==key)return i+1;
    return 0;
}
struct Draw {Packet cmd;unsigned offset,texture;retro::gl::Planet globe{};};

// QUANTUM sends no damage event. Accept a small additive sprite only
// where its center overlaps a solid triangle at a similar perspective depth.
static bool contact(const std::vector<Draw> &draws,const std::vector<Point> &v,
                    float x,float y,float z){
    for(const auto &d:draws){
        auto &c=d.cmd;
        if(c.op!=DRAW||c.w!=800||c.h!=446||!(c.flags&retro::gl::Depth)||
           (c.flags&(retro::gl::Add|retro::gl::AlphaAdd|retro::gl::Lines)))continue;
        for(unsigned i=0;i+2<c.count;i+=3){
            const Point *p=&v[d.offset+i];
            float ax=p[1].x-p->x,ay=p[1].y-p->y,bx=p[2].x-p->x,by=p[2].y-p->y;
            float det=ax*by-bx*ay;
            if(std::abs(det)<.0001f)continue;
            float u=((x-p->x)*by-(y-p->y)*bx)/det;
            float w=(ax*(y-p->y)-ay*(x-p->x))/det;
            if(u<0||w<0||u+w>1)continue;
            float depth=p->z+u*(p[1].z-p->z)+w*(p[2].z-p->z);
            if(std::abs(depth-z)<.12f*(1-z))return true;
        }
    }
    return false;
}
static void findFlash(retro::gl::PostProcess &post,const std::vector<Draw> &draws,
                      const std::vector<Point> &points){
    for(auto &d:draws){
        auto &c=d.cmd;
        if(c.op!=DRAW||c.w!=800||c.h!=446||!(c.flags&retro::gl::Add)||
           (c.flags&retro::gl::Lines)||c.count>96||c.count%6)continue;
        for(unsigned i=0;i<c.count;i+=6){
            float x=0,y=0,z=0;
            for(int j=0;j<6;j++){
                auto &p=points[d.offset+i+j];
                x+=p.x/6;y+=p.y/6;z+=p.z/6;
            }
            if(x>0&&x<800&&y>0&&y<446&&z>0&&z<1&&contact(draws,points,x,y,z)){
                post.flare(x*W/800,H-y*H/600,z);
                return;
            }
        }
    }
}

static void input(SDL_Window *win,bool mission,retro::Overlay &overlay,dw::DevPanel *dev,
                  uint32_t feedback){
    int w,h;
    SDL_GetWindowSize(win,&w,&h);
    SDL_Event e;
    Input batch[128];
    uint32_t n=0;
    while(n<128 && SDL_PollEvent(&e)){
        Input jump{};
        if(dev&&dev->handle(win,e,jump)){
            if(jump.type)batch[n++]=jump;
            continue;
        }
        if(overlay.handle(e))continue;
        if(e.type==SDL_QUIT)batch[n++]={18,0,0,0};
        if(e.type==SDL_KEYDOWN||e.type==SDL_KEYUP){
            int key=keyCode(e.key.keysym.sym);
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
    uint32_t header=n|feedback;
    reply(&header,sizeof(header));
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
    const char *preset=getenv("DW_HD_ALL");
    const bool allHD=preset&&std::string_view(preset)=="1";
    const auto mode=getenv("DW_HUD_HD");
    const bool hdUI=!mode||std::string_view(mode)!="0";
    // A session preset must not persist F1 changes over the user's modules.
    const unsigned modules=allHD?(retro::gl::Material|retro::gl::Post):
                           (getenv("DW_DETAIL")?retro::gl::Detail:0u);
    const unsigned initial=modules|(hdUI&&allHD?retro::Overlay::ClassicHUD:0u);
    retro::Overlay overlay(ctx,initial,getenv("DW_STATS"),allHD?nullptr:"dominion-wars",hdUI);
    std::unique_ptr<dw::DevPanel> dev;
    if(getenv("DW_DEV"))dev=std::make_unique<dw::DevPanel>();
    std::unique_ptr<retro::gl::PostProcess> post;
    legacy::Bloom fleetGlow;
    retro::Mods mods;
    orbit::Profiles profiles;
    hd::Library library(w,h);
    auto settings=planet::load();
    if(allHD){
        settings.mode=3;
        settings.effects=planet::all;
        settings.cloudLayer=true;
        for(auto *profile:{&profiles.moon,&profiles.earth}){
            profile->original=false;
            profile->preview.mask=orbit::available(ctx.version);
        }
        fprintf(stderr,"All HD session: modules %u, planet effects %u, orbital effects %u\n",
                modules,settings.effects,orbit::available(ctx.version));
    }
    struct Style {
        hull::Settings body;
        sabre::Settings lights;
        std::unique_ptr<hull::Model> ship;
        std::unique_ptr<legacy::Mesh> replacement;
        legacy::SectionDamage damage;
    };
    Style fleet[hd::Count];
    const bool legacyFleet=getenv("DW_LEGACY_FLEET")!=nullptr;
    for(int i=0;i<hd::Count;++i)if(hd::ship(i)&&hd::primary(i)==i){
        fleet[i].body=hull::Profile(hd::names[i]).saved.forSession(allHD);
        fleet[i].lights=sabre::Profile(hd::names[i]).saved;
        if(allHD)fleet[i].lights.mask=sabre::all;
    }
    combat::Battle battle;
    bool combatEnabled=!getenv("DW_COMBAT_DAMAGE")||std::string_view(getenv("DW_COMBAT_DAMAGE"))!="0";
    hud::Fonts fonts;
    hud::Artwork art;
    hud::Results results;
    bool showingResults=false;
    hud::Dialogs dialogs;
    hud::PauseHold hold;
    GLuint held=0; // Last mission frame, shown behind the pause dialogs.
    std::vector<const Draw*> pointers;
    hud::Plates plates;
    std::vector<GLuint> pictures;
    int plate=-1; // Private HD picture behind the current menu.
    if(hdUI){
        plates.load("ui-hd");
        pictures.assign(plates.size(),0);
    }
    std::unique_ptr<catalog::Archive> archive;
    try{archive=std::make_unique<catalog::Archive>("rs/bolts/ds9blt.blt");}
    catch(const std::exception &e){fprintf(stderr,"Archive unavailable: %s\n",e.what());}
    if(hdUI&&archive){
        try{art.prepare(*archive,"ui-hd");results.prepare(*archive);}
        catch(const std::exception &e){fprintf(stderr,"Incomplete UI catalog: %s\n",e.what());}
        try{fonts.prepare(*archive);}
        catch(const std::exception &e){fprintf(stderr,"Original bitmap text: %s\n",e.what());}
        try{dialogs.prepare(*archive);}
        catch(const std::exception &e){fprintf(stderr,"Original pause screens: %s\n",e.what());}
    }
    std::unordered_map<std::string,int> legacyDamageKeys;
    hull::Twins galorKeldon;
    if(archive)for(auto entry:catalog::ships){
        int i=hd::slotForGroup(entry.group);
        // The Keldon shares the sheets of the Galor, but not its hull.
        if(i<0||hd::groups[i]!=entry.group||(!fleet[i].body.mask&&(!legacyFleet||!std::ifstream(legacy::file(entry.group)))))continue;
        try{
            fleet[i].ship=std::make_unique<hull::Model>(*archive,entry);
            fleet[i].replacement=legacy::Mesh::load(ctx,fleet[i].ship->source);
            if(fleet[i].replacement){
                fprintf(stderr,"Legacy %s: %u triangles\n",hd::names[i],fleet[i].replacement->triangles());
                // Stock textures are swapped independently on the four sections.
                fleet[i].damage.match(fleet[i].replacement->surface());
                fleet[i].damage.add(fleet[i].ship->source,fleet[i].ship->source,0);
                for(unsigned stage=1;stage<=3;++stage){
                    auto damaged=archive->load(entry,{stage,stage,stage,stage});
                    fleet[i].damage.add(fleet[i].ship->source,damaged,stage);
                    for(auto &img:damaged.images)if(img.w>1)
                        legacyDamageKeys.emplace(retro::Mods::keyOf(img.pixels,img.w,img.h),i);
                }
            }
        }catch(const std::exception &e){
            fprintf(stderr,"%s hull unavailable: %s\n",hd::names[i],e.what());
            fleet[i].replacement.reset();
            fleet[i].ship.reset();
        }
    }
    if(archive&&fleet[hd::Galor].replacement)for(auto entry:catalog::ships)if(entry.group==39||entry.group==63)
        for(unsigned stage=0;stage<=3;++stage)
            galorKeldon.add(archive->load(entry,{stage,stage,stage,stage}),entry.group==63);
    std::unique_ptr<preview::Effects> fx;
    preview::ShieldFrames shieldFrames;
    if(archive)try{
        fx=std::make_unique<preview::Effects>(ctx,*archive,&shieldFrames);
    }catch(const std::exception &e){
        fprintf(stderr,"Mission effects unavailable: %s\n",e.what());
    }
    sprites::Table spriteKinds;
    if(archive)try{
        spriteKinds=sprites::load(*archive);
    }catch(const std::exception &e){
        fprintf(stderr,"HD combat sprites unavailable: %s\n",e.what());
    }
    archive.reset();
    std::unordered_map<GLuint,int> shipTextures,storm,shieldTextures,legacySheets;
    std::unordered_map<GLuint,sprites::Kind> combatSprites;
    std::unordered_set<GLuint> skies;
    std::unordered_map<GLuint,std::string> damageSheets;
    std::unordered_set<GLuint> sabreWarp;
    std::unordered_map<GLuint,int> materials;
    // Preload the first mission. The other packs would fill the memory of an
    // 8 GB card, so upload each one only when its atlas arrives.
    for(int i=0;i<hd::Count;++i){
        if((i==hd::Moon&&profiles.moon.original)||(i==hd::Earth&&profiles.earth.original))continue;
        auto &pack=library.pack[i];
        if(allHD)pack.mask=hd::all|(pack.prefer2K?hd::scaled:0u);
        if(i>=hd::Achilles)continue;
        if(!pack.mask||!pack.load(i))continue;
        // A private 4K source may exist without a prebuilt 2K companion.
        if(allHD&&!pack.prefer2K&&pack.available4K&&pack.proceduralSource.empty()&&pack.load4K(i,true))
            pack.mask|=hd::scaled;
    }
    bool orbital=profiles.active(ctx.version);
    const int planetMode=settings.mode;
    std::unordered_map<GLuint,int> planets;
    const auto &moon=library.pack[hd::Moon];
    std::unordered_set<GLuint> highClouds,originals;
    const unsigned layerFlags=retro::gl::ClampU|retro::gl::ClampV|(hdUI?retro::gl::Interface:0u);
    int ready=1;
    reply(&ready,4);
    std::vector<Point> vertices;
    std::vector<Draw> draws;
    std::unordered_map<unsigned,GLuint> textures;
    std::vector<uint16_t> raw,previousText;
    std::vector<uint32_t> pixels;
    badlands::Camera camera;
    bool inBadlands=false;
    Packet p;
    unsigned frame=0;
    Uint64 start=0;
    dw::FramePacer pacer;
    dw::VideoPlayer video;
    auto capture=getenv("DW_CAPTURE");
    bool firstCapture=getenv("DW_CAPTURE_FIRST")!=nullptr;
    static const Point quad[]={{0,0,0,1,~0u,0,0,0},{800,0,0,1,~0u,0,1,0},{800,600,0,1,~0u,0,1,1},
                                {0,0,0,1,~0u,0,0,0},{800,600,0,1,~0u,0,1,1},{0,600,0,1,~0u,0,0,1}};
    while(fread(&p,sizeof(p),1,stdin)==1){
        if(p.op==WORLD_CAMERA){
            WorldCamera source;
            readData(&source,sizeof source);
            camera.set(source);
        }else if(p.op==VIDEO_OPEN){
            if(!p.count||p.count>1024||p.w<=0||p.h<=0||p.w>4096||p.h>4096)throw std::runtime_error("video");
            std::string path(p.count,'\0');
            readData(path.data(),p.count);
            video.open(p.id,path,p.w,p.h,p.x,p.y,p.depth);
        }else if(p.op==VIDEO_CLOSE){
            video.close(p.id);
        }else if(p.op==SHIP_POSE){
            ShipPose pose;
            readData(&pose,sizeof pose);
            battle.get(p.id,p.flags).pose(pose);
        }else if(p.op==IMPACT){
            ImpactEvent hit;
            readData(&hit,sizeof hit);
            if(combatEnabled){
                auto &pending=battle.get(p.id,p.flags).pending;
                if(pending.size()<damage::Impacts::limit)pending.push_back(hit);
            }
        }else if(p.op==MENU||p.op==UPLOAD){
            if(p.w<=0||p.h<=0||p.w>4096||p.h>4096)throw std::runtime_error("textura");
            raw.resize(p.w*p.h);
            readData(raw.data(),raw.size()*2);
            // Texture 1 carries only the mission text layer. Identical input
            // keeps both the cleaned texture and the glyph quads valid.
            bool textLayer=p.op==UPLOAD&&p.id==1&&p.w==800&&p.h==600&&!p.flags&&!p.count;
            if(textLayer){
                if(previousText==raw)continue;
                previousText=raw;
            }else if(p.op==MENU||p.id==1)previousText.clear();
            bool report=hdUI&&p.op==MENU&&p.w==800&&p.h==600&&results.matches(raw);
            std::vector<hud::Rect> windows;
            bool paused=false;
            if(hdUI&&p.op==MENU){
                windows=dialogs.find(raw);
                if(hud::Dialogs::loading(windows)){
                    battle.ships.clear();
                    inBadlands=false;
                    frame=0;
                }
                paused=p.w==800&&p.h==600&&hold.menu(raw,windows);
                art.menu(raw,p.w,p.h);
                // Only the dialogs remain, so the old HUD lettering behind
                // them is not traced over the held mission frame.
                if(paused)hold.clip(raw);
            }
            if(hdUI&&(p.op==MENU||p.id==1))fonts.update(raw,p.op==MENU);
            GLuint &tex=textures[p.id];
            if(!tex)glGenTextures(1,&tex);
            glBindTexture(GL_TEXTURE_2D,tex);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            art.invalidate(tex);
            shipTextures.erase(tex);
            legacySheets.erase(tex);
            damageSheets.erase(tex);
            sabreWarp.erase(tex);
            storm.erase(tex);
            shieldTextures.erase(tex);
            combatSprites.erase(tex);
            skies.erase(tex);
            originals.erase(tex);
            materials.erase(tex);
            highClouds.erase(tex);
            planets.erase(tex);
            if(p.op==MENU){
                if(report){
                    if(!showingResults&&getenv("DW_UI_TRACE"))fprintf(stderr,"UI mission results 1440x1080\n");
                    auto &im=results.render(raw);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,im.w,im.h,0,GL_BGRA,GL_UNSIGNED_BYTE,im.pixels.data());
                    plate=-1;
                }else{
                    plate=!paused&&p.w==800&&p.h==600?plates.match(raw):-1;
                    if(plate<0)
                        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,p.w,p.h,0,GL_RGB,GL_UNSIGNED_SHORT_5_6_5,raw.data());
                    else{
                        plates.cut(raw,plate,windows,pixels);
                        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
                        if(!pictures[plate]){
                            const auto &im=plates[plate].art;
                            glGenTextures(1,&pictures[plate]);
                            glBindTexture(GL_TEXTURE_2D,pictures[plate]);
                            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,im.w,im.h,0,GL_BGRA,GL_UNSIGNED_BYTE,im.pixels.data());
                        }
                        if(getenv("DW_UI_TRACE"))fprintf(stderr,"UI HD screen %s\n",plates[plate].name.c_str());
                    }
                }
                showingResults=report;
                continue;
            }
            if(textLayer){
                hud::expandTextLayer(raw,pixels);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                continue;
            }
            pixels.resize(raw.size());
            for(size_t i=0;i<raw.size();++i){
                unsigned c=raw[i],r=(c>>(p.flags?10:11))&31,g=(c>>5)&(p.flags?31:63),b=c&31;
                pixels[i]=(c==p.count?0:0xff000000)|(r*255/31)|((g*255/(p.flags?31:63))<<8)|((b*255/31)<<16);
            }
            // Match the unmodified upload before PNG mods or HD bindings.
            if(p.id>1&&p.w==256&&p.h==256&&(profiles.moon.original||profiles.earth.original)){
                int group=planet::group(retro::Mods::keyOf(pixels,p.w,p.h));
                if(profiles.original(group)){
                    originals.insert(tex);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                    fprintf(stderr,"Archive texture group %d, original mode\n",group);
                    continue;
                }
            }
            std::string key;
            bool identify=allHD||legacyFleet||hdUI||!spriteKinds.empty()||(fx&&p.w==64&&p.h==64)||(p.w==p.h&&(p.w==128||p.w==256))||planetMode>=0||orbital||!settings.cloudLayer;
            bool overridePNG=p.id>1&&mods.replace(pixels,p.w,p.h,identify?&key:nullptr);
            if(hdUI&&!overridePNG&&!key.empty()&&!hud::button(key,pixels,p.w,p.h))
                art.upgrade(key,pixels,p.w,p.h,tex);
            if(!overridePNG){
                if(int layer=badlandsLayer(key))storm[tex]=layer;
                auto effect=spriteKinds.find(key);
                if(effect!=spriteKinds.end())combatSprites[tex]=effect->second;
                auto sprite=shieldFrames.find(key);
                if(sprite!=shieldFrames.end())shieldTextures[tex]=sprite->second;
            }
            if(allHD&&!overridePNG)if(auto sky=backdrops::upgrade(key,pixels,p.w,p.h)){
                skies.insert(tex);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                glGenerateMipmap(GL_TEXTURE_2D);
                // Points one or two pixels wide fade in the smaller levels.
                if(sky->kind==backdrops::Kind::Stars)glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_LOD_BIAS,-1.f);
                fprintf(stderr,"HD backdrop %s %dx%d\n",sky->name,p.w,p.h);
                continue;
            }
            int slot=hd::match(key);
            if(legacyFleet&&!overridePNG){
                if(key=="64x64-2091f79dbe3748eab0698b1b2ff969bf21e7342b010986f55c2407b8949f2007")
                    sabreWarp.insert(tex);
                auto damage=legacyDamageKeys.find(key);
                if(damage!=legacyDamageKeys.end())damageSheets[tex]=key;
                if(hd::ship(slot))legacySheets[tex]=hd::primary(slot);
                else if(damage!=legacyDamageKeys.end())legacySheets[tex]=damage->second;
            }
            if(slot>=hd::Achilles&&!overridePNG&&library.use(slot,SDL_GetTicks())){
                // A private 4K source may exist without a prebuilt 2K companion.
                auto &pack=library.pack[slot];
                if(allHD&&hd::ship(slot)&&!pack.prefer2K&&pack.available4K&&pack.proceduralSource.empty()&&pack.load4K(slot,true))
                    pack.mask|=hd::scaled;
            }
            if(hd::ship(slot)&&!overridePNG){
                shipTextures[tex]=slot;
                auto &style=fleet[hd::primary(slot)];
                if(style.ship&&style.body.mask&&style.ship->level<0)style.ship->prepare(style.body.level());
                if(fleet[hd::primary(slot)].lights.mask||library.pack[slot].atlasLamps)
                    library.pack[slot].prepareLamps(slot,pixels.data());
            }
            if(!overridePNG&&slot>=0&&library.pack[slot].size&&library.pack[slot].mask)
                materials[tex]=slot;
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            int group=planet::group(key);
            if(group==126&&!overridePNG&&moon.useClouds4K())highClouds.insert(tex);
            if(group&&(planetMode>=0||profiles.current(group,ctx.version).mask||materials.count(tex)||highClouds.count(tex)||(group==126&&!settings.cloudLayer))){
                planets[tex]=group;
                if(planetMode>=2)glGenerateMipmap(GL_TEXTURE_2D);
                fprintf(stderr,"Planet filter %s group %d effects %u\n",planetMode<0?"default":planet::names[planetMode],group,settings.effects);
            }else planets.erase(tex);
        }else if(p.op==DRAW||p.op==CLEAR){
            unsigned off=vertices.size();
            if(p.count>8192||off>4000000)throw std::runtime_error("geometría");
            if(p.op==DRAW){
                vertices.resize(off+p.count);
                readData(vertices.data()+off,p.count*sizeof(Point));
            }
            draws.push_back({p,off,p.op==DRAW&&p.id?textures.at(p.id):0});
        }else if(p.op==SWAP){

            overlay.begin();
            bool videoFrame=!p.flags&&p.count!=0;
            unsigned calls=p.flags?2:1,triangles=calls*2;
            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glClearColor(0,0,0,1);
            glClearDepth(1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glEnable(GL_SCISSOR_TEST);
            if(!p.flags){
                auto menuLayers=[&]{
                    canvas.draw(0,6,textures.at(0),layerFlags);
                    if(auto layer=art.overlay()){
                        canvas.draw(0,6,layer,retro::gl::Premultiplied|retro::gl::ClampU|retro::gl::ClampV);
                        ++calls;triangles+=2;
                    }
                };
                if(videoFrame){
                    bool cas=(overlay.post()&retro::gl::CAS)!=0;
                    if(video.draw(ctx,p.count,p.depth,p.w,p.h,W,H,hdUI,cas)&&hdUI&&cas)
                        overlay.appliedPost(retro::gl::CAS);
                    battle.ships.clear();
                    inBadlands=false;
                    frame=0;
                }else if(hold.active()){
                    // Framebuffer copies start at the bottom row.
                    static const Point screen[]={{0,0,0,1,~0u,0,0,1},{800,0,0,1,~0u,0,1,1},{800,600,0,1,~0u,0,1,0},
                                                 {0,0,0,1,~0u,0,0,1},{800,600,0,1,~0u,0,1,0},{0,600,0,1,~0u,0,0,0}};
                    glViewport(0,0,W,H);
                    glScissor(0,0,W,H);
                    canvas.begin(screen,6,800,600);
                    canvas.draw(0,6,held,retro::gl::ClampU|retro::gl::ClampV);
                    canvas.begin(quad,6,800,600);
                    for(auto &r:hold.dialogs()){
                        region(r.x,r.y,r.w,r.h,false);
                        menuLayers();
                    }
                }else{
                    region(0,0,800,600,false);
                    canvas.begin(quad,6,800,600);
                    if(plate>=0)
                        canvas.draw(0,6,pictures[plate],retro::gl::Linear|retro::gl::ClampU|retro::gl::ClampV);
                    menuLayers();
                    battle.ships.clear();
                    inBadlands=false;
                    frame=0;
                }
            }else{
                ++frame;
                hold.mission();
                const float seconds=SDL_GetTicks()*.001f;
                if(!planets.empty())for(auto &draw:draws){
                    const auto &cmd=draw.cmd;
                    if(cmd.op!=DRAW||cmd.w!=800||cmd.h!=446||!(cmd.flags&retro::gl::Depth))continue;
                    auto it=planets.find(draw.texture);
                    if(it==planets.end()||it->second==126)continue;
                    draw.globe=planet::prepare(vertices,draw.offset,cmd.count,settings,it->second,400,223,materials.count(draw.texture),
                                               profiles.current(it->second,ctx.version));
                    if(capture&&frame==100)
                        fprintf(stderr,"Planet %d: %u to %u triangles, radius %.1f orbit %u\n",
                                it->second,cmd.count/3,draw.globe.triangles(),draw.globe.radiusY,draw.globe.orbit);
                }
                canvas.begin(vertices.data(),vertices.size(),800,600);
                auto litShip=[&](const Draw &draw){
                    const auto &c=draw.cmd;
                    return c.op==DRAW&&c.w==800&&c.h==446&&(c.flags&retro::gl::Depth)&&
                        !(c.flags&(retro::gl::Add|retro::gl::AlphaAdd|retro::gl::Lines))&&shipTextures.count(draw.texture);
                };
                // One BOLT hull can arrive as several sheets in any order.
                // Resolve the whole instance before suppressing any original draw.
                struct Instance {
                    retro::gl::HullPose pose;
                    const legacy::Mesh *mesh;
                    bool drawn=false;
                    legacy::SectionDamage::Stages stages{};
                };
                std::unordered_map<unsigned,Instance> replacements;
                std::vector<Point> station;
                unsigned stationSheets=0;
                auto legacyKey=[&](const Draw &d)->unsigned{
                    auto &c=d.cmd;
                    if(!legacyFleet||c.op!=DRAW||c.w!=800||c.h!=446||!(c.flags&retro::gl::Depth)||
                       c.flags&(retro::gl::Add|retro::gl::AlphaAdd|retro::gl::Lines))return 0;
                    auto it=legacySheets.find(d.texture);
                    if(it==legacySheets.end())return 0;
                    if(c.depth==0&&it->second==hd::DS9&&litShip(d))return hd::DS9;
                    if(!(c.depth>=1&&c.depth<=1224))return 0;
                    return unsigned(c.depth)*hd::Count+it->second;
                };
                // Only the Galor has a replacement, so leave Keldon hulls alone.
                std::unordered_map<unsigned,int> twins;
                if(!galorKeldon.empty())for(const Draw &d:draws){
                    unsigned key=legacyKey(d);
                    if(key&&key%hd::Count==hd::Galor)
                        twins[key]+=galorKeldon.vote(vertices.data()+d.offset,d.cmd.count);
                }
                if(legacyFleet)for(const Draw &d:draws){
                    unsigned key=legacyKey(d);
                    if(!key||replacements.count(key))continue;
                    if(auto twin=twins.find(key);twin!=twins.end()&&twin->second<0)continue;
                    auto &c=d.cmd;
                    int slot=key%hd::Count;
                    auto &style=fleet[slot];
                    if(!style.replacement)continue;
                    auto *points=vertices.data()+d.offset;
                    if(key==hd::DS9){
                        stationSheets|=1u<<(shipTextures.at(d.texture)-hd::DS9);
                        station.insert(station.end(),points,points+c.count);
                        continue;
                    }
                    Instance instance{{},style.replacement.get()};
                    auto owner=battle.owner(c);
                    bool fit=litShip(d)&&style.ship->sheets.at(shipTextures.at(d.texture)-slot)
                        .fit(points,c.count,400,223,false,instance.pose);
                    if(!fit&&!(owner&&owner->hullPose(points,c.count,instance.pose)))continue;
                    replacements.emplace(key,instance);
                    // Resolve pending contacts directly on the visible exterior.
                    // The standard resolver below handles all remaining instances.
                    if(owner)owner->applySurface(instance.mesh->surface().parts.front().triangles,seconds);
                }
                // A fixed station can arrive before its simulation slot. Fit
                // both sheets together so incomplete or multiple instances
                // cannot suppress the original geometry. The two materials
                // can have different tints, so normalize only the scratch copy.
                if(stationSheets==3){
                    auto &style=fleet[hd::DS9];
                    Instance instance{{},style.replacement.get()};
                    for(auto &v:station)v.color=station.front().color;
                    if(style.ship->alignment.fit(station.data(),station.size(),400,223,false,instance.pose))
                        replacements.emplace(hd::DS9,instance);
                }
                // Collect the damage stage of every section before drawing.
                if(!replacements.empty())for(const Draw &d:draws){
                    unsigned key=legacyKey(d);
                    auto it=replacements.find(key);
                    if(it==replacements.end())continue;
                    auto sheet=damageSheets.find(d.texture);
                    if(sheet!=damageSheets.end())
                        fleet[key%hd::Count].damage.read(sheet->second,vertices.data()+d.offset,
                                                         d.cmd.count,it->second.stages);
                }
                battle.resolve(draws,vertices,seconds);
                legacy::Lighting illumination;
                if(!replacements.empty()){
                    if(camera.valid)illumination.world(camera.rays);
                    // Sprite centers and reciprocal W locate flashes in 3D.
                    for(auto &d:draws){
                        auto &c=d.cmd;
                        if(c.op!=DRAW||c.w!=800||c.h!=446||!(c.flags&(retro::gl::Add|retro::gl::AlphaAdd))||
                           c.flags&retro::gl::Lines||c.count%6||c.count>96)continue;
                        for(unsigned j=0;j<c.count&&illumination.flashes.size()<128;j+=6){
                            auto p=vertices.data()+d.offset+j;
                            legacy::Flash light{};
                            for(unsigned k=0;k<6;++k){
                                light.x+=p[k].x/6;light.y+=p[k].y/6;light.q+=p[k].q/6;
                            }
                            auto color=p->color;
                            light.rgb={float(color>>16&255)/510,float(color>>8&255)/510,float(color&255)/510};
                            if(light.q>0)illumination.flashes.push_back(light);
                        }
                    }
                }
                bool shipBloom=!replacements.empty()||std::any_of(draws.begin(),draws.end(),[&](const Draw &d){
                    auto owner=battle.owner(d.cmd);
                    if(owner&&!owner->hits.scars.empty())return true;
                    return litShip(d)&&(fleet[hd::primary(shipTextures.at(d.texture))].lights.mask&8);
                });
                bool processing=false,geometry=false,emitted=false,finished=false,stormDrawn=false;
                // Only the cloud deck (layer 3) surrounds the whole mission. The
                // other group 141 sheets also build distant or local gas clouds
                // under a clear sky. The deck can leave the frustum during a
                // camera orbit, so keep the field once it identifies the mission.
                if(!inBadlands)inBadlands=std::any_of(draws.begin(),draws.end(),[&](const Draw &d){
                    // The portrait can still see the storm while the main
                    // camera faces away. It never receives the HD world pass.
                    if(d.cmd.op!=DRAW)return false;
                    auto it=storm.find(d.texture);
                    return it!=storm.end()&&it->second==3;
                });
                bool plasma=false;
                auto drawStorm=[&]{
                    if(plasma||!processing||!inBadlands||!camera.valid||!fx||
                       !(overlay.post()&retro::gl::Nebula))return;
                    region(0,0,800,446,true);
                    fx->storm({0,H-803,W,803,1},seconds,camera,post->sceneDepth());
                    plasma=stormDrawn=true;
                    ++calls;++triangles;
                };
                const bool waves=fx&&(overlay.post()&retro::gl::Shield);
                bool waveDrawn=false;
                auto composite=[&]{
                    if(!processing)return;
                    drawStorm();
                    unsigned layers=overlay.post();
                    if(stormDrawn||!inBadlands)layers&=~retro::gl::Nebula;
                    if(waves)layers&=~retro::gl::Shield;
                    if(waves&&overlay.previewHit()){
                        region(0,0,800,446,true);
                        auto b=combat::previewHull(battle,draws,vertices);
                        float rx=b.rx()*W/800/.44f,ry=b.ry()*H/600/.44f;
                        preview::Area area{int(b.x()*W/800-rx*.5f),int(H-b.y()*H/600-ry*.5f),
                            int(rx),int(ry),std::max(0.f,b.front-.01f*(1-b.front))};
                        fx->wave(area,false,std::fmod(seconds,1.65f),.53f,.31f);
                        waveDrawn=true;
                        ++calls;++triangles;
                    }
                    if(layers&(retro::gl::Shield|retro::gl::Sparks|retro::gl::Light))
                        findFlash(*post,draws,vertices);
                    if(!replacements.empty())post->filterSelection([&](unsigned scene,unsigned selected,int w,int h,int bottom){
                        fleetGlow.apply(ctx,scene,selected,w,h,0,bottom);
                    });
                    auto mask=post->finish(layers,overlay.previewHit(),emitted||waveDrawn);
                    if(stormDrawn)mask|=retro::gl::Nebula;
                    if(waveDrawn)mask|=retro::gl::Shield;
                    overlay.appliedPost(mask);
                    calls+=2+bool(mask&retro::gl::Sparks);
                    triangles+=2;
                    processing=false;
                    finished=true;
                };
                for(const Draw &d:draws){
                    auto &c=d.cmd;
                    bool world=c.w==800 && c.h==446;
                    // World sky has no depth. The first 2D markers after
                    // depth-tested geometry belong to the original interface.
                    bool depth=c.op==DRAW && (c.flags&retro::gl::Depth);
                    // The original luminous strips follow the old nacelle geometry.
                    // Keep them for the HUD portrait and any ship that fell back.
                    if(world&&depth&&(c.flags&retro::gl::Add)&&c.depth>=1&&c.depth<=1224&&
                       sabreWarp.count(d.texture)&&replacements.count(unsigned(c.depth)*hd::Count+hd::Sabre))
                        continue;
                    if(processing&&(!world||(geometry&&c.op==DRAW&&!depth)))composite();
                    if(world&&!finished&&(overlay.post()||shipBloom)){
                        if(!processing){
                            if(!post)post=std::make_unique<retro::gl::PostProcess>(ctx,W,H,803);
                            post->begin(shipBloom);
                            processing=true;
                        }
                        emitted|=c.op==DRAW && (c.flags&(retro::gl::Add|retro::gl::AlphaAdd));
                    }
                    geometry|=world&&depth;
                    if(c.op==DRAW&&!depth&&art.pointer(d.texture)){
                        pointers.push_back(&d);
                        continue;
                    }
                    region(c.x,c.y,c.w,c.h,world);
                    if(c.op==CLEAR){
                        glDepthMask(GL_TRUE);
                        glClearDepth(c.depth);
                        glClearColor(((c.id>>16)&255)/255.f,((c.id>>8)&255)/255.f,(c.id&255)/255.f,1);
                        glClear((c.flags&1?GL_COLOR_BUFFER_BIT:0)|(c.flags&2?GL_DEPTH_BUFFER_BIT:0));
                        if(processing&&(c.flags&1))post->clearSelection();
                    }else{
                        // Only substitute verified 2D mission artwork. Leave
                        // the 3D preview, world, fonts and private PNGs alone.
                        if(overlay.classicHUD()&&!world&&!depth){
                            if((c.flags&retro::gl::Lines)&&c.x==0&&c.y==430&&c.w==164&&c.h==170){
                                // The radar grid and range circles move with the camera.
                                canvas.draw(d.offset,c.count,0,c.flags|retro::gl::SmoothLines);
                                ++calls;
                                continue;
                            }
                            if(auto variant=art.classicTexture(d.texture)){
                                unsigned flags=retro::gl::Linear|retro::gl::ClampU|retro::gl::ClampV;
                                if(!(c.flags&(retro::gl::Add|retro::gl::AlphaAdd)))flags|=retro::gl::Premultiplied;
                                canvas.draw(d.offset,c.count,variant,c.flags|flags);
                                overlay.appliedHUD();
                                ++calls;
                                triangles+=c.count/3;
                                continue;
                            }
                        }
                        if(world&&depth&&(c.flags&(retro::gl::Add|retro::gl::AlphaAdd)))drawStorm();
                        // The stock effect is a projected UV sphere, also drawn
                        // in the HUD portrait. Only replace the world instance.
                        if(waves&&processing&&world&&depth&&(c.flags&retro::gl::Add)){
                            auto sprite=shieldTextures.find(d.texture);
                            combat::Shell shell;
                            if(sprite!=shieldTextures.end()&&sprite->second%11&&
                               combat::fitShell(shell,vertices.data()+d.offset,c.count)){
                                int frameIndex=sprite->second;
                                fx->shell(shell.data(),c.flags,frameIndex>=11,combat::shieldAge(frameIndex));
                                waveDrawn=true;
                                ++calls;triangles+=preview::Effects::shellTriangles;
                                continue;
                            }
                        }
                        int layer=world&&(overlay.post()&retro::gl::Nebula)&&storm.count(d.texture)?storm.at(d.texture):0;
                        if(layer){
                            stormDrawn=true;
                            drawStorm();
                            if(plasma&&layer==3)continue;
                            canvas.gasLayer(plasma?5:layer,seconds);
                            if(capture&&frame==100)fprintf(stderr,"Badlands layer %d triangles %u\n",layer,c.count/3);
                        }
                        auto match=world?planets.find(d.texture):planets.end();
                        if(match!=planets.end()&&match->second==126&&!settings.cloudLayer)continue;
                        unsigned effects=world&&!originals.count(d.texture)?overlay.modules(c.flags,d.texture):0u;
                        if(layer)effects|=retro::gl::Linear;
                        if(skies.count(d.texture))effects|=retro::gl::Mipmapped;
                        if(hdUI&&d.texture&&!depth&&!layer&&!(c.flags&retro::gl::Lines)&&
                           (!world||geometry))effects|=layerFlags;
                        if(match!=planets.end()&&planetMode>=0)
                            effects=(effects&~retro::gl::Linear)|planet::modes[planetMode];
                        bool enhanced=false;
                        if((overlay.post()&retro::gl::Sparks)&&(c.flags&(retro::gl::Add|retro::gl::AlphaAdd))){
                            auto effect=combatSprites.find(d.texture);
                            enhanced=effect!=combatSprites.end();
                            if(enhanced)canvas.sprite(effect->second,seconds);
                        }
                        auto material=materials.find(d.texture);
                        bool hdDraw=world&&depth&&material!=materials.end()&&
                            !(c.flags&(retro::gl::Lines|retro::gl::Add|retro::gl::AlphaAdd))&&
                            (hd::ship(material->second)||hd::wreck(material->second)||d.globe.count);
                        bool highCloud=world&&moon.useClouds4K()&&highClouds.count(d.texture);
                        if(highCloud){
                            moon.bindClouds(canvas);
                            if(capture&&frame==100)fprintf(stderr,"HD draw badland-moon clouds %d\n",moon.colorSize());
                        }
                        if(hdDraw){
                            int slot=material->second;
                            library.use(slot,SDL_GetTicks());
                            library.pack[slot].bind(canvas,slot,false);
                            if(capture&&frame==100)
                                fprintf(stderr,"HD draw %s mask %u triangles %u\n",
                                        hd::names[slot],library.pack[slot].mask,c.count/3);
                        }
                        int sheet=litShip(d)?shipTextures.at(d.texture):-1;
                        int slot=sheet<0?-1:hd::primary(sheet);
                        static const Style inactive{};
                        const auto &style=slot<0?inactive:fleet[slot];
                        auto &ship=style.ship;
                        auto &lights=style.lights;
                        auto owner=battle.owner(c);
                        auto it=replacements.find(legacyKey(d));
                        bool damaged=it==replacements.end()&&owner&&!owner->hits.scars.empty();
                        if(damaged)owner->bind(canvas,seconds);
                        if(lights.mask)canvas.shipLights(lights.levels(),seconds,hd::groups[slot],library.pack[sheet].lamps);
                        retro::gl::HullPose pose;
                        bool refined=it==replacements.end()&&ship&&ship->mesh.triangles()&&
                            ship->sheets.at(sheet-slot).fit(vertices.data()+d.offset,c.count,400,223,false,pose);
                        if(capture&&sheet>=0&&frame==100)
                            fprintf(stderr,"Fleet %s slot %.0f lights %u hull %u aligned %d level %d\n",
                                    hd::names[sheet],c.depth,lights.mask,style.body.mask,refined||it!=replacements.end(),style.body.level());
                        if(it!=replacements.end()){
                            if(!it->second.drawn){
                                auto &instance=it->second;
                                legacy::Scars marks;
                                if(owner)for(auto &hit:owner->hits.scars)
                                    marks.add(hit,{},owner->scale,seconds);
                                auto &sections=fleet[it->first%hd::Count].damage;
                                legacy::Coat coat{sections.texture(instance.stages),sections.low,sections.scale()};
                                auto inner=instance.mesh->draw(instance.pose,800,600,c.flags&retro::gl::WriteDepth,
                                                               marks,illumination,coat);
                                instance.drawn=true;
                                calls+=2+bool(inner);triangles+=2*instance.mesh->triangles()+inner;
                                if(getenv("DW_TRACE")){
                                    auto &s=instance.stages;
                                    fprintf(stderr,"Legacy draw %s slot %.0f scars %u interior %u stages %u%u%u%u\n",
                                        hd::names[it->first%hd::Count],c.depth,marks.count,inner,s[0],s[1],s[2],s[3]);
                                }
                            }
                        }else if(refined){
                            ship->ranges([&](unsigned image,unsigned first,unsigned count){
                                if(image!=unsigned(sheet-slot))return;
                                canvas.hull(ship->mesh,pose,style.body.factors(),d.texture,c.flags|effects,first,count);
                                ++calls;triangles+=count/3;
                            });
                        }else if(d.globe.count){
                            canvas.globe(d.globe,d.texture,c.flags|effects,seconds);
                            unsigned passes=1+bool((d.globe.mask|d.globe.orbit)&planet::Air);
                            calls+=passes;
                            triangles+=passes*d.globe.triangles();
                        }else{
                            ++calls;
                            if(!(c.flags&retro::gl::Lines))triangles+=c.count/3;
                            canvas.draw(d.offset,c.count,d.texture,c.flags|effects);
                        }
                        if(lights.mask)canvas.shipLights({},0);
                        if(damaged)canvas.clearImpacts();
                        if(layer)canvas.gasLayer(0,0);
                        if(enhanced)canvas.sprite(sprites::Kind::None,0);
                        if(hdDraw||highCloud)canvas.endMaterial();
                    }
                }
                composite();
                for(auto &pair:battle.ships)pair.second.visible=false;
                canvas.begin(quad,6,800,600);
                region(0,0,800,414,true);
                canvas.draw(0,6,textures.at(1),layerFlags);
                region(0,414,800,186,false);
                canvas.draw(0,6,textures.at(1),layerFlags);
            }

            if(hdUI&&!videoFrame){
                auto textTriangles=fonts.draw(canvas);
                calls+=textTriangles!=0;
                triangles+=textTriangles;
                if(!p.flags&&art.drawCursor(canvas)){++calls;triangles+=2;}
            }
            if(p.flags&&hdUI){
                if(!held){
                    glGenTextures(1,&held);
                    glBindTexture(GL_TEXTURE_2D,held);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,W,H,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
                }
                glBindTexture(GL_TEXTURE_2D,held);
                glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,W,H);
                // The pointer goes on after the copy, or it would stay frozen
                // behind the pause dialogs.
                for(auto d:pointers){
                    const auto &c=d->cmd;
                    region(c.x,c.y,c.w,c.h,c.w==800&&c.h==446);
                    canvas.begin(vertices.data()+d->offset,c.count,800,600);
                    canvas.draw(0,c.count,d->texture,c.flags|layerFlags);
                    ++calls;triangles+=c.count/3;
                }
                pointers.clear();
            }
            overlay.finish(canvas,W,H,calls,triangles);
            if(dev){dev->current(p.x,p.y);dev->draw(canvas,W,H);}
            if(capture&&(firstCapture||(p.flags&&(frame==100||frame==300)))){
                firstCapture=false;
                std::vector<unsigned char> data(W*H*4);
                ctx.readBGRA(data.data(),W,H);
                auto s=SDL_CreateRGBSurfaceWithFormatFrom(data.data(),W,H,32,W*4,SDL_PIXELFORMAT_ARGB8888);
                auto file=std::string(capture)+std::to_string(frame)+".bmp";
                if(!s||SDL_SaveBMP(s,file.c_str()))throw std::runtime_error(SDL_GetError());
                SDL_FreeSurface(s);
            }
            if(auto err=glGetError()){fprintf(stderr,"GL error %x\n",err);throw std::runtime_error("GL");}
            uint32_t feedback=p.id&PRESENT_PACED;
            if(feedback){
                glFlush(); // Let the GPU finish this frame during the wait.
                pacer.wait();
            }
            overlay.present(win);
            if(feedback)pacer.presented(dw::FramePacer::Clock::now());
            if(frame==1)start=SDL_GetPerformanceCounter();
            if(p.flags&&frame%120==0){
                double dt=double(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
                fprintf(stderr,"Misión cuadro %u, %zu vértices, %zu lotes, %.1f FPS\n",frame,vertices.size(),draws.size(),(frame-1)/dt);
            }
            if((p.id&PLASMA_FEEDBACK)&&inBadlands&&fx&&(overlay.post()&retro::gl::Nebula))
                feedback|=PLASMA_FEEDBACK;
            input(win,p.flags,overlay,dev.get(),feedback);
            draws.clear();vertices.clear();camera.valid=false;
        }else throw std::runtime_error("protocolo");
    }
}
int main(){
    if(SDL_Init(SDL_INIT_VIDEO))return 2;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    Uint32 flags=SDL_WINDOW_OPENGL|(getenv("DW_HIDDEN")?SDL_WINDOW_HIDDEN:SDL_WINDOW_BORDERLESS);
    auto win=SDL_CreateWindow("Dominion Wars | RetroPrism",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,flags);
    retro::windowIcon(win);
    int rc=0;
    try{
        if(!win)throw std::runtime_error(SDL_GetError());
        run(win);
    }catch(const std::exception &e){fprintf(stderr,"OpenGL: %s\n",e.what());rc=1;}
    if(win)SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
