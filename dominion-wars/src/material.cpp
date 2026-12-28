#include "material.hpp"
#include "emitters.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#define BOOST_BIND_GLOBAL_PLACEHOLDERS
#include <boost/property_tree/json_parser.hpp>
#include <png.h>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace hd {
namespace fs=std::filesystem;
static std::string config(int slot){return std::string("material-")+names[slot]+".conf";}
static fs::path variant(int slot){
    const char *root=getenv("DW_MATERIALS_4K");
    return fs::path(root?root:"../../../retroprism-materials/dominion-wars")/names[slot];
}
static bool regular(const fs::path &path){
    std::error_code error;
    return fs::is_regular_file(path,error);
}
Library::Library(int width,int height){
    for(int slot=0;slot<Count;slot+=sheets(slot)){
        // Keep all sheets of a multi-sheet model at the same resolution.
        bool prefer2K=width==1920&&height==1080;
        for(int i=0;i<sheets(slot)&&prefer2K;++i)
            prefer2K=regular(variant(slot+i)/"diffuse-2k.png");
        for(int i=0;i<sheets(slot);++i)pack[slot+i].read(slot,prefer2K);
    }
}
void Pack::read(int slot,bool use2K){
    prefer2K=use2K;
    std::ifstream in(config(slot));
    const bool configured=in.is_open();
    std::string name;
    int value;
    mask=0;
    while(in>>name>>value){
        if(name=="color4k"&&value==1)mask|=fourK;
        if(name=="color1080p"&&value==1)mask|=scaled;
        for(unsigned i=0;i<std::size(files);++i)
            if(name==files[i]&&value==1)mask|=1u<<i;
    }
    // Existing local HD and disabled profiles take precedence. A private
    // pack without a profile enables only its color map at 1080p.
    if(prefer2K&&(!configured||(mask&fourK)))mask|=scaled;
    if(mask&scaled)mask&=~fourK;
    if(mask&variants)mask|=1;
    saved=mask;
}
bool Pack::save(int slot,unsigned value){
    std::string data;
    for(unsigned i=0;i<std::size(files);++i)
        data+=std::string(files[i])+((value&(1u<<i))?" 1\n":" 0\n");
    data+=std::string("color4k ")+((value&fourK)?"1\n":"0\n");
    if(value&scaled)data+="color1080p 1\n";
    char tmp[]="material.XXXXXX";
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    bool wrote=write(fd,data.data(),data.size())==ssize_t(data.size());
    if(close(fd)!=0||!wrote||std::rename(tmp,config(slot).c_str())!=0){unlink(tmp);return false;}
    saved=mask=value;
    return true;
}
void Pack::prepareLamps(int slot,const uint32_t *pixels){
    if(lamps||slot==Sabre)return;
    const int n=groups[slot]==39?128:256;
    std::vector<Lamps> map(n*n);
    for(int y=0;y<n;++y)for(int x=0;x<n;++x)
        map[n*y+x]=emitters(groups[slot],slot-primary(slot),x,y,pixels,n);
    GLint previous;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    glGenTextures(1,&lamps);
    glBindTexture(GL_TEXTURE_2D,lamps);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,n,n,0,GL_RGB,GL_UNSIGNED_BYTE,map.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D,previous);
}
Pack::~Pack(){if(lamps)glDeleteTextures(1,&lamps);unload();}
void Pack::unload(){
    if(size)glDeleteTextures(4,maps.texture);
    if(color4K)glDeleteTextures(1,&color4K);
    if(clouds4K)glDeleteTextures(1,&clouds4K);
    maps={};
    color4K=clouds4K=0;
    size=0;
    tried=false;
}
int Library::oldest(const Pack *packs,int count,int keep,unsigned now){
    int loaded=0,result=-1;
    for(int i=0;i<count;++i){
        if(!packs[i].size)continue;
        ++loaded;
        // The first packs stay for the whole session.
        if(i<Achilles||i==keep||now-packs[i].used<idle)continue;
        if(result<0||packs[i].used<packs[result].used)result=i;
    }
    return loaded>limit?result:-1;
}
bool Library::use(int slot,unsigned now){
    auto &p=pack[slot];
    p.used=now;
    if(p.tried)return p.size!=0;
    if(!p.mask||!p.load(slot))return false;
    int old=oldest(pack,Count,slot,now);
    if(old>=0){
        fprintf(stderr,"HD released %s\n",names[old]);
        pack[old].unload();
    }
    return true;
}
static std::vector<unsigned char> decode(fs::path path,int n,int channels){
    png_image img{};
    img.version=PNG_IMAGE_VERSION;
    std::vector<unsigned char> pixels(size_t(n)*n*channels);
    bool ok=png_image_begin_read_from_file(&img,path.c_str());
    img.format=channels==1?PNG_FORMAT_GRAY:PNG_FORMAT_RGBA;
    ok=ok&&img.width==unsigned(n)&&img.height==unsigned(n)&&
       png_image_finish_read(&img,nullptr,pixels.data(),0,nullptr);
    png_image_free(&img);
    if(!ok)throw std::runtime_error("Invalid map "+path.string());
    return pixels;
}
// Build the optional 4K color layer in RAM from the private 2K bake.
// Preserve texel centers, wrap seams and key alpha. Fine brushed grain
// follows the panel color and stays off the luminous paint.
static std::vector<unsigned char> panelColor(const std::string &source){
    auto base=decode(source,2048,4);
    std::vector<unsigned char> out(4096*4096*4);
    for(int y=0;y<4096;y++)for(int x=0;x<4096;x++){
        int u=x/2,v=y/2;
        int a=(v*2048+u)*4,b=(v*2048+((u+(x%2?1:-1))&2047))*4;
        int dy=((((v+(y%2?1:-1))&2047)-v)*2048)*4;
        int offset=(4096*y+x)*4;
        unsigned hash=unsigned(x/6)*1597334677u+unsigned(y)*3812015801u;
        int grain=int((hash^(hash>>16))%9)-4;
        if(std::max({base[a],base[a+1],base[a+2]})>198)grain=0;
        for(int k=0;k<3;k++){
            int value=(9*base[a+k]+3*(base[b+k]+base[a+dy+k])+base[b+dy+k]+8)/16;
            out[offset+k]=std::clamp(value+grain,0,255);
        }
        out[offset+3]=base[a+3];
    }
    return out;
}
// Box-filter the source in place before upload. The atlas stays square and
// only the selected base level and its mip chain occupy GPU memory.
static void halve(std::vector<unsigned char> &pixels,int channels){
    const int stride=4096*channels;
    for(int y=0;y<2048;++y){
        const auto *row=pixels.data()+2*y*stride;
        auto *out=pixels.data()+y*stride/2;
        for(int x=0;x<2048;++x,row+=2*channels)
            for(int c=0;c<channels;++c)
                *out++=(row[c]+row[c+channels]+row[c+stride]+row[c+stride+channels]+2)/4;
    }
}
void bake2K(){
    for(int slot=0;slot<Count;++slot)for(bool clouds:{false,true}){
        if(clouds&&slot!=Moon)continue;
        auto dir=variant(slot);
        auto source=dir/(clouds?"clouds-4k.png":"diffuse-4k.png");
        auto dest=dir/(clouds?"clouds-2k.png":"diffuse-2k.png");
        if(!regular(source)||fs::exists(dest))continue;
        int channels=clouds?1:4;
        auto pixels=decode(source,4096,channels);
        halve(pixels,channels);
        pixels.resize(2048*2048*channels);
        png_image image{};
        image.version=PNG_IMAGE_VERSION;
        image.width=image.height=2048;
        image.format=clouds?PNG_FORMAT_GRAY:PNG_FORMAT_RGBA;
        // Exclusive creation keeps hand-edited maps intact.
        FILE *out=std::fopen(dest.c_str(),"wbx");
        if(!out)throw std::runtime_error("Cannot create "+dest.string());
        bool ok=png_image_write_to_stdio(&image,out,0,pixels.data(),0,nullptr);
        if(std::fclose(out))ok=false;
        try{
            if(!ok||decode(dest,2048,channels)!=pixels)
                throw std::runtime_error("Invalid 2K export "+dest.string());
        }catch(...){fs::remove(dest);throw;}
        fprintf(stderr,"Verified 2048x2048 %s\n",dest.c_str());
    }
}
static GLuint uploadVariant(const fs::path &dir,bool grayscale,bool reduce,const std::string &source={}){
    int channels=grayscale?1:4;
    auto small=dir/(grayscale?"clouds-2k.png":"diffuse-2k.png");
    auto large=dir/(grayscale?"clouds-4k.png":"diffuse-4k.png");
    std::vector<unsigned char> pixels;
    if(reduce&&regular(small)){
        try{
            pixels=decode(small,2048,channels);
            fprintf(stderr,"Loaded 2K PNG %s\n",small.c_str());
        }catch(const std::exception &e){fprintf(stderr,"%s, trying 4K source\n",e.what());}
    }
    if(pixels.empty()){
        pixels=source.empty()?decode(large,4096,channels):panelColor(source);
        if(reduce)halve(pixels,channels);
    }
    int size=reduce?2048:4096;
    GLint previous=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    GLuint texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,grayscale?GL_R8:GL_RGBA8,size,size,0,
                 grayscale?GL_RED:GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    if(grayscale){
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_G,GL_RED);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_B,GL_RED);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D,previous);
    if(glGetError()!=GL_NO_ERROR){
        glDeleteTextures(1,&texture);
        throw std::runtime_error("4K upload failed");
    }
    return texture;
}
bool Pack::load4K(int slot,bool reduce){
    if(color4K&&reduced==reduce)return true;
    try{
        auto dir=variant(slot);
        GLuint color=uploadVariant(dir,false,reduce,proceduralSource);
        if(color4K)glDeleteTextures(1,&color4K);
        if(clouds4K)glDeleteTextures(1,&clouds4K);
        color4K=color;
        clouds4K=0;
        reduced=reduce;
        if(slot==Moon){
            // A missing or damaged optional cloud map keeps the original layer.
            try{
                if((reduce&&regular(dir/"clouds-2k.png"))||regular(dir/"clouds-4k.png"))
                    clouds4K=uploadVariant(dir,true,reduce);
            }catch(const std::exception &e){fprintf(stderr,"Using original clouds: %s\n",e.what());}
        }
        fprintf(stderr,"HD %s loaded %s\n",reduce?"1080p (2048x2048)":"4K",names[slot]);
        return true;
    }catch(const std::exception &e){
        fprintf(stderr,"%s\n",e.what());
        available4K=false;
        return false;
    }
}
bool Pack::load(int slot){
    if(tried)return size!=0;
    tried=true;
    try{
        auto dir=fs::path("materials")/names[slot];
        if(auto root=getenv("DW_MODS")){
            auto custom=fs::path(root)/dir;
            if(fs::exists(custom))dir=custom;
        }
        atlasLamps=ship(slot)&&slot!=Sabre&&dir==fs::path("materials")/names[slot];
        boost::property_tree::ptree manifest;
        boost::property_tree::read_json((dir/"material.json").string(),manifest);
        int n=manifest.get<int>("size");
        if(manifest.get<int>("version")!=1||manifest.get<std::string>("source")!=keys[slot]||
           n<256||n>4096)throw std::runtime_error("Wrong source, version or size");
        auto readMap=[&](int i,int channels){return decode(dir/(std::string(files[i])+".png"),n,channels);};
        // Pack scalar data into RGBA to stay within the GL 3.3 sampler budget.
        std::vector<unsigned char> data[4]={readMap(0,4),readMap(1,4),{},readMap(6,4)};
        data[2].resize(size_t(n)*n*4);
        for(int c=0;c<4;c++){
            auto channel=readMap(c+2,1);
            for(size_t j=0;j<channel.size();j++)data[2][4*j+c]=channel[j];
        }
        GLint previous=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glGenTextures(4,maps.texture);
        for(int i=0;i<4;i++){
            glBindTexture(GL_TEXTURE_2D,maps.texture[i]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,n,n,0,GL_RGBA,GL_UNSIGNED_BYTE,data[i].data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        }
        glBindTexture(GL_TEXTURE_2D,previous);
        if(glGetError()!=GL_NO_ERROR){
            glDeleteTextures(4,maps.texture);
            throw std::runtime_error("GPU upload failed");
        }
        size=n;
        available4K=regular(variant(slot)/"diffuse-4k.png");
        if(!available4K&&ship(slot)&&slot!=Sabre&&size==2048){
            proceduralSource=(dir/"diffuse.png").string();
            available4K=true;
        }
        if((mask&variants)&&!load4K(slot,mask&scaled))mask&=~variants;
        fprintf(stderr,"HD loaded %s (%dx%d) mask %u\n",dir.c_str(),n,n,mask);
        return true;
    }catch(const std::exception &e){
        fprintf(stderr,"HD disabled for %s: %s\n",names[slot],e.what());
        mask=0;
        return false;
    }
}
}
