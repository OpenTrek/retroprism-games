#include "catalog.hpp"
#include "planet-filter.hpp"
#include "visual/mods.hpp"
#include <cairo.h>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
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
    std::vector<GLuint> textures;
    float x=0,y=0,z=0,scale=1;
    ~Object(){clear();}
    void clear(){
        glDeleteTextures(textures.size(),textures.data());
        textures.clear();
    }
    void load(Archive &archive,Item item,retro::Mods &mods){
        clear();
        model=archive.load(item);
        textures.resize(model.images.size());
        glGenTextures(textures.size(),textures.data());
        for(size_t i=0;i<textures.size();++i){
            auto &img=model.images[i];
            mods.replace(img.pixels,img.w,img.h);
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

struct Viewer {
    Archive archive{"rs/bolts/ds9blt.blt"};
    retro::Mods mods;
    Object subject,cloud;
    Layer bg,ui;
    bool fleet=false,warm=false,split=true,wire=false,clouds=true,dirty=true,sliding=false,rotating=false;
    int index=0,mode=3,divider=cx,saved=planet::load(),width=W,height=H,version;
    float yaw=0,pitch=0,zoom=1,panX=0,panY=0;
    std::string message;
    int count()const{return fleet?std::size(ships):std::size(worlds);}
    Item item()const{return (fleet?ships:worlds)[index];}
    void reset(){
        yaw=fleet?-.50f:(index==0?2.7f:.32f);pitch=fleet?.65f:.21f;zoom=1;
        panX=panY=0;divider=cx;dirty=true;
    }
    void select(bool ship,int number){
        fleet=ship;index=(number+count())%count();
        subject.load(archive,item(),mods);
        message.clear();reset();
    }
    explicit Viewer(int gl):version(gl){
        bg.sky();cloud.load(archive,{126,3,"Clouds"},mods);
        select(false,0);
    }
    void save(int setting){
        // Same private working directory as the game renderer.
        char temp[]="planet-filter.XXXXXX";
        int fd=mkstemp(temp);
        bool ok=false;
        if(fd>=0){
            std::string value=std::string(setting<0?"default":planet::names[setting])+"\n";
            bool wrote=write(fd,value.data(),value.size())==ssize_t(value.size());
            ok=close(fd)==0&&wrote&&std::rename(temp,planet::file)==0;
            if(!ok)unlink(temp);
        }
        if(ok)saved=setting;
        message=ok?"Guardado para el próximo inicio":"No se pudo guardar";
        dirty=true;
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
        for(int k=0;k<2;++k){
            int x=18+130*k;
            t.box(x,102,129,40,k==fleet?0x1a3949:slate);
            t.text(x+19,128,k?"Flota":"Planetas",16,k==fleet?cyan:muted,true);
            if(k==fleet)t.box(x,140,129,2,cyan);
        }
        for(int i=0;i<count();++i){
            int y=159+39*i;
            if(i==index){t.box(16,y,262,37,0x193348);t.box(16,y,3,37,gold);}
            t.text(29,y+25,(i<9?"0":"")+std::to_string(i+1),13,i==index?gold:muted,true);
            t.text(65,y+25,(fleet?ships:worlds)[i].label,16,i==index?white:0xbcd1e2,i==index);
        }
        t.box(24,724,242,1,slate);
        t.text(24,758,"VISTA  /  3D",13,cyan,true);
        t.text(24,790,"Arrastrar para girar",16,white);
        t.text(24,816,"Botón derecho para mover",16,white);
        t.text(24,842,"Rueda para acercar",16,white);
        t.text(24,876,"R   Restablecer     W   Malla",15,muted,true);
        if(split){
            t.box(divider,top,1,bottom-top,white,.72);
            t.box(divider-15,723,31,30,0x183752);
            t.text(divider-11,744,"‹  ›",16,cyan,true);
            t.box(left+24,728,132,34,ink,.92);t.text(left+39,751,"A   Original",15,gold,true);
            t.box(W-169,728,145,34,ink,.92);t.text(W-154,751,std::string("B   ")+labels[mode],15,cyan,true);
        }
        t.box(left+22,99,290,92,ink,.8);
        t.text(left+38,133,item().label,23,white,true);
        auto &img=subject.model.images.front();
        int triangles=0;
        for(auto &p:subject.model.parts)triangles+=p.triangles.size()/3;
        t.text(left+38,157,std::to_string(triangles)+" triángulos    ·    "+std::to_string(img.w)+" × "+std::to_string(img.h),14,muted);
        t.text(left+38,178,"BOLT  "+std::to_string(item().group)+" / "+std::to_string(item().index)+"     ·     "+std::to_string(int(zoom*100))+" %",13,cyan,true);
        t.box(W-224,149,200,38,ink,.9);
        t.text(W-210,174,warm?"L   Luz de misión":"L   Luz neutra",15,warm?gold:muted,true);
        if(!fleet&&index==0){
            t.box(W-180,99,156,38,ink,.9);
            t.text(W-165,124,clouds?"C   Nubes  ON":"C   Nubes  OFF",15,clouds?cyan:muted,true);
        }
        t.box(left,bottom,W-left,1,0x22405a);
        for(int k=0;k<4;++k){
            int x=left+25+k*145;
            t.box(x,801,136,42,k==mode?cyan:slate);
            t.text(x+12,828,std::to_string(k+1)+"   "+labels[k],15,k==mode?ink:white,true);
        }
        t.box(left+613,801,184,42,slate);
        t.text(left+628,828,split?"A   Vista completa":"A   Comparar",15,white,true);
        if(!fleet){
            t.box(left+815,801,300,42,0x392e23);
            t.text(left+831,828,"G   Aplicar a planetas del juego",15,gold,true);
            t.text(left+26,877,"En el juego    ·    "+std::string(saved<0?"Según F1":labels[saved])+"       D   Volver a F1",15,muted,true);
            t.text(left+680,877,message,15,cyan,true);
        }else t.text(left+25,877,"Los filtros de la flota solo afectan a esta vista.",15,muted);
        t.upload();dirty=false;
    }
    int sx(int x)const{return x*width/W;}
    int sy(int y)const{return y*height/H;}
    void object(Canvas &canvas,const Object &obj,bool atmosphere){
        float a=cos(yaw),b=sin(yaw),c=cos(pitch),d=sin(pitch);
        auto turn=[&](float x,float y,float z){
            // The planet meshes use -Y as north, while ships use Z as up.
            if(!fleet){float north=-y;y=z;z=north;}
            float depth=b*x+a*y;
            return std::array<float,3>{a*x-b*y,c*z+d*depth,d*z-c*depth};
        };
        std::vector<Point> points;
        float radius=(fleet?335.f:276.f)*zoom*(atmosphere?1.029f:1.f);
        for(auto &part:obj.model.parts)for(auto &v:part.triangles){
            auto p=turn((v.x-obj.x)*obj.scale,(v.y-obj.y)*obj.scale,(v.z-obj.z)*obj.scale);
            auto n=fleet?turn(v.nx,v.ny,v.nz):p;
            float q=1.f/(1.f-p[2]*.13f);
            float light=std::clamp(-.54f*n[0]+.54f*n[1]+.65f*n[2],0.f,1.f);
            unsigned value=unsigned((fleet?.44f+.56f*light:.30f+.70f*light)*255);
            if(atmosphere)value=unsigned(value*.62f);
            // The first mission uses a warm 0xffd764 tint on these draws.
            unsigned tint=0xff000000|value*0x10101u;
            if(warm)tint=0xff000000|(value<<16)|((value*215/255)<<8)|(value*100/255);
            points.push_back({cx+panX+p[0]*radius*q,cy+panY-p[1]*radius*q,
                              .5f-p[2]*.4f,q,tint,0,v.u,v.v});
        }
        canvas.begin(points.data(),points.size(),W,H);
        auto pass=[&](int x0,int x1,int filter){
            glScissor(sx(x0),height-sy(bottom),sx(x1)-sx(x0),sy(bottom)-sy(top));
            unsigned offset=0;
            for(auto &part:obj.model.parts){
                unsigned flags=Depth|(atmosphere?Add:WriteDepth)|planet::modes[filter];
                canvas.draw(offset,part.triangles.size(),obj.textures[part.image],flags);
                offset+=part.triangles.size();
            }
        };
        if(split)pass(left,divider,0);
        pass(split?divider:left,W,mode);
    }
    void draw(Canvas &canvas){
        glViewport(0,0,width,height);
        glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        bg.draw(canvas);
        glEnable(GL_SCISSOR_TEST);
        if(wire)glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
        object(canvas,subject,false);
        if(!fleet&&!index&&clouds&&!wire)object(canvas,cloud,true);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glDisable(GL_SCISSOR_TEST);
        if(dirty)panel();
        ui.draw(canvas);
        if(glGetError())throw std::runtime_error("Viewer OpenGL error");
    }
    void click(int x,int y){
        if(x<left){
            if(y>=102&&y<142)select(x>=148,0);
            if(y>=159&&y<159+39*count())select(fleet,(y-159)/39);
        }else if(y>=801&&y<843){
            int col=x-left;
            if(col>=25&&col<605)mode=(col-25)/145;
            else if(col>=613&&col<797)split=!split;
            else if(col>=815&&!fleet)save(mode);
        }else if(x>=W-224&&y>=149&&y<187)warm=!warm;
        else if(!fleet&&!index&&x>=W-180&&y>=99&&y<137)clouds=!clouds;
        else if(y>=top&&y<bottom){
            sliding=split&&abs(x-divider)<19;
            rotating=!sliding;
        }
        dirty=true;
    }
    bool handle(SDL_Event e){
        if(e.type==SDL_QUIT)return false;
        if(e.type==SDL_KEYDOWN){
            int k=e.key.keysym.sym;
            if(k==SDLK_ESCAPE||k==SDLK_F12)return false;
            if(k>=SDLK_1&&k<=SDLK_4)mode=k-SDLK_1;
            if(k==SDLK_UP||k==SDLK_LEFT)select(fleet,index-1);
            if(k==SDLK_DOWN||k==SDLK_RIGHT)select(fleet,index+1);
            if(k==SDLK_TAB)select(!fleet,0);
            if(k==SDLK_a)split=!split;
            if(k==SDLK_w)wire=!wire;
            if(k==SDLK_l)warm=!warm;
            if(k==SDLK_c)clouds=!clouds;
            if(k==SDLK_r)reset();
            if(k==SDLK_g&&!fleet)save(mode);
            if(k==SDLK_d&&!fleet)save(-1);
            dirty=true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT)
            click(e.button.x*W/width,e.button.y*H/height);
        if(e.type==SDL_MOUSEBUTTONUP)sliding=rotating=false;
        if(e.type==SDL_MOUSEMOTION){
            auto m=e.motion;
            if(sliding){divider=std::clamp(m.x*W/width,left+60,W-60);dirty=true;}
            if(rotating){yaw+=m.xrel*.009f;pitch-=m.yrel*.009f;}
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
void run(SDL_Window *win,const char *test){
    Context ctx(win,getenv("DW_GL33")?33:46);
    Canvas canvas(ctx);
    Viewer view(ctx.version);
    if(test){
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
        fprintf(stderr,"OpenGL %d: rendered %zu worlds and %zu fleet models\n",ctx.version,std::size(worlds),std::size(ships));
        return;
    }
    SDL_GL_SetSwapInterval(1);
    SDL_Event event;
    for(;;){
        SDL_GL_GetDrawableSize(win,&view.width,&view.height);
        if(view.width>0&&view.height>0){
            view.draw(canvas);
            SDL_GL_SwapWindow(win);
        }
        if(!SDL_WaitEvent(&event))break;
        do{
            if(!view.handle(event))return;
        }while(SDL_PollEvent(&event));
    }
}
}
int main(int argc,char **argv){
    if(SDL_Init(SDL_INIT_VIDEO))return 1;
    const char *test=argc==3&&!strcmp(argv[1],"--check")?argv[2]:nullptr;
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    auto win=SDL_CreateWindow("RetroPrism | Dominion Wars | Visor 3D",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|(test?SDL_WINDOW_HIDDEN:0));
    int status=0;
    try{
        if(!win)throw std::runtime_error(SDL_GetError());
        SDL_SetWindowMinimumSize(win,960,600);
        run(win,test);
    }catch(const std::exception &e){
        fprintf(stderr,"Model viewer: %s\n",e.what());
        status=1;
    }
    if(win)SDL_DestroyWindow(win);
    SDL_Quit();
    return status;
}
