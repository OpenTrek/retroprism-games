#include "catalog.hpp"
#include "damage.hpp"
#include "effects-preview.hpp"
#include "impacts.hpp"
#include "planet-mesh.hpp"
#include "material.hpp"
#include "sabre-lights.hpp"
#include "sabre-hull.hpp"
#include "visual/icon.hpp"
#include "visual/post.hpp"
#include "visual/mods.hpp"
#include <cairo.h>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include "legacy.hpp"
#include <array>
#include <random>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

namespace {
using namespace catalog;
using namespace retro::gl;
constexpr int W=1440,H=900,left=296,top=80,bottom=780,cx=(W+left)/2,cy=(top+bottom)/2;
constexpr unsigned ink=0x09121e,slate=0x122336,white=0xe9f3fc,muted=0x92abc4,cyan=0x68e5e0,gold=0xffbe72;
constexpr auto clamp=ClampU|ClampV;
constexpr const char *labels[]={"Original","Bilineal","Trilineal","Bicúbico"};

struct Layer {
    cairo_surface_t *surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,W,H);
    cairo_t *cr=cairo_create(surface);
    GLuint tex=0;
    Layer(){glGenTextures(1,&tex);}
    ~Layer(){glDeleteTextures(1,&tex);cairo_destroy(cr);cairo_surface_destroy(surface);}
    void color(unsigned c,double alpha=1){cairo_set_source_rgba(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.,alpha);}
    void box(int x,int y,int w,int h,unsigned c,double a=1){
        color(c,a);cairo_rectangle(cr,x,y,w,h);cairo_fill(cr);
    }
    void text(int x,int y,std::string s,int size,unsigned c,bool bold=false){
        cairo_select_font_face(cr,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,bold?CAIRO_FONT_WEIGHT_BOLD:CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr,size);
        color(c);cairo_move_to(cr,x,y);cairo_show_text(cr,s.c_str());
    }
    void upload(){
        cairo_surface_flush(surface);
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,W,H,0,GL_BGRA,GL_UNSIGNED_BYTE,cairo_image_surface_get_data(surface));
    }
    void draw(Canvas &canvas){
        static const Point q[]={{0,0,0,1,~0u,0,0,0},{1,0,0,1,~0u,0,1,0},{1,1,0,1,~0u,0,1,1},
                               {0,0,0,1,~0u,0,0,0},{1,1,0,1,~0u,0,1,1},{0,1,0,1,~0u,0,0,1}};
        canvas.begin(q,6,1,1);
        canvas.draw(0,6,tex,clamp|Premultiplied|Linear);
    }
    void sky(){
        auto gradient=cairo_pattern_create_radial(cx,cy,30,cx,cy,720);
        cairo_pattern_add_color_stop_rgb(gradient,0,.095,.18,.255);
        cairo_pattern_add_color_stop_rgb(gradient,1,.012,.023,.055);
        cairo_set_source(cr,gradient);cairo_paint(cr);cairo_pattern_destroy(gradient);
        std::mt19937 rng(413);
        for(int i=0;i<1500;++i){
            int x=rng()%W,y=rng()%H,s=(rng()%18==0?2:1);
            box(x,y,s,s,0xc4e4ff,.12+(rng()%45)*.01);
        }
        cairo_set_line_width(cr,1);
        for(int radius:{310,322}){
            color(cyan,.12);cairo_arc(cr,cx,cy,radius,0,6.284);cairo_stroke(cr);
        }
        for(int i=0;i<120;++i){
            double a=i*6.283185/120,r=i%10?315:323;
            color(cyan,i%10?.20:.5);cairo_move_to(cr,cx+310*cos(a),cy+310*sin(a));
            cairo_line_to(cr,cx+r*cos(a),cy+r*sin(a));cairo_stroke(cr);
        }
        upload();
    }
};

struct Object {
    Model model;
    bool replaced=false;
    std::vector<GLuint> textures,originals;
    int originalW=0,originalH=0;
    float x=0,y=0,z=0,scale=1;
    ~Object(){clear();}
    void clear(){
        glDeleteTextures(textures.size(),textures.data());
        textures.clear();
        glDeleteTextures(originals.size(),originals.data());
        originals.clear();
    }
    void load(Archive &archive,Item item,retro::Mods &mods,const Damage *damage=nullptr){
        clear();
        model=archive.load(item,damage?*damage:Damage{});
        replaced=false;
        originalW=model.images.front().w;
        originalH=model.images.front().h;
        textures.resize(model.images.size());
        originals.resize(textures.size());
        glGenTextures(textures.size(),textures.data());
        for(size_t i=0;i<textures.size();++i){
            auto &img=model.images[i];
            // Mods may replace the pixels and change dimensions. Keep A on
            // the original archive even when a replacement is installed.
            auto candidate=img;
            if(!damage&&mods.replace(candidate.pixels,candidate.w,candidate.h)){
                replaced=true;
                glGenTextures(1,&originals[i]);
                glBindTexture(GL_TEXTURE_2D,originals[i]);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,img.w,img.h,0,GL_RGBA,GL_UNSIGNED_BYTE,img.pixels.data());
                img=std::move(candidate);
            }
            glBindTexture(GL_TEXTURE_2D,textures[i]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,img.w,img.h,0,GL_RGBA,GL_UNSIGNED_BYTE,img.pixels.data());
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        float low[3]={1e10f,1e10f,1e10f},high[3]={-1e10f,-1e10f,-1e10f};
        for(auto &p:model.parts)for(auto v:p.triangles){
            int i=0;
            for(float a:{v.x,v.y,v.z}){
                low[i]=std::min(low[i],a);high[i]=std::max(high[i],a);++i;
            }
        }
        x=(low[0]+high[0])/2;y=(low[1]+high[1])/2;z=(low[2]+high[2])/2;
        float r2=0;
        for(auto &p:model.parts)for(auto v:p.triangles)
            r2=std::max(r2,(v.x-x)*(v.x-x)+(v.y-y)*(v.y-y)+(v.z-z)*(v.z-z));
        require(r2>0);
        scale=1/std::sqrt(r2);
    }
};

struct DamagePreview {
    Object ship;
    Damage stages{};
    damage::Impacts impacts;
    std::vector<Point> projected;
    bool active()const{return stages!=Damage{}||!impacts.scars.empty();}
    void fire(float x,float y,float seconds,const catalog::Model *surface=nullptr){
        if(projected.empty())return;
        auto hit=damage::pick(surface?*surface:ship.model,projected,{ship.x,ship.y,ship.z},ship.scale,x,y,seconds);
        if(hit)impacts.add(*hit);
    }
    legacy::Scars legacyMarks(float seconds)const{
        legacy::Scars marks;
        marks.effects=effects;
        damage::V3 origin{ship.x,ship.y,ship.z};
        for(auto &s:impacts.scars)marks.add(s,origin,ship.scale,seconds);
        for(unsigned i=0;i<vents.size();++i){
            auto &v=vents[i];
            if(!v.score||!stages[i])continue;
            marks.add({(damage::V3{v.x,v.y,v.z}-origin)*ship.scale,{v.nx,v.ny,v.nz},
                       seconds-.75f,i,int(stages[i])+1},origin,ship.scale,seconds);
        }
        return marks;
    }
    // Match the per-section preview to the closest point on the imported hull.
    void matchVents(const catalog::Model &surface,const catalog::Model &clean){
        for(unsigned i=0;i<vents.size();++i){
            if(!stages[i])continue;
            auto &v=vents[i];
            if(!v.score){
                for(auto &part:clean.parts)if(part.section==i&&!part.triangles.empty()){
                    auto &a=part.triangles.front();
                    v={1,a.x,a.y,a.z,a.nx,a.ny,a.nz};
                    break;
                }
            }
            if(!v.score)continue;
            damage::V3 center{v.x,v.y,v.z};
            float best=1e30f;
            for(auto &a:surface.parts.front().triangles){
                auto d=damage::V3{a.x,a.y,a.z}-center;
                if(d.dot(d)>=best)continue;
                best=d.dot(d);
                v={1,a.x,a.y,a.z,a.nx,a.ny,a.nz};
            }
        }
    }
    template<class Turn>
    void bindImpacts(Canvas &canvas,Turn turn,float x,float y,float radius,float seconds)const{
        std::array<float,damage::Impacts::limit*8> data;
        unsigned offset=0;
        for(auto &s:impacts.scars){
            for(float f:{s.center.x,s.center.y,s.center.z,s.radius(),s.normal.x,s.normal.y,s.normal.z,
                         std::exp(-1.5f*std::max(0.f,seconds-s.time))})data[offset++]=f;
        }
        // The view transform is orthogonal. Its transpose takes camera
        // positions back to the exact local frame used for picking.
        auto a=turn(1,0,0),b=turn(0,1,0),c=turn(0,0,1);
        float basis[]={a[0],a[1],a[2],b[0],b[1],b[2],c[0],c[1],c[2]};
        canvas.impacts(impacts.scars.size(),data.data(),basis,x,y,radius,effects);
    }
    unsigned effects=damage::all;
    std::vector<GLuint> fields;
    std::array<damage::Vent,4> vents{};
    ~DamagePreview(){glDeleteTextures(fields.size(),fields.data());}

