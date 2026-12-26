#include "material.hpp"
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
void Pack::read(int slot){
    std::ifstream in(config(slot));
    std::string name;
    int value;
    mask=0;
    while(in>>name>>value){
        if(name=="color4k"&&value==1)mask|=fourK;
        for(unsigned i=0;i<std::size(files);++i)
            if(name==files[i]&&value==1)mask|=1u<<i;
    }
    if(mask&fourK)mask|=1;
    saved=mask;
}
bool Pack::save(int slot,unsigned value){
    std::string data;
    for(unsigned i=0;i<std::size(files);++i)
        data+=std::string(files[i])+((value&(1u<<i))?" 1\n":" 0\n");
    data+=std::string("color4k ")+((value&fourK)?"1\n":"0\n");
    char tmp[]="material.XXXXXX";
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    bool wrote=write(fd,data.data(),data.size())==ssize_t(data.size());
    if(close(fd)!=0||!wrote||std::rename(tmp,config(slot).c_str())!=0){unlink(tmp);return false;}
    saved=mask=value;
    return true;
}
Pack::~Pack(){if(size)glDeleteTextures(4,maps.texture);if(color4K)glDeleteTextures(1,&color4K);if(clouds4K)glDeleteTextures(1,&clouds4K);}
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
static fs::path variant(int slot){
    const char *root=getenv("DW_MATERIALS_4K");
    return fs::path(root?root:"../../../retroprism-materials/dominion-wars")/names[slot]/"diffuse-4k.png";
}
static GLuint upload4K(const fs::path &path,bool grayscale){
    auto pixels=decode(path,4096,grayscale?1:4);
    GLint previous=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    GLuint texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,grayscale?GL_R8:GL_RGBA8,4096,4096,0,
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
bool Pack::load4K(int slot){
    if(color4K)return true;
    try{
        color4K=upload4K(variant(slot),false);
        if(slot==Moon){
            // A missing or damaged optional cloud map keeps the original layer.
            try{
                auto cloud=variant(slot).parent_path()/"clouds-4k.png";
                if(fs::is_regular_file(cloud))clouds4K=upload4K(cloud,true);
            }catch(const std::exception &e){fprintf(stderr,"Using original clouds: %s\n",e.what());}
        }
        fprintf(stderr,"HD 4K loaded %s\n",names[slot]);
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
        std::error_code error;
        available4K=fs::is_regular_file(variant(slot),error);
        if((mask&fourK)&&(!available4K||!load4K(slot)))mask&=~fourK;
        fprintf(stderr,"HD loaded %s (%dx%d) mask %u\n",dir.c_str(),n,n,mask);
        return true;
    }catch(const std::exception &e){
        fprintf(stderr,"HD disabled for %s: %s\n",names[slot],e.what());
        mask=0;
        return false;
    }
}
}
