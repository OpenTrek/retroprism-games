#include "backdrops.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <unistd.h>

static void check(bool ok,const char *what){
    if(!ok){std::cerr<<"FAIL "<<what<<'\n';std::exit(1);}
}
static float total(const std::vector<uint32_t> &pixels){
    float sum=0;
    for(auto p:pixels)sum+=float(p&255)+float(p>>8&255)+float(p>>16&255);
    return sum;
}
int main(){
    std::set<std::string_view> keys,names;
    for(auto &e:backdrops::entries){
        keys.insert(e.key);names.insert(e.name);
        check(backdrops::find(e.key)==&e,"key lookup");
    }
    check(keys.size()==std::size(backdrops::entries)&&names.size()==keys.size(),"unique entries");
    check(!backdrops::find("256x256-0"),"unknown texture");

    // One star, one disc.
    std::vector<uint32_t> sky(256*256,0xff000000u);
    sky[40*256+60]=0xff80c0ffu;
    for(int y=0;y<256;++y)for(int x=0;x<256;++x)
        if(std::hypot(x-180,y-180)<20)sky[y*256+x]=0xff00c0ffu;
    auto out=backdrops::stars(sky,256,256,4);
    check(out.size()==1024*1024,"star field size");
    float sx=0,sy=0,sum=0;
    for(int y=120;y<204;++y)for(int x=200;x<284;++x){
        float v=out[y*1024+x]&255;
        sx+=v*(x+.5f);sy+=v*(y+.5f);sum+=v;
    }
    check(std::abs(sx/sum-242)<.5f&&std::abs(sy/sum-162)<.5f,"star keeps its place");
    check((out[161*1024+241]&255)>200&&(out[161*1024+250]&255)<4,"star is a small bright point");
    check(out[0]==0xff000000u&&out[600*1024+300]==0xff000000u,"empty sky stays black");
    float before=0,after=0;
    for(int y=150;y<210;++y)for(int x=150;x<210;++x)before+=sky[y*256+x]&255;
    for(int y=600;y<840;++y)for(int x=600;x<840;++x)after+=out[y*1024+x]&255;
    check(std::abs(after/16-before)<before*.03f,"disc is not broken into stars");

    std::vector<uint32_t> light(128*128);
    for(int y=0;y<128;++y)for(int x=0;x<128;++x){
        unsigned v=std::clamp(int(255-6*std::hypot(x-64,y-64)),0,255)/8*8;
        light[y*128+x]=0xff000000u|v*0x10101u;
    }
    out=backdrops::glow(light,128,128,8);
    check(std::abs(total(out)/64/total(light)-1)<.05f,"glow keeps its light");
    check((out[512*1024+512]&255)>235&&out[3*1024+3]==0xff000000u,"glow core and border");

    // Private art: used when it fits, ignored otherwise.
    const auto root=std::filesystem::temp_directory_path()/("retroprism-sky-"+std::to_string(getpid()));
    std::filesystem::create_directories(root/"backdrops");
    setenv("DW_MATERIALS_4K",root.c_str(),1);
    const backdrops::Entry *planet=nullptr;
    for(auto &e:backdrops::entries)if(e.name==std::string_view("jupiter"))planet=&e;
    check(planet,"painted entry");
    auto save=[&](int width,int height){
        std::vector<uint32_t> art(size_t(width)*height,0x00102030u);
        png_image image{};
        image.version=PNG_IMAGE_VERSION;image.width=width;image.height=height;image.format=PNG_FORMAT_RGBA;
        check(png_image_write_to_file(&image,(root/"backdrops/jupiter.png").c_str(),0,art.data(),0,nullptr),"write art");
    };
    std::vector<uint32_t> pixels(256*256,0xff112233u);
    const auto original=pixels;
    int w=256,h=256;
    check(!backdrops::upgrade(planet->key,pixels,w,h)&&pixels==original&&w==256,"missing art keeps the original");
    save(512,300);
    check(!backdrops::upgrade(planet->key,pixels,w,h)&&pixels==original,"wrong shape");
    save(256,256);
    check(!backdrops::upgrade(planet->key,pixels,w,h),"no gain in size");
    save(512,512);
    check(backdrops::upgrade(planet->key,pixels,w,h)==planet&&w==512&&h==512&&
          pixels.size()==512*512&&pixels[0]==0xff102030u,"private art, always opaque");
    std::filesystem::remove_all(root);
    std::cout<<"backdrops ok\n";
}