    void load(Archive &archive,Item item,retro::Mods &mods,const Object &subject){
        projected.clear();
        ship.load(archive,item,mods,&stages);
        // Losing a nacelle must not recenter or resize the surviving hull.
        ship.x=subject.x;ship.y=subject.y;ship.z=subject.z;ship.scale=subject.scale;
        glDeleteTextures(fields.size(),fields.data());
        fields.assign(ship.model.images.size(),0);
        vents={};
        // A mod can change the intact atlas resolution. Use the archive pair
        // for the comparison even when the material page displays a mod.
        auto stock=subject.replaced?archive.load(item):Model{};
        const auto &clean=subject.replaced?stock:subject.model;
        for(size_t i=0;i<fields.size();++i){
            auto original=damage::reference(clean,ship.model.names[i]);
            if(!original)continue;
            auto field=damage::mask(*original,ship.model.images[i]);
            if(!field.w)continue;
            for(auto &part:ship.model.parts)
                if(part.image==i&&stages[part.section])damage::locate(vents[part.section],part,field);
            glGenTextures(1,&fields[i]);
            glBindTexture(GL_TEXTURE_2D,fields[i]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,field.w,field.h,0,GL_RGBA,GL_UNSIGNED_BYTE,field.pixels.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        }
    }

    // Streaks leave the breach along the local surface normal. Project
    // their endpoints like hull vertices and depth-test against the hull.
    template<class Turn>
    void sparks(Canvas &canvas,Turn turn,float x,float y,float radius,float seconds)const{
        std::vector<Point> streaks;
        for(unsigned i=0;i<vents.size()+impacts.scars.size();++i){
            std::array<float,3> origin,normal;
            unsigned count=0;
            if(i<vents.size()){
                const auto &v=vents[i];
                if(!v.score)continue;
                origin=turn((v.x-ship.x)*ship.scale,(v.y-ship.y)*ship.scale,(v.z-ship.z)*ship.scale);
                normal=turn(v.nx,v.ny,v.nz);
                count=9+6*stages[i];
            }else{
                const auto &s=impacts.scars[i-vents.size()];
                origin=turn(s.center.x,s.center.y,s.center.z);
                normal=turn(s.normal.x,s.normal.y,s.normal.z);
                count=unsigned((8+4*s.strength)*std::max(0.f,1.f-(seconds-s.time)/2.f));
            }
            if(normal[2]<-.1f)continue;
            for(unsigned k=0;k<count;++k){
                float seed=37.1f*i+k*7.39f;
                float time=seconds*(1.32f+.31f*std::sin(seed))+seed;
                float age=time-std::floor(time);
                auto velocity=turn(.11f*std::sin(seed+1),.11f*std::cos(seed),.105f*std::sin(seed*4));
                auto point=[&](float t,unsigned color){
                    auto p=origin;
                    for(int j=0;j<3;++j)p[j]+=t*(velocity[j]+(.20f+.09f*std::cos(seed*8))*normal[j]);
                    float q=1.f/(1.f-p[2]*.13f);
                    return Point{x+p[0]*radius*q,y-p[1]*radius*q,.499f-p[2]*.4f,q,color,0,0,0};
                };
                unsigned power=unsigned(255*(1-age*age));
                auto tip=point(age,0xff000000u|(power<<16)|((power*4/5)<<8)|(power/3));
                auto tail=point(std::max(0.f,age-.093f),0xff000000u|((power/2)<<16)|((power/5)<<8));
                float dx=tip.x-tail.x,dy=tip.y-tail.y;
                float size=std::clamp(radius*.0046f,1.2f,2.8f)/std::max(1.f,std::hypot(dx,dy));
                auto other=tip;
                tip.x+=dy*size;tip.y-=dx*size;
                other.x-=dy*size;other.y+=dx*size;
                streaks.insert(streaks.end(),{tail,tip,other});
            }
        }
        if(streaks.empty())return;
        canvas.begin(streaks.data(),streaks.size(),W,H);
        canvas.draw(0,streaks.size(),0,Depth|Add);
    }
};

struct Viewer {
    static constexpr legacy::V3 fleetSun{-.54f,.54f,.65f};
    Context &context;
    std::unique_ptr<legacy::Mesh> replacement;
    bool legacyDrawn=false;
    unsigned legacyInterior=0;
    legacy::Lighting illumination;
    legacy::Bloom fleetGlow;
    const bool checkMode;
    Archive archive{"rs/bolts/ds9blt.blt"};
    retro::Mods mods;
    Object subject,cloud;
    DamagePreview damageView;
    bool damagePage=false,aiming=false;
    int aimX=0,aimY=0;
    bool showingDamage()const{return damagePage&&!originalOnly;}
    // Match the game's target resolution, independent of viewer window size.
    hd::Library library{1920,1080};
    int slot=-1;
    bool materialPage=false,orbitPage=false,originalOnly=false;
    orbit::Profiles profiles;
    sabre::Profile lighting;
    hull::Profile body;
    std::unique_ptr<hull::Model> ship;
    bool lightPage=false,hullPage=false;
    bool compareHulls=false,showEdges=true;
    void compareFleet(){
        compareHulls=hullPage=split=true;
        lightPage=damagePage=false;
        body.preview.mask|=3; // Subdivision and smooth normals, using this model's level.
        divider=cx;
        dirty=true;
    }
    bool shipPage()const{return lightPage||hullPage;}
    void switchShipPage(bool geometry){
        compareHulls=damagePage=false;
        if(geometry){hullPage=!hullPage;lightPage=false;}
        else{lightPage=!lightPage;hullPage=false;}
    }
    bool hdShip()const{return fleet&&hd::ship(slot);}
    void bowView(){
        yaw=(catalog::forwardZ(item().group)||catalog::forwardNegativeY(item().group))?.44f:3.58f;
        pitch=.5f;zoom=1;panX=panY=0;dirty=true;
    }
    bool animateShip()const{
        if(showingDamage())return !wire&&damageView.active()&&
            (damageView.effects&(damage::Heat|damage::Sparks));
        return hdShip()&&!compareHulls&&!originalOnly&&!wire&&(lighting.preview.mask&3);
    }
    std::unique_ptr<PostProcess> glow;
    int glowWidth=0,glowHeight=0;
    orbit::Profile *profile(){return fleet?nullptr:profiles.find(item().group);}
    orbit::Settings orbitSettings(){return profiles.current(fleet?0:item().group,version);}
    void changeMaterialPage(){
        if(orbitPage){orbitPage=false;materialPage=true;}
        else materialPage=!materialPage;
    }
    bool hasPack()const{return slot>=0&&library.pack[slot].size>0&&(!fleet||materialPage);}
    bool materialUI()const{return !legacyDrawn&&!damagePage&&!shipPage()&&!orbitPage&&hasPack()&&(fleet||materialPage);}
    void variant(unsigned choice){
        auto &pack=library.pack[slot];
        if(!pack.available4K&&!(choice==hd::scaled&&pack.prefer2K)){message="Falta la textura 4K";return;}
        bool disable=pack.mask&choice;
        pack.mask&=~hd::variants;
        if(disable)return;
        for(int i=0;i<hd::sheets(slot);++i){
            if(!library.pack[slot+i].load4K(slot+i,choice==hd::scaled)){
                message="No se pudo abrir la textura 4K";return;
            }
        }
        pack.mask|=choice|1u;
    }
    void toggle(int row){
        if(damagePage){damageView.effects^=1u<<row;return;}
        if(hullPage){body.preview.mask^=1u<<row;return;}
        if(lightPage){lighting.preview.mask^=1u<<row;return;}
        if(orbitPage){
            unsigned bit=(1u<<row)&orbit::available(version);
            if(!bit)message="Requiere la ruta OpenGL 4.6";
            profile()->preview.mask^=bit;
            return;
        }
        if(!materialUI()){fx^=planet::modules[row].bit;return;}
        auto &mask=library.pack[slot].mask;
        mask^=1u<<row;
        if(!row)mask&=~hd::variants;
    }
    void apply(bool restore){
        if(damagePage){
            if(restore&&!originalOnly)setDamage(-1,0);
            return;
        }
        if(checkMode)throw std::runtime_error("Viewer check attempted to save a profile");
        if(originalOnly){
            if(profile())message=profile()->setOriginal(!restore)?"Guardado para el próximo inicio":"No se pudo guardar";
            dirty=true;
            return;
        }
        if(shipPage()){
            bool savedOK=hullPage?body.apply(restore):lighting.apply(restore);
            message=savedOK?"Guardado para el próximo inicio":"No se pudo guardar";
            dirty=true;
            return;
        }
        if(orbitPage){
            message=profile()->apply(restore,version)?"Guardado para el próximo inicio":"No se pudo guardar";
            dirty=true;
            return;
        }
        if(!materialUI()){if(!fleet)save(restore?-1:mode);return;}
        auto &pack=library.pack[slot];
        bool ok=pack.save(slot,restore?0:pack.mask);
        if(ok&&slot==hd::Moon&&!restore&&clouds!=saved.cloudLayer){
            auto next=saved;
            next.cloudLayer=clouds;
            ok=writePlanet(next);
        }
        message=ok?"Guardado para el próximo inicio":"No se pudo guardar";
        dirty=true;
    }
    Layer bg,ui;
    bool fleet=false,warm=false,split=true,wire=false,clouds=true,dirty=true,sliding=false,rotating=false;
    planet::Settings saved=planet::load();
    unsigned fx=saved.effects,previewTriangles=0;
    int index=0,mode=saved.mode<0?3:saved.mode,divider=cx,width=W,height=H,version,angle=saved.angle;
    bool expanded=true;
    float seconds=0;
    planet::Settings preset()const{return {mode,fx,angle,clouds};}
    void rotateSun(int increment){
        auto &degrees=orbitPage?profile()->preview.angle:angle;
        degrees=(degrees+increment+360)%360;
    }
    void toggleAll(){
        if(damagePage){
            damageView.effects=damageView.effects==damage::all?0:damage::all;
            return;
        }
        if(shipPage()){
            auto &mask=hullPage?body.preview.mask:lighting.preview.mask;
            mask=mask==sabre::all?0:sabre::all;
            return;
        }
        if(orbitPage){
            auto &mask=profile()->preview.mask;
            unsigned bits=orbit::available(version);
            mask=(mask&bits)==bits?mask&~bits:mask|bits;
            return;
        }
        if(!materialUI()){fx=fx==planet::all?0:planet::all;return;}
        auto &mask=library.pack[slot].mask;
        mask=(mask&hd::all)==hd::all?0:mask|hd::all;
    }
    float yaw=0,pitch=0,zoom=1,panX=0,panY=0;
    std::string message;
    int rowStride()const{return fleet?34:39;}
    int count()const{return fleet?std::size(ships):std::size(worlds);}
    // The fleet is longer than the sidebar. Keep the selection in view.
    int rows()const{return std::min(count(),fleet?16:14);}
    int firstRow()const{return std::clamp(index-rows()/2,0,count()-rows());}
    Item item()const{return (fleet?ships:worlds)[index];}
    void reset(){
        yaw=fleet?-.50f:(index==0?2.7f:.32f);pitch=fleet?.65f:.21f;zoom=1;
        panX=panY=0;divider=cx;dirty=true;
    }
    void select(bool ship,int number){
        legacyDrawn=false;
        originalOnly=false;fleet=ship;index=(number+count())%count();
        if(!fleet)damagePage=false;
        damageView.impacts={};
        aiming=false;
        this->ship.reset();
        replacement.reset();
        lightPage=hullPage=false;
        if(!profile())orbitPage=false;
        else originalOnly=profile()->original;
        subject.load(archive,item(),mods);
        slot=subject.replaced?-1:hd::slotForGroup(item().group);
        if(hdShip())replacement=legacy::Mesh::load(context,subject.model);
        if(damagePage)reloadDamage();
        materialPage=slot>=0&&library.pack[slot].load(slot);
        if(hd::wreck(slot))for(int n=1;n<hd::sheets(slot);++n)
            materialPage=library.pack[slot+n].load(slot+n)&&materialPage;
        if(hdShip()){
            for(int n=0;n<hd::sheets(slot);++n)
                library.pack[slot+n].prepareLamps(slot+n,subject.model.images.at(n).pixels.data());
            lighting=sabre::Profile(hd::names[slot]);
            body=hull::Profile(hd::names[slot]);
            // Selection reloads both profiles, including on keyboard navigation.
            // Each check starts with default levels and all effects off.
            if(checkMode){
                lighting.preview={};
                body.preview={};
            }
            for(int n=1;n<hd::sheets(slot);++n){
                auto &second=library.pack[slot+n];
                materialPage=second.load(slot+n)&&materialPage;
                library.pack[slot].available4K&=second.available4K;
            }
        }
        if(slot>=0&&!materialPage)fprintf(stderr,"Material unavailable: %s\n",hd::names[slot]);
        message.clear();reset();
        if(compareHulls&&hdShip())compareFleet();
        else compareHulls=false;
    }
    Viewer(Context &ctx,bool checking):context(ctx),checkMode(checking),version(ctx.version){
        illumination.sun=fleetSun;
        clouds=saved.cloudLayer;
        bg.sky();cloud.load(archive,{126,3,"Clouds"},mods);
        select(false,0);
    }
    bool writePlanet(const planet::Settings &next){
        // Same private working directory as the game renderer.
        char temp[]="planet-filter.XXXXXX";
        int fd=mkstemp(temp);
        bool ok=false;
        if(fd>=0){
            std::string value=next.serialize();
            bool wrote=write(fd,value.data(),value.size())==ssize_t(value.size());
            ok=close(fd)==0&&wrote&&std::rename(temp,planet::file)==0;
            if(!ok)unlink(temp);
        }
        if(ok)saved=next;
        return ok;
    }
    void save(int setting){
        bool ok=writePlanet(setting<0?planet::Settings{}:preset());
        if(ok&&setting<0){mode=0;fx=0;angle=saved.angle;clouds=true;}
        message=ok?"Guardado para el próximo inicio":"No se pudo guardar";
        dirty=true;
    }
    static constexpr int menuX=W-268, menuY=202, rowY=menuY+46;
    static constexpr int lightRow=80;
    void reloadDamage(){
        damageView.load(archive,item(),mods,subject);
        if(replacement)damageView.matchVents(replacement->surface(),subject.model);
        dirty=true;
    }
    void toggleDamage(){
        damagePage=!damagePage;
        compareHulls=lightPage=hullPage=false;
        if(damagePage)reloadDamage();
        dirty=true;
    }
    void setDamage(int section,unsigned stage){
        if(section<0&&stage==0)damageView.impacts={};
        if(section<0)damageView.stages.fill(stage);
        else damageView.stages[section]=stage;
        reloadDamage();
    }
    static constexpr int damageRows=rowY+64,damageFx=damageRows+174;
    void damagePanel(){
        auto &t=ui;
        const int x=menuX;
        constexpr unsigned colors[]={0x68e5e0,0xffcf72,0xff914f,0xff6961};
        constexpr const char *sections[]={"Casco","Centro","Lateral A","Lateral B"};
        constexpr const char *sabreSections[]={"Platillo","Centro","Góndola I","Góndola II"};
        t.box(x,menuY,244,expanded?504:40,ink,.96);
        t.box(x,menuY,244,2,colors[2]);
        t.text(x+14,menuY+27,legacyDrawn?"DAÑOS   /   LEGACY":"DAÑOS   /   FLOTA",14,colors[2],true);
        t.text(x+192,menuY+27,expanded?"E   −":"E   +",14,white,true);
        if(expanded){
            t.text(x+13,rowY+11,"DAÑO BASE   /   TODA LA NAVE",12,muted,true);
            for(unsigned i=0;i<4;++i){
                bool active=std::all_of(damageView.stages.begin(),damageView.stages.end(),[i](unsigned n){return n==i;});
                t.box(x+8+58*i,rowY+18,55,32,active?colors[i]:slate);
                t.text(x+13+58*i,rowY+39,damage::stages[i],12,active?ink:colors[i],true);
            }
            for(int i=0;i<4;++i){
                int y=damageRows+39*i;
                t.box(x+8,y,228,35,slate);
                t.text(x+16,y+23,(item().group==55?sabreSections:sections)[i],13,white,true);
                for(unsigned j=0;j<4;++j){
                    bool active=damageView.stages[i]==j;
                    t.box(x+107+j*32,y+3,29,29,active?colors[j]:ink);
                    t.text(x+117+j*32,y+22,std::to_string(j),13,active?ink:muted,true);
                }
            }
            t.text(x+13,damageFx-2,"EFECTOS   /   B",12,muted,true);
            for(int i=0;i<4;++i){
                int y=damageFx+8+40*i;
                bool on=damageView.effects&(1u<<i);
                t.box(x+8,y,228,36,on?0x163344:slate);
                t.text(x+16,y+23,"F"+std::to_string(i+1),13,cyan,true);
                t.text(x+46,y+23,damage::labels[i],14,on?white:muted,true);
                t.box(x+202,y+11,26,13,on?cyan:0x445b70);
                t.box(x+(on?217:204),y+13,9,9,ink);
            }
            t.box(x+8,damageFx+172,228,39,0x183752);
            t.text(x+20,damageFx+197,damageView.effects==damage::all?"T    Apagar efectos":"T    Activar efectos",15,white,true);
        }
        t.box(left+815,801,300,42,0x392e23);
        t.text(left+831,828,"D   Reparar toda la nave",15,gold,true);
        auto hits=damageView.impacts.history.size();
        t.box(left+22,202,290,75,ink,.94);
        t.text(left+38,228,"IMPACTOS    "+std::to_string(hits)+" / "+std::to_string(damage::Impacts::limit),14,gold,true);
        t.text(left+38,256,hits?"Z    Deshacer último impacto":"Clic para disparar",14,hits?cyan:muted,true);
        t.text(left+26,877,wire?"Solo visor    ·    W   Salir de la malla para disparar":
            hits==damage::Impacts::limit?"Límite de impactos    ·    Z   Deshacer    ·    D   Reparar":
            std::string("Solo visor    ·    Clic ")+(split?"en B":"en el casco")+" para disparar    ·    Repetí el impacto para perforar    ·    − / +   Daño general",15,muted,true);
    }
    void damageClick(int x,int y){
        if(y<rowY)expanded=!expanded;
        else if(y>=rowY+18&&y<rowY+50&&x>=8&&x<240)setDamage(-1,(x-8)/58);
        else if(y>=damageRows&&y<damageRows+156&&x>=107&&x<235)setDamage((y-damageRows)/39,(x-107)/32);
        else if(y>=damageFx+8&&y<damageFx+168)toggle((y-damageFx-8)/40);
        else if(y>=damageFx+172&&y<damageFx+211)toggleAll();
    }
    void shipPanel(){
        auto &t=ui;
        const int x=menuX;
        unsigned mask=hullPage?body.preview.mask:lighting.preview.mask;
        const auto &amount=hullPage?body.preview.amount:lighting.preview.percent;
        unsigned savedMask=hullPage?body.saved.mask:lighting.saved.mask;
        bool pending=hullPage?!(body.preview==body.saved):!(lighting.preview==lighting.saved);
        t.box(x,menuY,244,expanded?426:40,ink,.96);
        t.box(x,menuY,244,2,cyan);
        t.text(x+14,menuY+27,hullPage?"CASCO 3D   /   B":"ILUMINACIÓN   /   B",14,cyan,true);
        t.text(x+192,menuY+27,expanded?"E   −":"E   +",14,white,true);
        if(expanded){
            constexpr unsigned accents[]={0xff786b,0x6deaff,0xffd38c,cyan};
            for(int i=0;i<4;i++){
                const int y=rowY+i*lightRow;
                const bool on=mask&(1u<<i);
                const unsigned accent=on?(hullPage?cyan:accents[i]):muted;
                t.box(x+8,y,228,75,on?0x163344:slate);
                t.text(x+15,y+22,"F"+std::to_string(i+1),13,accent,true);
                t.text(x+43,y+22,hullPage?hull::labels[i]:i==0&&item().group!=55&&item().group!=34?"Impulso":sabre::labels[i],14,on?white:muted,true);
                t.box(x+202,y+10,26,13,on?accent:0x445b70);
                t.box(x+(on?217:204),y+12,9,9,on?ink:white);
                t.box(x+16,y+49,78,4,0x394e64);
                bool detail=hullPage&&i==0;
                t.box(x+16,y+49,78.*amount[i]/(detail?3:200),4,accent);
                t.text(x+104,y+56,std::to_string(amount[i])+(detail?" / 3":" %"),13,accent,true);
                for(int k=0;k<2;k++){
                    t.box(x+162+35*k,y+35,31,31,ink,.74);
                    t.text(x+171+35*k,y+56,k?"+":"−",17,white,true);
                }
            }
            t.box(x+8,rowY+324,228,44,0x183752);
            t.text(x+20,rowY+352,mask==sabre::all?"T    Apagar todos":"T    Activar todos",15,white,true);
        }
        t.box(left+815,801,300,42,0x392e23);
        t.text(left+831,828,std::string(hullPage?"G   Aplicar casco a ":"G   Aplicar luces a ")+item().label,15,gold,true);
        t.text(left+26,877,"En el juego    ·    "+std::to_string(__builtin_popcount(savedMask))+
               (hullPage?" / 4    ·    D   Restablecer casco":" / 4    ·    D   Restablecer iluminación"),15,muted,true);
        t.text(left+680,877,message.empty()&&pending?"Cambios sin aplicar":message,15,cyan,true);
    }
    void orbitPanel(){
        auto &t=ui;
        auto &p=*profile();
        bool moon=p.group==106;
        const char *labels[]={moon?"Regolito Hapke":"Océano Cox-Munk","Rayleigh + Mie",
            moon?"Polvo 3D":"Nubes 3D","Sombra del relieve",moon?"Sombra del polvo":"Sombra de nubes",
            "Luz de rebote","Eclipse simulado","Exposición AgX",moon?"Polvo alto":"Cirros","Teselación"};
        int x=menuX;
        t.box(x,menuY,244,expanded?504:40,ink,.96);
        t.box(x,menuY,244,2,cyan);
        t.text(x+14,menuY+27,"PLANETA   /   B",14,cyan,true);
        t.text(x+192,menuY+27,expanded?"E   −":"E   +",14,white,true);
        if(expanded){
            for(int i=0;i<10;i++){
                int y=rowY+i*36;
                bool enabled=orbitSettings().mask&(1u<<i),locked=i>=8&&version<46;
                t.box(x+8,y,228,33,enabled?0x163344:slate);
                t.text(x+15,y+22,"F"+std::to_string(i+1),13,enabled?cyan:muted,true);
                t.text(x+47,y+22,labels[i],13,enabled?white:muted,true);
                if(i>=8)t.text(x+170,y+22,"4.6",12,gold,true);
                if(locked)t.text(x+207,y+22,"—",13,muted,true);
                else{
                    t.box(x+202,y+10,26,13,enabled?cyan:0x445b70);
                    t.box(x+(enabled?217:204),y+12,9,9,enabled?ink:white);
                }
            }
            int y=rowY+360;
            t.text(x+14,y+30,"Sol   "+std::to_string(p.preview.angle)+"°",15,white,true);
            for(int i=0;i<2;i++){
                t.box(x+143+i*48,y+7,44,34,slate);
                t.text(x+157+i*48,y+30,i?"+":"−",18,cyan,true);
            }
            t.box(x+8,y+50,228,38,0x183752);
            t.text(x+21,y+75,orbitSettings().mask==orbit::available(version)?"T    Apagar todos":"T    Activar todos",15,white,true);
        }
        t.box(left+815,801,300,42,0x392e23);
        t.text(left+831,828,"G   Aplicar a "+std::string(item().label),15,gold,true);
        t.text(left+26,877,"En el juego    ·    "+std::to_string(__builtin_popcount(p.saved.mask&orbit::available(version)))+
            " / "+std::to_string(version>=46?10:8)+"    ·    D   Restablecer este planeta",15,muted,true);
        t.text(left+680,877,message.empty()&&!(p.saved==p.preview)?"Cambios sin aplicar":message,15,cyan,true);
    }
    void effectsPanel(){
        auto &t=ui;
        const int x=menuX;
        t.box(x,menuY,244,expanded?442:40,ink,.95);
        t.box(x,menuY,244,2,cyan);
        bool hdPage=materialUI();
        if(hasPack()&&!fleet){
            t.box(left+296,21,250,38,0x183752);
            t.text(left+310,46,hdPage?"H    Ver efectos del planeta":"H    Ver materiales HD",14,cyan,true);
        }
        t.text(x+14,menuY+27,hdPage?"MATERIAL HD   /   B":"EFECTOS   /   B",14,cyan,true);
        t.text(x+192,menuY+27,expanded?"E   −":"E   +",14,white,true);
        if(!expanded)return;
        int row=0;
        for(auto m:planet::modules){
            const int y=rowY+40*row++;
            bool enabled=hdPage?(library.pack[slot].mask&(1u<<(row-1))):(fx&m.bit);
            const char *label=hdPage?hd::labels[row-1]:m.label;
            if(hdPage&&hd::oceanWorld(slot)&&row==4)label="Océano / Fresnel";
            if(hdPage&&!fleet&&!hd::oceanWorld(slot)&&row==4)label="Brillo mineral";
            if(hdPage&&(hd::gasWorld(slot)||slot==hd::Storm)&&row==4)label="Reflejo de nubes";
            if(hdPage&&slot==hd::Storm&&row==7)label="Plasma";
            if(hdPage&&slot==hd::Moon&&row==7)label="Grietas térmicas";
            t.box(x+8,y,228,37,enabled?0x163344:slate);
            t.text(x+16,y+24,"F"+std::to_string(row),13,enabled?cyan:muted,true);
            t.text(x+46,y+24,label,14,enabled?white:muted,true);
            t.box(x+202,y+12,26,13,enabled?cyan:0x445b70);
            t.box(x+(enabled?217:204),y+14,9,9,enabled?ink:white);
        }
        const int y=rowY+280;
        if(hdPage){
            auto &pack=library.pack[slot];
            if(pack.available4K||pack.prefer2K){
                for(int i=0;i<2;++i){
                    if(!i&&!pack.available4K)continue;
                    bool active=pack.mask&(i?hd::scaled:hd::fourK);
                    int button=x+8+i*116;
                    t.box(button,y+5,112,40,active?0x453224:slate);
                    const char *label=i?"U  1080p":pack.proceduralSource.empty()?"K    4K":"K  4K ↑";
                    t.text(button+13,y+31,label,15,active?gold:white,true);
                }
            }else t.text(x+19,y+31,"Sin variante 4K",15,muted,true);
        }else{
            t.text(x+14,y+30,"Sol   "+std::to_string(angle)+"°",15,white,true);
            for(int i=0;i<2;++i){
                t.box(x+143+i*48,y+7,44,34,slate);
                t.text(x+157+i*48,y+30,i?"+":"−",18,cyan,true);
            }
        }
        bool all=hdPage?(library.pack[slot].mask&hd::all)==hd::all:fx==planet::all;
        t.box(x+8,y+54,228,40,0x183752);
        t.text(x+21,y+80,all?"T    Apagar todos":"T    Activar todos",15,white,true);
    }
    badlands::Flight flight;
    std::unique_ptr<preview::Effects> effects;
    bool fxPage=false,shield=false,dominion=false,paused=false,dragFX=false;
    enum Comparison {Both,Enhanced,Original} comparison=Both;
    int seam=cx;
    float elapsed=0,lastTime=0,hitX=.14f,hitY=.35f;
    void showEffects(bool shields){
        fxPage=true;
        shield=shields;
        sliding=rotating=aiming=dragFX=false;
        paused=false;
        elapsed=0;
        lastTime=seconds;
        dirty=true;
    }
    void fxKey(int k){
        if(k==SDLK_b||k==SDLK_ESCAPE||k==SDLK_TAB)fxPage=false;
        if(k==SDLK_1||k==SDLK_2)showEffects(k==SDLK_2);
        if(k==SDLK_UP||k==SDLK_DOWN)showEffects(!shield);
        if(k==SDLK_a)comparison=comparison==Both?Enhanced:Both;
        if(k==SDLK_o)comparison=comparison==Original?Both:Original;
        if(k==SDLK_SPACE){paused=!paused;lastTime=seconds;}
        if(k==SDLK_RETURN||k==SDLK_KP_ENTER){elapsed=0;paused=false;lastTime=seconds;}
        if(k==SDLK_f&&shield){dominion=!dominion;elapsed=.25f;}
        if(!shield){
            if(k==SDLK_LEFT||k==SDLK_RIGHT)flight.yaw+=k==SDLK_LEFT?-.045f:.045f;
            if(k==SDLK_w||k==SDLK_s)flight.advance(k==SDLK_w?1200.f:-1200.f);
        }
        if(k==SDLK_r){flight={};seam=cx;comparison=Both;hitX=.14f;hitY=.35f;elapsed=0;}
        dragFX=false;
        dirty=true;
    }
    void effectsClick(int x,int y){
        if(x<left){
            if(y>=102&&y<142){
                if(x>=230)fxKey(SDLK_b);
                else{fxPage=false;select(x>=148,0);}
            }else if(y>=165&&y<255)showEffects(y>=210);
            else if(shield&&y>=300&&y<342)fxKey(SDLK_f);
            else if(y>=807&&y<849)fxKey(SDLK_b);
        }else if(y>=801&&y<843){
            int button=(x-left-24)/275;
            if(x>=left+24&&button<4&&(x-left-24)%275<263)fxKey(std::array<int,4>{SDLK_o,SDLK_a,SDLK_SPACE,SDLK_RETURN}[button]);
        }else if(y>=top&&y<bottom){
            if(comparison==Both&&std::abs(x-seam)<16)dragFX=true;
            else if(shield){
                float a=(x-cx)/((W-left)*.364f),b=(cy-y)/((bottom-top)*.32f);
                if(a*a+b*b<=1.f){
                    hitX=a;hitY=b;
                    fxKey(SDLK_RETURN);
                }
            }
        }
    }
    void effectsPanelUI(){
        auto &t=ui;
        t.text(24,187,"01",13,shield?muted:gold,true);
        t.text(24,232,"02",13,shield?gold:muted,true);
        for(int i=0;i<2;++i){
            int y=165+i*45;
            t.box(53,y,224,40,i==shield?0x193348:slate);
            if(i==shield)t.box(53,y,3,40,gold);
            t.text(66,y+26,i?"Impacto de escudo":"Badlands",16,i==shield?white:muted,true);
        }
        t.text(24,286,"EFECTOS   /   SOLO VISOR",13,cyan,true);
        if(shield){
            t.box(18,300,260,42,slate);
            t.text(30,327,dominion?"F    Escudo del Dominio":"F    Escudo de la Federación",15,white,true);
            t.text(24,381,"Hacé clic sobre el escudo",15,white);
            t.text(24,405,"para mover el impacto.",15,white);
            t.text(24,454,"A    Secuencia original",15,gold,true);
            t.text(24,480,"B    Onda y halo de energía",15,cyan,true);
        }else{
            t.text(24,327,"A    Capas del juego",15,gold,true);
            t.text(24,353,"B    Tormenta de plasma",15,cyan,true);
            t.text(24,395,"Vórtices, filamentos y luz",15,white);
            t.text(24,420,"entre dos capas de nubes.",15,white);
            t.text(24,470,"← →    Girar la cámara",15,cyan,true);
            t.text(24,498,"W / S    Avanzar o retroceder",15,white);
        }
        t.text(24,695,"Arrastrá el separador",15,white);
        t.text(24,720,"para comparar la escena.",15,white);
        t.text(24,767,"R    Restablecer",15,muted,true);
        t.box(18,807,260,42,slate);
        t.text(34,834,"B    Volver al modelo",15,cyan,true);
        if(comparison==Both){
            t.box(seam,top,1,bottom-top,white,.75);
            t.box(seam-15,cy-18,31,36,0x183752);
            t.text(seam-11,cy+6,"‹  ›",16,cyan,true);
        }
        if(comparison!=Enhanced){
            t.box(left+24,top+22,158,38,ink,.88);
            t.text(left+40,top+47,shield?"A    Original":"A    Capas base",16,gold,true);
        }
        if(comparison!=Original){
            t.box(W-204,top+22,180,38,ink,.88);
            t.text(W-188,top+47,shield?"B    Escudo HD":"B    Plasma HD",16,cyan,true);
        }
        const char *buttons[]={shield?"O    Original":"O    Capas base",comparison==Both?"A    Ver mejora":"A    Comparar",
                               paused?"Espacio    Reanudar":"Espacio    Pausar",shield?"Enter    Disparar":"Enter    Reiniciar"};
        for(int i=0;i<4;i++){
            int x=left+24+275*i;
            bool on=(!i&&comparison==Original)||(i==1&&comparison==Enhanced)||(i==2&&paused);
            t.box(x,801,263,42,on?cyan:slate);
            t.text(x+16,828,buttons[i],15,on?ink:white,true);
        }
        t.text(left+25,877,shield?"Sabre     /     BOLT 145     ·     11 cuadros por facción":"Badlands     /     BOLT 141     ·     4 texturas originales",15,muted,true);
    }
    void panel(){
        auto &t=ui;
        cairo_set_operator(t.cr,CAIRO_OPERATOR_CLEAR);cairo_paint(t.cr);
        cairo_set_operator(t.cr,CAIRO_OPERATOR_OVER);
        t.box(0,0,W,top,ink);t.box(0,0,left,H,ink);t.box(left,bottom,W-left,H-bottom,ink);
        t.box(0,0,W,3,cyan);t.box(0,top-1,W,1,slate);t.box(left-1,top,1,H-top,slate);
        t.text(25,40,"RETROPRISM",23,white,true);t.text(26,61,"VISOR DE MODELOS",12,cyan,true);
        t.text(left+30,48,"Dominion Wars",23,white,true);
        t.text(W-246,45,"USA 1.01    /    OpenGL "+std::to_string(version/10)+"."+std::to_string(version%10),15,muted,true);
        const char *tabs[]={"Planetas","Flota","FX"};
        for(int k=0;k<3;++k){
            int x=k==0?18:k==1?148:230,w=k==0?129:k==1?81:48;
            bool active=k==(fxPage?2:int(fleet));
            t.box(x,102,w,40,active?0x1a3949:slate);
            t.text(x+(k==0?19:12),128,tabs[k],16,active?cyan:muted,true);
            if(active)t.box(x,140,w,2,cyan);
        }
        if(fxPage){
            effectsPanelUI();
            t.upload();dirty=false;
            return;
        }
        for(int row=0;row<rows();++row){
            const int i=firstRow()+row,y=159+rowStride()*row;
            if(i==index){t.box(16,y,262,rowStride(),0x193348);t.box(16,y,3,rowStride(),gold);}
            t.text(29,y+25,(i<9?"0":"")+std::to_string(i+1),13,i==index?gold:muted,true);
            auto entry=(fleet?ships:worlds)[i];
            t.text(65,y+25,entry.label,16,i==index?white:0xbcd1e2,i==index);
            if(hd::slotForGroup(entry.group)>=0)t.text(235,y+24,"HD",12,cyan,true);
        }
        t.box(24,724,242,1,slate);
        t.text(24,766,"VISTA  /  3D",13,cyan,true);
        t.text(24,790,"Arrastrar para girar",16,white);
        t.text(24,816,"Botón derecho para mover",16,white);
        t.text(24,842,"Rueda para acercar",16,white);
        t.text(24,876,"R   Restablecer     W   Malla",15,muted,true);
        t.box(18,710,260,36,originalOnly?gold:slate);
        t.text(29,734,originalOnly?"O   Volver a la vista previa":"O   Ver original completo",15,originalOnly?ink:white,true);
        if(hdShip()&&!originalOnly&&!damagePage){
            t.box(left+22,199,216,36,compareHulls?0x193348:slate,.96);
            t.text(left+36,223,compareHulls?(showEdges?"W   Ocultar aristas":"W   Mostrar aristas"):"M   Comparar cascos",15,cyan,true);
        }
        if(split&&!originalOnly){
            t.box(divider,top,1,bottom-top,white,.72);
            t.box(divider-15,723,31,30,0x183752);
            t.text(divider-11,744,"‹  ›",16,cyan,true);
            t.box(left+24,728,damagePage?194:132,34,ink,.92);
            t.text(left+39,751,damagePage?"A   Daño original":"A   Original",15,gold,true);
            t.box(W-169,728,145,34,ink,.92);std::string label=labels[mode];
            if(hasPack()&&(library.pack[slot].mask&1))
                label=library.pack[slot].mask&hd::scaled?"Color 2K":library.pack[slot].mask&hd::fourK?"Color 4K":"Color HD";
            if(legacyDrawn)label="Legacy";
            if(compareHulls)label=body.preview.level()?"Casco ×"+std::to_string(1u<<(2*body.preview.level())):"Casco ×1";
            if(damagePage&&!legacyDrawn)label=damageView.effects?"Daño HD":"Sin efectos";
            t.text(W-154,751,"B   "+label,15,cyan,true);
        }
        t.box(left+22,99,290,92,ink,.8);
        t.text(left+38,133,item().label,23,white,true);
        auto &visible=showingDamage()?damageView.ship:subject;
        auto &img=visible.model.images.front();
        int triangles=0;
        for(auto &p:visible.model.parts)triangles+=p.triangles.size()/3;
        std::string geometry=std::to_string(triangles)+" triángulos";
        if(legacyDrawn||previewTriangles>unsigned(triangles))
            geometry=std::to_string(triangles)+" → "+std::to_string(previewTriangles)+" tris";
        int resolution=img.w;
        if(!damagePage&&hasPack()&&(library.pack[slot].mask&1))
            resolution=library.pack[slot].colorSize();
        if(legacyDrawn)resolution=replacement->tileSize;
        if(originalOnly){
            geometry=std::to_string(triangles)+" triángulos";
            resolution=subject.originalW;
        }
        t.text(left+38,157,geometry+"    ·    "+std::to_string(resolution)+" × "+std::to_string(originalOnly?subject.originalH:resolution==img.w?img.h:resolution),13,muted);
        t.text(left+38,178,"BOLT  "+std::to_string(item().group)+" / "+std::to_string(item().index)+"     ·     "+std::to_string(int(zoom*100))+" %",13,cyan,true);
        t.box(W-224,149,200,38,ink,.9);
        t.text(W-210,174,warm?"L   Luz de misión":"L   Luz neutra",15,warm?gold:muted,true);
        if(!fleet&&index==0){
            t.box(W-268,99,244,38,ink,.9);
            bool high=!originalOnly&&hasPack()&&!cloud.replaced&&library.pack[slot].useClouds4K();
            std::string name=originalOnly?"Nubes originales":"C   Nubes originales";
            if(high)name=library.pack[slot].mask&hd::scaled?"C   Nubes 2K":"C   Nubes 4K";
            t.text(W-254,124,name+((originalOnly||clouds)?"  ON":"  OFF"),15,(originalOnly||clouds)?cyan:muted,true);
        }
        t.box(left,bottom,W-left,1,0x22405a);
        if(originalOnly){
            t.box(left+24,728,272,34,ink,.92);
            t.text(left+39,751,"Original   ·   Sin mejoras",15,gold,true);
            t.box(left+815,801,300,42,slate);
            t.text(left+831,828,"O   Volver a la vista previa",15,white,true);
            if(profile()){
                t.box(left+25,801,353,42,0x392e23);
                t.text(left+39,828,"G   Usar original en el juego",15,gold,true);
                t.box(left+396,801,395,42,slate);
                t.text(left+410,828,"D   Recuperar las mejoras guardadas",15,white,true);
                t.text(left+26,877,profile()->original?"En el juego    ·    Original":"En el juego    ·    Mejoras permitidas",15,muted,true);
                t.text(left+560,877,message,15,cyan,true);
            }else{
                t.text(left+26,828,"Modelo y texturas del archivo original   ·   Sin filtros ni reemplazos",16,white,true);
                t.text(left+26,877,"L   Cambiar iluminación del visor     ·     R   Restablecer la cámara",15,muted,true);
            }
            t.upload();dirty=false;
            return;
        }

        if(legacyDrawn&&!damagePage){
            t.text(left+26,827,item().group==55?"Legacy    ·    U.S.S. Yeager    /    NCC-61947":
                   item().group==31?"Legacy    ·    U.S.S. Achilles    /    NCC-22376":
                   item().group==39?"Legacy    ·    Unión Cardassiana    /    Clase Galor":
                   item().group==44?"Legacy    ·    Dominio    /    Jem’Hadar Warship":
                   item().group==49?"Legacy    ·    Dominio    /    Jem’Hadar Strike":
                   item().group==64?"Legacy    ·    Transporte    /    Carguero":
                   item().group==45?"Legacy    ·    Dominio    /    Caza Jem’Hadar":
                   item().group==48?"Legacy    ·    U.S.S. Appalachia    /    NCC-52136":
                   item().group==40?"Legacy    ·    Unión Cardassiana    /    Clase Hideki":
                   "Legacy    ·    Color, relieve, reflejos y luces del casco",17,cyan,true);
            t.text(left+26,877,"O   Ver original     ·     V   Vista de proa     ·     L   Cambiar iluminación",15,muted);
        }else for(int k=0;k<4;++k){
            int x=left+25+k*145;
            t.box(x,801,136,42,k==mode?cyan:slate);
            t.text(x+12,828,std::to_string(k+1)+"   "+labels[k],15,k==mode?ink:white,true);
        }
        t.box(left+613,801,184,42,slate);
        t.text(left+628,828,split?"A   Vista completa":"A   Comparar",15,white,true);
        if(profile()){
            if(profile()->original)t.text(left+25,215,"Juego en modo original   ·   O / D para salir",14,gold,true);
            t.box(left+560,21,228,38,orbitPage?cyan:0x183752);
            t.text(left+575,46,orbitPage?"P    Volver":"P    Módulos planetarios",14,orbitPage?ink:cyan,true);
        }
        if(hdShip()){
            t.box(left+282,21,188,38,lightPage?cyan:0x183752);
            t.text(left+295,46,lightPage?"I    Volver":"I    Iluminación",14,lightPage?ink:cyan,true);
            t.box(left+480,21,168,38,hullPage?cyan:0x183752);
            t.text(left+493,46,hullPage?"J    Volver":"J    Casco 3D",14,hullPage?ink:cyan,true);
            t.box(left+658,21,178,38,0x183752);
            t.text(left+671,46,"V    Vista de proa",14,cyan,true);
        }
        if(fleet){
            t.box(W-224,99,200,38,damagePage?gold:0x183752);
            t.text(W-210,124,damagePage?"X   Volver":"X   Daños",15,damagePage?ink:gold,true);
        }
        if(legacyDrawn&&!damagePage){t.upload();dirty=false;return;}
        if(damagePage)damagePanel();
        else if(shipPage())shipPanel();
        else if(orbitPage)orbitPanel();
        else if(materialUI()){
            effectsPanel();
            auto &pack=library.pack[slot];
            t.box(left+815,801,300,42,0x392e23);
            t.text(left+831,828,"G   Aplicar a "+std::string(item().label),15,gold,true);
            std::string resolution=pack.colorLabel(pack.saved);
            t.text(left+26,877,"En el juego    ·    "+resolution+"    ·    "+std::to_string(__builtin_popcount(pack.saved&hd::all))+" / 7    ·    D   Quitar material",15,muted,true);
            t.text(left+680,877,message.empty()&&(pack.mask!=pack.saved||(slot==hd::Moon&&clouds!=saved.cloudLayer))?"Cambios sin aplicar":message,15,cyan,true);
        }else if(!fleet){
            effectsPanel();
            t.box(left+815,801,300,42,0x392e23);
            t.text(left+831,828,"G   Aplicar a planetas del juego",15,gold,true);
            t.text(left+26,877,"En el juego    ·    "+std::string(saved.mode<0?"Según F1":labels[saved.mode])+"    ·    "+std::to_string(__builtin_popcount(saved.effects))+" efectos"+"       D   Volver a F1",15,muted,true);
            bool pending=!(saved==preset())&&(saved.mode>=0||fx||mode||!clouds);
            t.text(left+680,877,message.empty()&&pending?"Cambios sin aplicar":message,15,cyan,true);
        }else t.text(left+25,877,"Los filtros de la flota solo afectan a esta vista.",15,muted);
        t.upload();dirty=false;
    }
    int sx(int x)const{return x*width/W;}
    int sy(int y)const{return y*height/H;}
    void object(Canvas &canvas,const Object &obj,bool atmosphere){
        float a=cos(yaw),b=sin(yaw),c=cos(pitch),d=sin(pitch);
        const bool forwardZ=fleet&&catalog::forwardZ(item().group);
        auto turn=[&](float x,float y,float z){
            // Use one camera for the archive, the replacement and picking.
            if(!fleet){float north=-y;y=z;z=north;}
            else{
                if(forwardZ){float up=y;y=-z;z=up;}
                if(forwardZ||catalog::forwardNegativeY(item().group))x=-x;
            }
            float depth=b*x+a*y;
            return std::array<float,3>{a*x-b*y,c*z+d*depth,d*z-c*depth};
        };
        auto *pack=!damagePage&&!originalOnly&&!atmosphere&&hasPack()&&library.pack[slot].mask?&library.pack[slot]:nullptr;
        // A shattered planet is lit by its own normals, like a hull.
        const bool solid=fleet||hd::wreck(slot);
        std::vector<Point> points;
        // Expand the cloud shell in all three dimensions. Scaling only the
        // screen axes leaves coplanar patches around the center of the disk.
        float shell=atmosphere?1.029f:1.f;
        float radius=(fleet?335.f:276.f)*zoom*shell;
        for(auto &part:obj.model.parts)for(auto &v:part.triangles){
            auto p=turn((v.x-obj.x)*obj.scale,(v.y-obj.y)*obj.scale,(v.z-obj.z)*obj.scale);
            auto n=solid?turn(v.nx,v.ny,v.nz):p;
            float q=1.f/(1.f-p[2]*shell*.13f);
            float light=std::clamp(fleetSun.x*n[0]+fleetSun.y*n[1]+fleetSun.z*n[2],0.f,1.f);
            unsigned value=unsigned((fleet?.44f+.56f*light:.30f+.70f*light)*255);
            if(atmosphere)value=unsigned(value*.62f);
            // The first mission uses a warm 0xffd764 tint on these draws.
            unsigned tint=0xff000000|value*0x10101u;
            if(warm)tint=0xff000000|(value<<16)|((value*215/255)<<8)|(value*100/255);
            points.push_back({cx+panX+p[0]*radius*q,cy+panY-p[1]*radius*q,
                              .5f-p[2]*shell*.4f,q,tint,pack&&solid?planet::Vec{n[0],n[1],n[2]}.unit().pack():0,v.u,v.v});
        }
        if(showingDamage()){
            if(!replacement||wire)damageView.projected=points;
            else{
                auto &projected=damageView.projected;
                projected.clear();
                for(auto &v:replacement->surface().parts.front().triangles){
                    auto p=turn((v.x-obj.x)*obj.scale,(v.y-obj.y)*obj.scale,(v.z-obj.z)*obj.scale);
                    float q=1.f/(1.f-p[2]*.13f);
                    projected.push_back({cx+panX+p[0]*radius*q,cy+panY-p[1]*radius*q,.5f-p[2]*.4f,q,0,0,0,0});
                }
            }
        }
        Planet enhanced{};
        if(!originalOnly&&!solid&&!atmosphere&&(fx||pack||orbitSettings().mask))
            enhanced=planet::prepare(points,0,points.size(),preset(),item().group,cx+panX,cy+panY,pack!=nullptr,orbitSettings());
        HullPose pose;
        bool refined=false;
        legacyDrawn=false;
        bool useLegacy=replacement&&!wire&&!compareHulls&&!lightPage&&!hullPage;
        legacyInterior=0;
        if(useLegacy){
            // Use the exact viewer transform even when a stage removes
            // archive sections or the two models use different UVs.
            pose.viewer=true;pose.center[0]=cx+panX;pose.center[1]=cy+panY;
            for(int i=0;i<4;++i){
                auto p=turn((i==3?-obj.x:float(i==0))*obj.scale,
                            (i==3?-obj.y:float(i==1))*obj.scale,
                            (i==3?-obj.z:float(i==2))*obj.scale);
                pose.rows[0][i]=radius*p[0];pose.rows[1][i]=radius*p[1];
                pose.rows[2][i]=(i==3?.5f:0)-.4f*p[2];
                pose.rows[3][i]=(i==3?1.f:0)-.13f*p[2];
            }
            refined=true;
        }else if(!damagePage&&!originalOnly&&hdShip()&&body.preview.mask){
            if(!ship)ship=std::make_unique<hull::Model>(archive,item());
            ship->prepare(body.preview.level());
            refined=ship->mesh.triangles()&&ship->alignment.fit(points.data(),points.size(),cx+panX,cy+panY,true,pose);
        }
        pose.tint[0]=1;pose.tint[1]=warm?215.f/255:1;pose.tint[2]=warm?100.f/255:1;
        if(!atmosphere)previewTriangles=refined?(useLegacy?replacement->triangles():ship->mesh.triangles()):enhanced.triangles();
        canvas.begin(points.data(),points.size(),W,H);
        bool damaged=showingDamage()&&!wire&&damageView.active();
        // Isolate mesh changes. Both sides sample the same material and filter.
        // Dedicated ship lights and their bloom stay out of this comparison.
        bool lit=!useLegacy&&!damagePage&&!compareHulls&&hdShip()&&!wire&&lighting.preview.mask;
        auto pass=[&](int x0,int x1,int filter,bool preview){
            glScissor(sx(x0),height-sy(bottom),sx(x1)-sx(x0),sy(bottom)-sy(top));
            auto bindSheet=[&](unsigned image){
                if(!solid||(!preview&&!compareHulls))return;
                if(lit)canvas.shipLights(lighting.preview.levels(),seconds,item().group,library.pack[slot+image].lamps);
                if(!pack)return;
                auto &sheet=library.pack[slot+image];
                sheet.mask=pack->mask;
                sheet.bind(canvas,slot+image,true);
            };
            if(preview&&refined){
                if(useLegacy){
                    auto marks=damaged?damageView.legacyMarks(seconds):legacy::Scars{};
                    legacyInterior=replacement->draw(pose,W,H,true,marks,illumination);
                    legacyDrawn=true;
                    return;
                }
                ship->ranges([&](unsigned image,unsigned first,unsigned count){
                    bindSheet(image);
                    canvas.hull(ship->mesh,pose,body.preview.factors(),obj.textures[image],
                                Depth|WriteDepth|planet::modes[filter],first,count);
                });
                return;
            }
            if(preview&&enhanced.count){
                canvas.globe(enhanced,obj.textures.front(),Depth|WriteDepth|planet::modes[filter],seconds);
                return;
            }
            unsigned offset=0;
            for(auto &part:obj.model.parts){
                unsigned flags=Depth|(atmosphere?Add:WriteDepth)|planet::modes[filter];
                bindSheet(part.image);
                GLuint original=obj.originals[part.image];
                if(preview&&damaged){
                    unsigned field=damageView.stages[part.section]?damageView.fields[part.image]:0;
                    canvas.damage(field,damageView.effects,seconds);
                }
                canvas.draw(offset,part.triangles.size(),!preview&&original?original:obj.textures[part.image],flags);
                offset+=part.triangles.size();
            }
        };
        if(originalOnly){pass(left,W,0,false);return;}
        if(compareHulls&&showEdges)canvas.meshOverlay(true);
        if(split)pass(left,divider,compareHulls?mode:0,false);
        bool bloom=(useLegacy&&refined&&illumination.bloom)||(lit&&(lighting.preview.mask&8))||(damaged&&(damageView.effects&damage::Heat));
        if(bloom){
            if(!glow||glowWidth!=width||glowHeight!=height){
                glow=std::make_unique<PostProcess>(canvas.context(),width,height,height);
                glowWidth=width;glowHeight=height;
            }
            // Preserve the background and the left archive view. Only side B
            // writes to the selected-light attachment and receives the halo.
            glow->begin(true,true);
        }
        bool highCloud=atmosphere&&clouds&&!obj.replaced&&hasPack()&&library.pack[slot].useClouds4K();
        if(highCloud)library.pack[slot].bindClouds(canvas);
        if(pack&&!solid)pack->bind(canvas,slot,true);
        if(damaged&&!useLegacy&&!damageView.impacts.scars.empty())
            damageView.bindImpacts(canvas,turn,cx+panX,cy+panY,radius,seconds);
        if(!atmosphere||clouds)pass(split?divider:left,W,mode,true);
        if(damaged){
            canvas.clearImpacts();
            canvas.damage(0,0,0);
            if(damageView.effects&damage::Sparks)
                damageView.sparks(canvas,turn,cx+panX,cy+panY,radius,seconds);
        }
        if(compareHulls&&showEdges)canvas.meshOverlay(false);
        if(pack||highCloud)canvas.endMaterial();
        if(lit)canvas.shipLights({},0);
        if(bloom&&legacyDrawn&&illumination.bloom)
            glow->filterSelection([&](unsigned scene,unsigned selected,int w,int h,int bottom){
                fleetGlow.apply(context,scene,selected,w,h,sx(split?divider:left),bottom);
            });
        if(bloom)glow->finish(0,false,false,sx(split?divider:left));
    }
    void draw(Canvas &canvas){
        glViewport(0,0,width,height);
        glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        bg.draw(canvas);
        if(fxPage){
            if(!effects)effects=std::make_unique<preview::Effects>(canvas.context(),archive);
            if(!paused)elapsed+=std::max(0.f,seconds-lastTime);
            lastTime=seconds;
            glViewport(sx(left),height-sy(bottom),width-sx(left),sy(bottom)-sy(top));
            float dividerFX=comparison==Original?1.f:comparison==Enhanced?0.f:float(seam-left)/(W-left);
            effects->draw(canvas,shield,dominion,elapsed,dividerFX,hitX,hitY,flight);
            glViewport(0,0,width,height);
        }else{
            drawModel(canvas);
        }
        if(dirty)panel();
        ui.draw(canvas);
        if(glGetError())throw std::runtime_error("Viewer OpenGL error");
    }
    void drawModel(Canvas &canvas){
        glEnable(GL_SCISSOR_TEST);
        if(wire&&!compareHulls&&!originalOnly)glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
        object(canvas,showingDamage()?damageView.ship:subject,false);
        if(!fleet&&!index&&(originalOnly||clouds||split)&&(!wire||originalOnly))object(canvas,cloud,true);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glDisable(GL_SCISSOR_TEST);
    }
    void click(int x,int y){
        if(fxPage){effectsClick(x,y);return;}
        if(x>=230&&x<278&&y>=102&&y<142){showEffects(false);return;}
        aiming=false;
        message.clear();
        if((x>=18&&x<278&&y>=710&&y<746)||(originalOnly&&x>=left+815&&y>=801&&y<843)){
            originalOnly=!originalOnly;
        }else if(x<left){
            if(y>=102&&y<142)select(x>=148,0);
            int stride=rowStride();
            if(y>=159&&y<159+stride*rows())select(fleet,firstRow()+(y-159)/stride);
        }else if(originalOnly){
            if(profile()&&y>=801&&y<843&&x>=left+25&&x<left+378)apply(false);
            else if(profile()&&y>=801&&y<843&&x>=left+396&&x<left+791)apply(true);
            else if(x>=W-224&&y>=149&&y<187)warm=!warm;
            else if(y>=top&&y<bottom)rotating=true;
        }else if(y>=801&&y<843){
            int col=x-left;
            if(col>=25&&col<605)mode=(col-25)/145;
            else if(col>=613&&col<797)split=!split;
            else if(col>=815)apply(damagePage);
        }else if(x>=W-224&&y>=149&&y<187)warm=!warm;
        else if(hdShip()&&!damagePage&&x>=left+22&&x<left+238&&y>=199&&y<235){
            if(compareHulls)showEdges=!showEdges;
            else compareFleet();
        }
        else if(fleet&&x>=W-224&&x<W-24&&y>=99&&y<137)toggleDamage();
        else if(!fleet&&!index&&x>=W-268&&y>=99&&y<137)clouds=!clouds;
        else if(profile()&&x>=left+560&&x<left+788&&y>=21&&y<59)orbitPage=!orbitPage;
        else if(hdShip()&&x>=left+658&&x<left+836&&y>=21&&y<59)bowView();
        else if(hdShip()&&x>=left+282&&x<left+470&&y>=21&&y<59)switchShipPage(false);
        else if(hdShip()&&x>=left+480&&x<left+648&&y>=21&&y<59)switchShipPage(true);
        else if(damagePage&&x>=left+22&&x<left+312&&y>=202&&y<277){
            if(y>=233)damageView.impacts.undo();
        }
        else if(damagePage&&x>=menuX&&x<menuX+244&&y>=menuY&&y<menuY+(expanded?504:40))
            damageClick(x-menuX,y);
        else if(shipPage()&&x>=menuX&&x<menuX+244&&y>=menuY&&y<menuY+(expanded?426:40)){
            int offset=y-rowY;
            if(offset<0)expanded=!expanded;
            else if(offset<320){
                int pos=offset%lightRow,row=offset/lightRow;
                if(pos<32)toggle(row);
                else if(pos>=35&&pos<66&&x>=menuX+162&&x<menuX+228){
                    int sign=x<menuX+196?-1:1;
                    if(hullPage)body.preview.adjust(row,sign);
                    else lighting.preview.adjust(row,sign*10);
                }
            }else if(offset>=324&&offset<368)toggleAll();
        }
        else if(!orbitPage&&!fleet&&hasPack()&&x>=left+296&&x<left+546&&y>=21&&y<59)changeMaterialPage();
        else if((!fleet||materialUI())&&x>=menuX&&x<menuX+244&&y>=menuY&&y<menuY+(expanded?(orbitPage?504:442):40)){
            int offset=y-rowY;
            if(offset<0)expanded=!expanded;
            else if(orbitPage){
                if(offset<360)toggle(offset/36);
                else if(offset>=410&&offset<448)toggleAll();
                else if(offset>=367&&offset<401&&x>=menuX+143)rotateSun(x<menuX+191?-15:15);
            }
            else if(offset<280)toggle(offset/40);
            else if(offset>=334&&offset<374)toggleAll();
            else if(materialUI()&&offset>=285&&offset<325)
                variant(x<menuX+122?hd::fourK:hd::scaled);
            else if(offset>=287&&offset<321&&x>=menuX+143)rotateSun(x<menuX+191?-15:15);
        }else if(y>=top&&y<bottom){
            sliding=split&&abs(x-divider)<19;
            rotating=!sliding;
            aiming=damagePage&&!wire&&rotating&&(!split||x>divider);
            aimX=x;aimY=y;
        }
        dirty=true;
    }
    bool handle(SDL_Event e){
        if(e.type==SDL_QUIT)return false;
        if(fxPage){
            if(e.type==SDL_KEYDOWN){
                int key=e.key.keysym.sym;
                if(key==SDLK_F12)return false;
                if(!e.key.repeat||key==SDLK_LEFT||key==SDLK_RIGHT||key==SDLK_w||key==SDLK_s)
                    fxKey(key);
            }
            if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT)
                effectsClick(e.button.x*W/width,e.button.y*H/height);
            if(e.type==SDL_MOUSEBUTTONUP)dragFX=false;
            if(e.type==SDL_MOUSEMOTION&&dragFX){
                seam=std::clamp(e.motion.x*W/width,left+60,W-60);
                dirty=true;
            }
            return true;
        }
        if(e.type==SDL_KEYDOWN){
            int k=e.key.keysym.sym;
            if(e.key.repeat&&k!=SDLK_MINUS&&k!=SDLK_PLUS&&k!=SDLK_EQUALS&&
               k!=SDLK_KP_MINUS&&k!=SDLK_KP_PLUS&&k!=SDLK_UP&&k!=SDLK_DOWN&&
               k!=SDLK_LEFT&&k!=SDLK_RIGHT)return true;
            message.clear();
            if(k==SDLK_b){showEffects(false);return true;}
            if(k==SDLK_o){originalOnly=!originalOnly;dirty=true;return true;}
            if(originalOnly&&(k==SDLK_g||k==SDLK_d)){apply(k==SDLK_d);return true;}
            if(originalOnly&&k!=SDLK_ESCAPE&&k!=SDLK_F12&&k!=SDLK_r&&k!=SDLK_l&&
               k!=SDLK_TAB&&k!=SDLK_UP&&k!=SDLK_DOWN&&k!=SDLK_LEFT&&k!=SDLK_RIGHT)return true;
            if(k==SDLK_x&&fleet)toggleDamage();
            if(damagePage){
                if(k==SDLK_z)damageView.impacts.undo();
                int step=(k==SDLK_PLUS||k==SDLK_EQUALS||k==SDLK_KP_PLUS)-(k==SDLK_MINUS||k==SDLK_KP_MINUS);
                if(step){
                    for(auto &n:damageView.stages)n=std::clamp(int(n)+step,0,3);
                    reloadDamage();
                }
            }
            if(k==SDLK_v&&hdShip())bowView();
            if(k==SDLK_i&&hdShip())switchShipPage(false);
            if(k==SDLK_j&&hdShip())switchShipPage(true);
            if(k==SDLK_m&&hdShip()){
                if(compareHulls)switchShipPage(true);
                else compareFleet();
            }
            if(k==SDLK_p&&profile())orbitPage=!orbitPage;
            if(k==SDLK_h&&!fleet&&hasPack())changeMaterialPage();
            if((k==SDLK_k||k==SDLK_u)&&materialUI())variant(k==SDLK_k?hd::fourK:hd::scaled);
            if(damagePage||shipPage()||!fleet||materialUI()){
                if(k==SDLK_e)expanded=!expanded;
                if(k==SDLK_t)toggleAll();
                if(k>=SDLK_F1&&k<=((damagePage||shipPage())?SDLK_F4:orbitPage?SDLK_F10:SDLK_F7))toggle(k-SDLK_F1);
                if(!fleet&&(k==SDLK_MINUS||k==SDLK_KP_MINUS))rotateSun(-15);
                if(!fleet&&(k==SDLK_PLUS||k==SDLK_EQUALS||k==SDLK_KP_PLUS))rotateSun(15);
            }
            if(k==SDLK_ESCAPE||k==SDLK_F12)return false;
            if(k>=SDLK_1&&k<=SDLK_4)mode=k-SDLK_1;
            if(k==SDLK_UP||k==SDLK_LEFT)select(fleet,index-1);
            if(k==SDLK_DOWN||k==SDLK_RIGHT)select(fleet,index+1);
            if(k==SDLK_TAB)select(!fleet,0);
            if(k==SDLK_a)split=!split;
            if(k==SDLK_w){
                if(compareHulls)showEdges=!showEdges;
                else wire=!wire;
            }
            if(k==SDLK_l)warm=!warm;
            if(k==SDLK_c&&!fleet&&!index)clouds=!clouds;
            if(k==SDLK_r)reset();
            if(k==SDLK_g)apply(false);
            if(k==SDLK_d)apply(true);
            dirty=true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT)
            click(e.button.x*W/width,e.button.y*H/height);
        if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT){
            if(aiming&&showingDamage()&&!wire&&std::abs(e.button.x*W/width-aimX)<4&&std::abs(e.button.y*H/height-aimY)<4){
                damageView.fire(aimX,aimY,seconds,legacyDrawn?&replacement->surface():nullptr);
                dirty=true;
            }
            aiming=sliding=rotating=false;
        }
        if(e.type==SDL_MOUSEMOTION){
            auto m=e.motion;
            if(sliding){divider=std::clamp(m.x*W/width,left+60,W-60);dirty=true;}
            if(aiming&&(std::abs(m.x*W/width-aimX)>=4||std::abs(m.y*H/height-aimY)>=4))aiming=false;
            if(rotating&&!aiming){yaw+=m.xrel*.009f;pitch-=m.yrel*.009f;}
            if(m.state&SDL_BUTTON_RMASK){panX+=m.xrel*float(W)/width;panY+=m.yrel*float(H)/height;}
        }
        if(e.type==SDL_MOUSEWHEEL){
            zoom=std::clamp(zoom*powf(1.13f,e.wheel.y),.35f,10.f);dirty=true;
        }
        return true;
    }
};

void capture(Context &ctx,const std::string &path){
    std::vector<unsigned char> pixels(W*H*4);
    ctx.readBGRA(pixels.data(),W,H);
    auto surface=cairo_image_surface_create_for_data(pixels.data(),CAIRO_FORMAT_RGB24,W,H,4*W);
    auto status=cairo_surface_write_to_png(surface,path.c_str());
    cairo_surface_destroy(surface);
    if(status!=CAIRO_STATUS_SUCCESS)throw std::runtime_error(cairo_status_to_string(status));
}
void run(SDL_Window *win,const char *test,const char *scene){
    Context ctx(win,getenv("DW_GL33")?33:46);
    Canvas canvas(ctx,Canvas::Mode::Viewer);
    Viewer view(ctx,test!=nullptr);
    if(scene&&!strcmp(scene,"--check-legacy")){
        int rendered=0,installed=0;
        for(unsigned i=0;i<std::size(ships);++i){
            installed+=bool(std::ifstream(legacy::file(ships[i].group)));
            view.select(true,i);
            if(!view.replacement)continue;
            view.split=true;
            view.draw(canvas);
            require(view.legacyDrawn);
            capture(ctx,std::string(test)+"-"+std::to_string(view.item().group)+"-split.png");
            view.split=false;
            // Compare the two projected hulls without textures, bloom or UI
            // affecting coverage. Different meshes need not match exactly.
            auto silhouette=[&](bool archive){
                view.originalOnly=archive;
                view.draw(canvas);
                require(view.legacyDrawn!=archive);
                std::vector<unsigned char> depth(W*H);
                glReadPixels(0,0,W,H,GL_DEPTH_COMPONENT,GL_UNSIGNED_BYTE,depth.data());
                return depth;
            };
            view.illumination.bloom=false;
            auto original=silhouette(true);
            auto legacyDepth=silhouette(false);
            unsigned common=0,occupied=0;
            for(size_t j=0;j<original.size();++j){
                common+=original[j]<255&&legacyDepth[j]<255;
                occupied+=original[j]<255||legacyDepth[j]<255;
            }
            fprintf(stderr,"Legacy %d silhouette %.1f%%\n",view.item().group,100.f*common/std::max(1u,occupied));
            require(occupied>1000&&common*100>occupied*(view.item().group==36?90:60));
            view.illumination.bloom=true;
            view.bowView();
            view.draw(canvas);
            require(view.legacyDrawn&&glGetError()==GL_NO_ERROR);
            capture(ctx,std::string(test)+"-"+std::to_string(view.item().group)+".png");
            view.toggleDamage();
            view.expanded=false;
            view.draw(canvas);
            auto &preview=view.damageView;
            auto &model=view.replacement->surface();
            auto read=[&]{
                std::vector<unsigned> pixels(W*H);
                ctx.readBGRA(reinterpret_cast<unsigned char*>(pixels.data()),W,H);
                return pixels;
            };
            auto clean=read();
            if(view.item().group==55){
                // Badlands sunlight must warm the Yeager without multiplying
                // the whole hull by the original blue coefficient (100/255).
                view.warm=true;
                view.draw(canvas);
                auto warm=read();
                unsigned neutralBlue=0,warmBlue=0;
                for(int y=cy-160;y<cy+160;++y)for(int x=cx-240;x<cx+240;++x){
                    int i=y*W+x;
                    unsigned b=clean[i]&255, r=(clean[i]>>16)&255;
                    if(r<65||r>190||std::abs(int(r)-int(b))>35)continue;
                    neutralBlue+=b;
                    warmBlue+=warm[i]&255;
                }
                require(warmBlue<neutralBlue&&warmBlue*4>neutralBlue*3);
                view.warm=false;
            }
            if(legacy::blenderHull(view.item().group)||view.item().group==36){
                // Keep camera and time fixed while isolating each lighting pass.
                require(view.replacement->tileSize==1024);
                auto difference=[&](const std::vector<unsigned> &reference){
                    view.draw(canvas);
                    require(view.legacyDrawn&&glGetError()==GL_NO_ERROR);
                    auto pixels=read();
                    unsigned delta=0;
                    for(int y=cy-160;y<cy+160;++y)for(int x=cx-240;x<cx+240;++x)
                        delta+=reference[y*W+x]!=pixels[y*W+x];
                    return delta;
                };
                auto &rig=view.illumination;
                rig.shadows=false;
                unsigned shadows=difference(clean);
                rig.shadows=true;
                rig.bloom=false;
                unsigned bloom=difference(clean);
                rig.bloom=true;
                for(int i=0;i<6;++i)
                    rig.flashes.push_back({350.f+20*i,190,1.f/.87f,{.05f,.1f,.22f}});
                rig.limit=7;
                view.draw(canvas);
                auto seven=read();
                rig.limit=8;
                unsigned eighth=difference(seven);
                auto eight=read();
                rig.flashes.push_back({400,223,1.f/.87f,{1,0,0}});
                unsigned overflow=difference(eight);
                fprintf(stderr,"Legacy %s pixels: shadow %u bloom %u eighth %u overflow %u\n",
                        view.item().label,shadows,bloom,eighth,overflow);
                require(shadows>20&&bloom>20&&eighth>20&&!overflow);
                rig.flashes.clear();
                require(!difference(clean));
            }
            // Aim at a real triangle, including the hollow center of DS9.
            int x=cx,y=cy;
            for(int k=0;k<45 && preview.impacts.scars.empty();++k){
                x=cx+((k%5)-2)*34;
                y=cy+((k/5)-4)*29;
                preview.fire(x,y,view.seconds,&model);
            }
            require(preview.impacts.scars.size()==1);
            view.draw(canvas);
            auto scorched=read();
            unsigned changed=0;
            for(int row=y-12;row<=y+12;++row)for(int col=x-12;col<=x+12;++col)
                changed+=clean[row*W+col]!=scorched[row*W+col];
            require(view.legacyDrawn&&!view.legacyInterior&&changed>12);
            for(int j=0;j<3;++j)preview.fire(x,y,view.seconds,&model);
            view.seconds+=.47f;view.dirty=true;view.draw(canvas);
            require(view.legacyDrawn&&view.legacyInterior&&preview.impacts.scars.size()==1);
            require(preview.impacts.scars.front().strength==4);
            std::string path=std::string(test)+"-"+std::to_string(view.item().group);
            capture(ctx,path+"-breach.png");
            view.yaw+=.55f;view.seconds+=4;view.draw(canvas);
            require(view.legacyDrawn&&view.legacyInterior);
            capture(ctx,path+"-rotated.png");
            preview.impacts.undo();
            view.setDamage(-1,3);view.draw(canvas);
            require(view.legacyDrawn&&view.legacyInterior);
            view.setDamage(-1,0);view.draw(canvas);
            require(view.legacyDrawn&&!view.legacyInterior&&preview.impacts.scars.empty());
            view.toggleDamage();
            view.originalOnly=true;
            view.draw(canvas);
            require(!view.legacyDrawn);
            view.originalOnly=false;
            ++rendered;
        }
        fprintf(stderr,"Legacy: %d models rendered with GL %d\n",rendered,ctx.version);
        require(rendered&&rendered==installed);
        return;
    }
    if(scene){
        view.showEffects(!strcmp(scene,"--shields"));
        if(!strcmp(scene,"--check-fx")){
            auto readStage=[&]{
                view.draw(canvas);
                std::vector<unsigned> pixels(W*H);
                ctx.readBGRA(reinterpret_cast<unsigned char*>(pixels.data()),W,H);
                return pixels;
            };
            auto frame=[&](const char *label){
                auto pixels=readStage();
                capture(ctx,std::string(test)+label+".png");
                return pixels;
            };
            auto compare=[&](const auto &both,const auto &a,const auto &b){
                int changes=0;
                // Exclude labels and the movable separator from the readback.
                for(int y=H-bottom+8;y<H-top-80;y+=2)for(int x=left+8;x<W-8;x+=2){
                    if(std::abs(x-cx)<20)continue;
                    int i=y*W+x;
                    require(both[i]==(x<cx?a[i]:b[i]));
                    changes+=a[i]!=b[i];
                }
                require(changes>1000);
            };
            view.seconds=.65f;
            auto storm=frame("-badlands");
            view.fxKey(SDLK_SPACE);
            view.seconds=1.1f;
            auto still=readStage();
            require(view.elapsed==.65f&&still[(H-cy)*W+1050]==storm[(H-cy)*W+1050]);
            view.fxKey(SDLK_a);auto plasma=frame("-plasma");
            // Pause the flow to test camera motion in isolation.
            view.fxKey(SDLK_RIGHT);require(readStage()!=plasma);
            view.fxKey(SDLK_LEFT);require(readStage()==plasma);
            view.fxKey(SDLK_w);require(readStage()!=plasma);
            view.fxKey(SDLK_s);require(readStage()==plasma);
            view.fxKey(SDLK_o);compare(storm,frame("-clouds"),plasma);
            view.fxKey(SDLK_r);
            view.fxKey(SDLK_SPACE);view.seconds+=.5f;
            auto moving=readStage();
            int changed=0;
            for(int y=160;y<700;y+=8)for(int x=cx+32;x<W-32;x+=8)
                changed+=moving[y*W+x]!=still[y*W+x];
            require(changed>1000);
            view.fxKey(SDLK_r);view.click(102,226);
            require(view.shield&&!view.paused);
            view.seconds+=.27f;auto strike=frame("-shield");
            view.fxKey(SDLK_a);auto wave=frame("-wave");
            view.fxKey(SDLK_o);compare(strike,frame("-shield-original"),wave);
            view.fxKey(SDLK_f);
            view.click(720,350);
            require(view.dominion&&view.elapsed==0&&view.hitX<0);
            view.comparison=Viewer::Enhanced;
            view.seconds+=.19f;frame("-dominion");
            view.fxKey(SDLK_b);require(!view.fxPage);
            view.draw(canvas);
            fprintf(stderr,"OpenGL %d: effect comparisons passed\n",ctx.version);
            return;
        }
    }
    if(!scene&&!test&&getenv("DW_LEGACY_FLEET")){
        view.select(true,0);
        view.bowView();
    }
    if(test){
        for(auto &pack:view.library.pack)pack.mask=0;
        view.originalOnly=view.profiles.moon.original=view.profiles.earth.original=false;
        view.profiles.moon.preview=view.profiles.earth.preview={};
        view.fx=0;view.clouds=true;view.angle=145;view.mode=3;
        auto key=[&](int k){
            SDL_Event e{};
            e.type=SDL_KEYDOWN;
            e.key.keysym.sym=k;
            view.handle(e);
        };
        key(SDLK_TAB);require(view.fleet&&view.item().group==55);
        key(SDLK_DOWN);require(view.item().group==32);
        key(SDLK_TAB);key(SDLK_a);require(!view.fleet&&!view.split);
        key(SDLK_a);key(SDLK_c);require(!view.clouds);key(SDLK_c);
        view.click(cx,cy);
        SDL_Event motion{};
        motion.type=SDL_MOUSEMOTION;motion.motion.x=710;
        view.handle(motion);require(view.divider==710);
        view.click(cx+150,cy);
        motion.motion.xrel=44;float start=view.yaw;
        view.handle(motion);require(view.yaw!=start);
        SDL_Event wheel{};wheel.type=SDL_MOUSEWHEEL;wheel.wheel.y=2;
        view.handle(wheel);require(view.zoom>1);
        key(SDLK_r);require(view.zoom==1&&view.divider==cx);
        key(SDLK_w);key(SDLK_l);view.draw(canvas);require(view.wire&&view.warm);
        key(SDLK_w);key(SDLK_l);
        std::string prefix=test;
        for(bool fleet:{false,true}){
            for(int i=0;i<(fleet?int(std::size(ships)):int(std::size(worlds)));i++){
                view.select(fleet,i);
                view.draw(canvas);
                if(!i||getenv("DW_VIEWER_ALL"))
                    capture(ctx,prefix+"-"+std::to_string(view.item().group)+".png");
            }
        }
        view.select(false,0);
        key(SDLK_l);key(SDLK_a);view.draw(canvas);
        capture(ctx,prefix+"-mission.png");
        key(SDLK_a);key(SDLK_l);
        view.zoom=2.5f;
        for(int i=0;i<4;++i){
            key(SDLK_1+i);require(view.mode==i);view.draw(canvas);
            capture(ctx,prefix+"-filter"+std::to_string(i)+".png");
        }
        // Compare exactly the same UVs at high magnification, excluding UI.
        auto sample=[&](int filter){
            key(SDLK_1+filter);
            view.draw(canvas);
            std::vector<unsigned> pixels(128*128);
            glReadPixels(cx+38,H-cy,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        auto raw=sample(0),linear=sample(1),cubic=sample(3);
        require(raw!=linear&&linear!=cubic&&sample(0)==raw);
        // Read only the globe, excluding the controls and the divider.
        auto globePixels=[&](bool leftOnly=false){
            view.draw(canvas);
            int w=leftOnly?288:580;
            std::vector<unsigned> pixels(w*560);
            glReadPixels(cx-290,H-cy-280,w,560,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        view.select(false,1);view.materialPage=false;
        key(SDLK_a);key(SDLK_4);
        auto base=globePixels();
        for(unsigned i=0;i<std::size(planet::modules);++i){
            key(SDLK_F1+i);
            require(view.fx==planet::modules[i].bit);
            auto pixels=globePixels();
            size_t changed=0;
            for(size_t j=0;j<base.size();++j)changed+=base[j]!=pixels[j];
            fprintf(stderr,"%s: %zu changed pixels\n",planet::modules[i].key,changed);
            require(changed>10);
            view.click(Viewer::menuX+80,Viewer::rowY+40*i+10);
            require(!view.fx&&globePixels()==base);
        }
        // The outer shell must never tint the center of the solid disk.
        key(SDLK_F2);
        auto air=globePixels();
        for(int y=265;y<295;++y)for(int x=275;x<305;++x){
            int i=y*580+x;
            require(int(air[i]&255)-int(base[i]&255)<10);
        }
        key(SDLK_F2);
        key(SDLK_t);require(view.fx==planet::all);
        auto combined=globePixels();
        capture(ctx,prefix+"-earth.png");
        view.seconds=10;
        require(globePixels()!=combined);
        view.seconds=0;
        key(SDLK_MINUS);require(view.angle==130&&globePixels()!=combined);
        key(SDLK_PLUS);require(view.angle==145&&globePixels()==combined);
        for(size_t i=0;i<std::size(worlds);i++){
            view.select(false,i);
            view.draw(canvas);
            if(view.subject.replaced||view.slot<hd::Luna)continue;
            require(view.materialUI()&&!hd::ship(view.slot));
            auto &pack=view.library.pack[view.slot];
            const auto savedMask=pack.mask;
            pack.mask=0;
            const auto local=globePixels();
            key(SDLK_t);
            require(pack.mask==hd::all&&globePixels()!=local);
            if(pack.available4K){
                key(SDLK_k);
                require(pack.colorSize()==4096&&(pack.mask&hd::fourK));
                view.draw(canvas);
                key(SDLK_u);
                require(pack.colorSize()==2048&&(pack.mask&hd::scaled));
                view.draw(canvas);
            }
            pack.mask=savedMask;
        }
        view.select(false,0);view.materialPage=false;
        key(SDLK_t);key(SDLK_a);
        auto original=globePixels(true);
        key(SDLK_t);key(SDLK_c);
        require(globePixels(true)==original);
        capture(ctx,prefix+"-effects.png");
        key(SDLK_TAB);
        auto ship=globePixels();
        view.fx=0;
        require(globePixels()==ship);
        auto checkSize=[](GLuint texture,int width){
            GLint previous=0,w=0,h=0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
            glBindTexture(GL_TEXTURE_2D,texture);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            glBindTexture(GL_TEXTURE_2D,previous);
            require(w==width&&h==width);
        };
        for(int slot=0;slot<=hd::Moon;slot++){
            view.select(slot==hd::Sabre,slot==hd::Earth?1:0);
            if(view.subject.replaced){
                fprintf(stderr,"External PNG overrides %s, skipping material check\n",hd::names[slot]);
                continue;
            }
            require(view.materialUI()&&view.slot==slot);
            auto &pack=view.library.pack[slot];
            pack.mask=0;
            if(slot!=hd::Sabre){
                key(SDLK_h);require(!view.materialUI());
                key(SDLK_h);require(view.materialUI());
            }
            view.split=false;view.clouds=true;
            auto baseline=globePixels();
            if(slot==hd::Moon)capture(ctx,prefix+"-badland-moon-base.png");
            for(unsigned row=0;row<std::size(hd::files);row++){
                key(SDLK_F1+row);
                auto sample=globePixels();
                size_t changed=0;
                for(size_t i=0;i<sample.size();i++)changed+=sample[i]!=baseline[i];
                fprintf(stderr,"%s %s: %zu changed pixels\n",hd::names[slot],hd::files[row],changed);
                require(pack.mask==(1u<<row)&&changed>10);
                view.click(Viewer::menuX+80,Viewer::rowY+40*row+10);
                require(pack.mask==0&&globePixels()==baseline);
            }
            key(SDLK_a);
            auto left=globePixels(true);
            key(SDLK_t);require(pack.mask==hd::all&&globePixels(true)==left);
            auto hdPixels=globePixels();
            std::string path=prefix+"-"+hd::names[slot];
            capture(ctx,path+"-hd.png");
            if(pack.available4K){
                key(SDLK_k);
                require((pack.mask&hd::fourK)&&globePixels(true)==left&&globePixels()!=hdPixels);
                capture(ctx,path+"-4k.png");
                if(slot==hd::Moon){
                    auto cloudy=globePixels();
                    if(pack.useClouds4K()&&!view.cloud.replaced){
                        unsigned cloudTexture=pack.clouds4K;
                        pack.clouds4K=0;
                        require(globePixels()!=cloudy&&globePixels(true)==left);
                        pack.clouds4K=cloudTexture;
                    }
                    key(SDLK_c);
                    require(globePixels()!=cloudy&&globePixels(true)==left);
                    capture(ctx,path+"-surface.png");
                    key(SDLK_c);
                    require(globePixels()==cloudy);
                }
                key(SDLK_a);key(SDLK_e);view.zoom=1.45f;
                view.draw(canvas);capture(ctx,path+"-4k-close.png");
                key(SDLK_k);view.draw(canvas);capture(ctx,path+"-hd-close.png");
                key(SDLK_e);key(SDLK_r);key(SDLK_a);
                require(globePixels()==hdPixels);
                view.click(Viewer::menuX+175,Viewer::rowY+300);
                require(pack.mask==(hd::all|hd::scaled)&&globePixels(true)==left);
                checkSize(pack.color4K,2048);
                if(pack.clouds4K)checkSize(pack.clouds4K,2048);
                capture(ctx,path+"-1080p.png");
                key(SDLK_u);require(pack.mask==hd::all&&globePixels()==hdPixels);
            }
            key(SDLK_t);require(!pack.mask);
        }
        for(int i=0;i<2;i++){
            view.select(false,i);
            view.split=false;view.fx=0;view.seconds=0;view.clouds=true;
            view.orbitPage=false;key(SDLK_p);require(view.orbitPage);
            key(SDLK_o);auto archiveOnly=globePixels();
            key(SDLK_o);auto baseline=globePixels();
            for(int row=0;row<10;row++){
                key(SDLK_F1+row);
                unsigned bit=orbit::available(ctx.version)&(1u<<row);
                require(view.orbitSettings().mask==bit);
                auto pixels=globePixels();
                size_t changed=0;
                for(size_t j=0;j<pixels.size();j++)changed+=pixels[j]!=baseline[j];
                fprintf(stderr,"Orbit %d %s: %zu changed pixels\n",view.item().group,orbit::keys[row],changed);
                require(bit?changed>10:changed==0);
                key(SDLK_F1+row);
                require(globePixels()==baseline);
            }
            key(SDLK_a);auto leftSide=globePixels(true);
            key(SDLK_t);
            require(view.orbitSettings().mask==orbit::available(ctx.version)&&globePixels(true)==leftSide);
            auto first=globePixels();
            view.seconds=2;require(first!=globePixels());
            view.seconds=0;key(SDLK_MINUS);
            require(view.orbitSettings().angle==130&&globePixels()!=first);
            key(SDLK_PLUS);require(globePixels()==first);
            if(view.hasPack()){
                auto &pack=view.library.pack[view.slot];
                pack.mask=hd::all;
                if(pack.available4K&&pack.load4K(view.slot))pack.mask|=hd::fourK;
            }
            view.dirty=true;
            require(globePixels(true)==leftSide);
            std::string path=prefix+(i?"-earth":"-badland-moon")+"-orbit";
            capture(ctx,path+".png");
            key(SDLK_o);require(globePixels()==archiveOnly);
            capture(ctx,path+"-original.png");
            key(SDLK_o);key(SDLK_a);key(SDLK_e);view.draw(canvas);capture(ctx,path+"-full.png");
            key(SDLK_e);
            // Keep a second comparison with the same archive color and cloud
            // shell on both sides, without the artistic eclipse and dust.
            if(view.hasPack())view.library.pack[view.slot].mask=0;
            view.profile()->preview.mask=1|2|8|32;
            view.split=true;view.dirty=true;view.draw(canvas);
            capture(ctx,path+"-surface.png");
            key(SDLK_p);require(!view.orbitPage);
        }
        view.select(false,2);key(SDLK_p);require(!view.orbitPage&&!view.orbitSettings().mask);
        view.select(true,0);
        key(SDLK_i);require(view.lightPage);
        key(SDLK_v);
        view.split=false;view.seconds=.24f;
        auto &lights=view.lighting.preview;
        auto &pack=view.library.pack[hd::Sabre];
        pack.mask=0;
        auto plain=globePixels();
        for(int i=0;i<4;i++){
            key(SDLK_F1+i);
            auto pixels=globePixels();
            size_t changed=0;
            for(size_t j=0;j<pixels.size();j++)changed+=pixels[j]!=plain[j];
            fprintf(stderr,"Sabre %s: %zu changed pixels\n",sabre::keys[i],changed);
            require(lights.mask==(1u<<i)&&changed>10);
            if(i<2){
                view.seconds=1.8f;require(globePixels()!=pixels);
                view.seconds=.24f;
            }
            view.click(Viewer::menuX+80,Viewer::rowY+Viewer::lightRow*i+10);
            require(!lights.mask&&globePixels()==plain);
        }
        if(view.hasPack()){
            pack.mask=hd::all;
            if(pack.available4K&&pack.load4K(hd::Sabre))pack.mask|=hd::fourK;
        }
        view.dirty=true;
        auto before=globePixels();
        capture(ctx,prefix+"-sabre-before.png");
        key(SDLK_o);auto stock=globePixels();key(SDLK_o);
        key(SDLK_a);auto leftShip=globePixels(true);
        key(SDLK_t);require(lights.mask==sabre::all&&globePixels(true)==leftShip);
        key(SDLK_o);require(globePixels()==stock);key(SDLK_o);
        key(SDLK_a);
        auto after=globePixels();
        require(after!=before);
        capture(ctx,prefix+"-sabre-lights.png");
        key(SDLK_F4);require(globePixels()!=after);key(SDLK_F4);
        view.click(Viewer::menuX+174,Viewer::rowY+52);
        require(lights.percent[0]==90&&globePixels()!=after);
        view.click(Viewer::menuX+211,Viewer::rowY+52);
        require(lights.percent[0]==100&&globePixels()==after);
        key(SDLK_e);view.zoom=1.5f;view.draw(canvas);
        capture(ctx,prefix+"-sabre-lights-close.png");
        key(SDLK_e);key(SDLK_v);key(SDLK_t);require(globePixels()==before);
        view.click(left+360,42);require(!view.lightPage);
        key(SDLK_i);key(SDLK_t);key(SDLK_DOWN);
        require(!view.lightPage);
        view.select(true,4);
        auto galaxy=globePixels();
        lights={};key(SDLK_i);
        require(view.lightPage&&view.hdShip());
        key(SDLK_i);require(!view.lightPage&&globePixels()==galaxy);
        view.select(true,0);
        key(SDLK_j);key(SDLK_v);require(view.hullPage);
        view.split=false;
        auto &body=view.body.preview;
        if(!(body==hull::Settings{}&&lights==sabre::Settings{}))
            throw std::runtime_error("Sabre check inherited hull or lighting settings after reselection");
        pack.mask=0;
        auto stockHull=globePixels();
        for(int i=0;i<4;i++){
            key(SDLK_F1+i);
            auto pixels=globePixels();
            size_t changed=0;
            for(size_t j=0;j<pixels.size();j++)changed+=pixels[j]!=stockHull[j];
            fprintf(stderr,"Sabre hull %s: %zu changed pixels\n",hull::keys[i],changed);
            require(body.mask==(1u<<i)&&changed>10);
            require(view.previewTriangles==(i?392u:6272u));
            key(SDLK_F1+i);
            require(globePixels()==stockHull);
        }
        if(view.hasPack()){
            pack.mask=hd::all;
            if(pack.available4K&&pack.load4K(hd::Sabre))pack.mask|=hd::fourK;
        }
        lights.mask=sabre::all;
        view.dirty=true;
        auto baseHull=globePixels();
        capture(ctx,prefix+"-hull-before.png");
        key(SDLK_o);auto archiveHull=globePixels();key(SDLK_o);
        key(SDLK_a);auto leftHull=globePixels(true);
        key(SDLK_t);
        require(body.mask==15&&globePixels(true)==leftHull);
        key(SDLK_w);view.draw(canvas);capture(ctx,prefix+"-hull-wire.png");key(SDLK_w);
        key(SDLK_o);require(globePixels()==archiveHull);key(SDLK_o);
        key(SDLK_a);
        auto mediumHull=globePixels();
        require(mediumHull!=baseHull);
        capture(ctx,prefix+"-hull.png");
        view.click(Viewer::menuX+176,Viewer::rowY+50);
        require(globePixels()!=mediumHull&&view.previewTriangles==1568);
        view.click(Viewer::menuX+214,Viewer::rowY+50);
        require(globePixels()==mediumHull);
        view.click(Viewer::menuX+214,Viewer::rowY+50);
        require(globePixels()!=mediumHull&&view.previewTriangles==25088);
        key(SDLK_e);view.zoom=1.5f;view.draw(canvas);capture(ctx,prefix+"-hull-close.png");
        view.zoom=.75f;view.yaw=-.81f;view.pitch=.31f;view.panX=-31;view.panY=21;
        view.draw(canvas);require(view.previewTriangles==25088);
        key(SDLK_e);key(SDLK_v);key(SDLK_t);require(globePixels()==baseHull);
        view.click(left+515,43);require(!view.hullPage);
        key(SDLK_j);key(SDLK_t);view.select(true,4);
        require(!view.hullPage&&globePixels()==galaxy);
        // M follows fleet selection. Its left half keeps the same color map,
        // filtering and camera as B while changing only the hull on B.
        key(SDLK_m);
        require(view.hullPage&&view.compareHulls&&view.split&&view.showEdges);
        key(SDLK_DOWN);
        require(view.compareHulls&&view.hullPage&&view.body.preview.mask==3);
        auto &comparison=view.library.pack[view.slot];
        comparison.mask=1;
        auto grid=globePixels();
        key(SDLK_w);
        require(!view.showEdges&&globePixels()!=grid);
        auto reference=globePixels(true);
        key(SDLK_F1);key(SDLK_F2);
        // Exclude the divider drawn by the split-view interface.
        require(!view.body.preview.mask&&globePixels(true)==reference);
        key(SDLK_a);require(!view.split&&globePixels(true)==reference);
        key(SDLK_w);key(SDLK_m);
        require(!view.compareHulls&&!view.hullPage&&comparison.mask==1);
        for(int number=1;number<int(std::size(ships));++number){
            view.select(true,number);view.split=false;view.pitch=.8f;
            require(view.hdShip()&&view.hasPack());
            if(number==1||number==2){
                key(SDLK_v);
                require(std::cos(view.yaw)>0);
                view.reset();view.pitch=.8f;
            }
            unsigned originalTriangles=0;
            for(auto &part:view.subject.model.parts)originalTriangles+=part.triangles.size()/3;
            auto &material=view.library.pack[view.slot];
            material.mask=0;
            require(view.lighting.preview==sabre::Settings{}&&view.body.preview==hull::Settings{});
            auto stock=globePixels();
            material.mask=hd::all;
            auto shaded=globePixels();require(shaded!=stock);
            require(hd::sheets(view.slot)==int(view.subject.model.images.size()));
            if(view.slot>=hd::Achilles){
                for(int i=0;i<hd::sheets(view.slot);++i)
                    checkSize(view.library.pack[view.slot+i].maps.texture[0],2048);
                key(SDLK_i);key(SDLK_t);require(view.lightPage&&globePixels()!=shaded);
                key(SDLK_j);key(SDLK_t);require(view.hullPage);
                view.draw(canvas);
                require(view.previewTriangles==originalTriangles*16);
                fprintf(stderr,"Fleet %s %u refined triangles\n",view.item().label,unsigned(view.previewTriangles));
                key(SDLK_a);require(view.split);
                view.draw(canvas);
                capture(ctx,prefix+"-"+hd::names[view.slot]+"-fleet.png");
                continue;
            }
            key(SDLK_k);require((material.mask&hd::fourK)&&globePixels()!=shaded);
            for(int n=0;n<hd::sheets(view.slot);++n)checkSize(view.library.pack[view.slot+n].color4K,4096);
            key(SDLK_u);require(material.mask==(hd::all|hd::scaled)&&globePixels()!=shaded);
            for(int n=0;n<hd::sheets(view.slot);++n)checkSize(view.library.pack[view.slot+n].color4K,2048);
            key(SDLK_k);require(material.mask==(hd::all|hd::fourK));
            for(int n=0;n<hd::sheets(view.slot);++n)checkSize(view.library.pack[view.slot+n].color4K,4096);
            auto fullColor=globePixels();
            key(SDLK_i);key(SDLK_t);require(view.lightPage&&globePixels()!=fullColor);
            key(SDLK_j);key(SDLK_t);require(view.hullPage);
            view.draw(canvas);
            fprintf(stderr,"Fleet %s %u refined triangles\n",view.item().label,unsigned(view.previewTriangles));
            require(view.previewTriangles==originalTriangles*16);
            capture(ctx,prefix+"-"+hd::names[view.slot]+"-fleet.png");
        }
        // Damage is a viewer-only mode. Both halves share the same damage
        // geometry, but effects must never affect A or the intact O view.
        view.select(true,0);view.split=false;view.seconds=.65f;
        auto intact=globePixels();
        key(SDLK_x);require(view.damagePage);
        view.setDamage(-1,2);
        view.pitch=.91f;view.zoom=1.10f;
        auto hot=globePixels();
        capture(ctx,prefix+"-damage-sabre.png");
        key(SDLK_a);auto leftDamage=globePixels(true);
        key(SDLK_t);require(!view.damageView.effects&&globePixels(true)==leftDamage);
        key(SDLK_a);auto cold=globePixels();
        require(hot!=cold);
        for(int i=0;i<4;++i){
            key(SDLK_F1+i);auto pixels=globePixels();
            size_t count=0;
            for(size_t j=0;j<pixels.size();++j)count+=pixels[j]!=cold[j];
            fprintf(stderr,"Damage %d: %zu changed pixels\n",i+1,count);
            require(count>0);
            key(SDLK_F1+i);require(globePixels()==cold);
        }
        key(SDLK_t);require(globePixels()==hot);
        view.seconds+=.48f;require(globePixels()!=hot);
        view.click(Viewer::menuX+215,Viewer::damageRows+39*2+15);
        require(view.damageView.stages==Damage{2,2,3,2});
        key(SDLK_a);view.draw(canvas);
        capture(ctx,prefix+"-damage-split.png");
        key(SDLK_o);auto unmodified=globePixels();key(SDLK_o);
        key(SDLK_d);require(view.damageView.stages==Damage{});
        key(SDLK_o);require(globePixels()==unmodified);key(SDLK_o);
        key(SDLK_PLUS);require(view.damageView.stages==Damage{1,1,1,1});
        key(SDLK_MINUS);key(SDLK_a);key(SDLK_x);key(SDLK_r);
        view.seconds=.65f;
        require(!view.damagePage&&globePixels()==intact);
        view.click(W-135,115);
        for(int i=0;i<view.count();++i){
            view.select(true,i);
            for(unsigned level=0;level<=3;++level){
                view.click(Viewer::menuX+26+58*level,Viewer::rowY+30);
                require(view.damageView.stages==Damage{level,level,level,level});
                view.draw(canvas);
                if((i==0||view.item().group==40)&&level==3){
                    view.pitch=.86f;view.zoom=1.02f;view.dirty=true;
                    view.draw(canvas);
                    capture(ctx,prefix+"-critical-"+std::to_string(view.item().group)+".png");
                }
            }
        }
        view.select(true,13);
        require(view.item().group==40);
        view.damageView.stages={2,1,0,0};view.reloadDamage();
        view.pitch=.79f;view.yaw=-.32f;view.zoom=1.12f;view.warm=true;
        view.draw(canvas);capture(ctx,prefix+"-damage-hideki.png");
        key(SDLK_a);view.draw(canvas);capture(ctx,prefix+"-damage-hideki-split.png");
        key(SDLK_a);view.select(true,0);view.warm=false;
        view.damageView.stages={2,0,1,2};view.reloadDamage();
        view.pitch=.49f;view.yaw=-.26f;view.zoom=1.17f;view.panX=-52;
        view.draw(canvas);capture(ctx,prefix+"-damage-mixed.png");
        key(SDLK_d);view.draw(canvas);
        auto &impacts=view.damageView.impacts;
        auto shoot=[&](int x,int y){
            SDL_Event event{};
            event.button.button=SDL_BUTTON_LEFT;
            event.button.x=x;event.button.y=y;
            event.type=SDL_MOUSEBUTTONDOWN;view.handle(event);
            event.type=SDL_MOUSEBUTTONUP;view.handle(event);
        };
        shoot(400,430);require(impacts.history.empty());
        view.split=true;view.dirty=true;
        // Keep the shot counter and its undo label out of the sample.
        auto impactLeft=[&]{
            view.draw(canvas);
            std::vector<unsigned> pixels(240*290);
            glReadPixels(cx-242,H-cy-145,240,290,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        auto leftClean=impactLeft();
        shoot(975,395);require(impacts.scars.size()==1);
        require(impactLeft()==leftClean);
        key(SDLK_a);
        auto crater=globePixels();
        capture(ctx,prefix+"-first-hit.png");
        shoot(975,395);
        require(impacts.scars.size()==1&&impacts.scars[0].strength==2);
        require(globePixels()!=crater);
        key(SDLK_z);require(globePixels()==crater);
        shoot(975,395);shoot(975,395);shoot(975,395);
        shoot(792,425);shoot(792,425);shoot(1060,525);shoot(675,375);
        require(impacts.history.size()==8&&impacts.scars.size()==4);
        view.seconds+=.23f;
        view.draw(canvas);capture(ctx,prefix+"-impacts.png");
        view.yaw+=.62f;view.pitch+=.43f;view.panX=-55;view.seconds+=.48f;
        view.draw(canvas);capture(ctx,prefix+"-impacts-rotated.png");
        const auto &hit=impacts.scars.front();
        auto h=hit.center;
        float forward=std::sin(view.yaw)*h.x+std::cos(view.yaw)*h.y;
        float side=std::cos(view.yaw)*h.x-std::sin(view.yaw)*h.y;
        float up=std::cos(view.pitch)*h.z+std::sin(view.pitch)*forward;
        float depth=std::sin(view.pitch)*h.z-std::cos(view.pitch)*forward;
        float size=335.f*view.zoom/(1.f-.13f*depth);
        auto again=damage::pick(view.damageView.ship.model,view.damageView.projected,
            {view.subject.x,view.subject.y,view.subject.z},view.subject.scale,
            cx+view.panX+side*size,cy+view.panY-up*size,view.seconds);
        require(again&&(again->center-h).dot(again->center-h)<1e-6f);
        key(SDLK_d);require(impacts.history.empty()&&impacts.scars.empty());
        key(SDLK_TAB);require(!view.fleet&&!view.damagePage);
        fprintf(stderr,"OpenGL %d: rendered %zu worlds and %zu fleet models\n",ctx.version,std::size(worlds),std::size(ships));
        return;
    }
    SDL_GL_SetSwapInterval(1);
    SDL_Event event;
    for(;;){
        SDL_GL_GetDrawableSize(win,&view.width,&view.height);
        if(view.width>0&&view.height>0){
            view.seconds=SDL_GetTicks()*.001f;
            view.draw(canvas);
            SDL_GL_SwapWindow(win);
        }
        bool animatePlanet=!view.originalOnly&&!view.fleet&&
            ((view.orbitSettings().mask&(4|16|64|256))||(view.fx&planet::Clouds)||
             (hd::oceanWorld(view.slot)&&(view.library.pack[view.slot].mask&8)));
        if(view.fxPage?!view.paused:(view.animateShip()||animatePlanet)){
            if(!SDL_WaitEventTimeout(&event,25))continue;
        }else if(!SDL_WaitEvent(&event))break;
        do{
            view.seconds=SDL_GetTicks()*.001f;
            if(!view.handle(event))return;
        }while(SDL_PollEvent(&event));
    }
}
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--bake-2k")){
        try{hd::bake2K();return 0;}
        catch(const std::exception &e){fprintf(stderr,"2K bake: %s\n",e.what());return 1;}
    }
    try{hd::bake();}catch(const std::exception &e){
        fprintf(stderr,"HD bake: %s\n",e.what());
        if(argc==2&&!strcmp(argv[1],"--bake-materials"))return 1;
    }
    if(argc==2&&!strcmp(argv[1],"--bake-materials"))return 0;
    if(SDL_Init(SDL_INIT_VIDEO))return 1;
    const char *scene=((argc==2&&(!strcmp(argv[1],"--badlands")||!strcmp(argv[1],"--shields")))||
                       (argc==3&&(!strcmp(argv[1],"--check-fx")||!strcmp(argv[1],"--check-legacy"))))?argv[1]:nullptr;
    const char *test=argc==3&&(!strcmp(argv[1],"--check")||scene)?argv[2]:nullptr;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    auto win=SDL_CreateWindow("RetroPrism | Dominion Wars | Visor 3D",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|(test?SDL_WINDOW_HIDDEN:0));
    retro::windowIcon(win);
    int status=0;
    try{
        if(!win)throw std::runtime_error(SDL_GetError());
        SDL_SetWindowMinimumSize(win,960,600);
        run(win,test,scene);
    }catch(const std::exception &e){
        fprintf(stderr,"Model viewer: %s\n",e.what());
        status=1;
    }
    if(win)SDL_DestroyWindow(win);
    SDL_Quit();
    return status;
}
