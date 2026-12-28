#include "material.hpp"
#include "emitters.hpp"
#include "catalog.hpp"
#include <filesystem>
#include <png.h>
#include <unistd.h>

namespace hd {
namespace {
namespace fs=std::filesystem;
constexpr int N=2048;
using Byte=unsigned char;
using Buffer=std::vector<Byte>;
float sat(float x){return std::clamp(x,0.f,1.f);}
Byte byte(float x){return Byte(255*sat(x)+.5f);}
float ramp(float lo,float hi,float v){float t=sat((v-lo)/(hi-lo));return t*t*(3-2*t);}
float noise(int x,int y){
    unsigned n=unsigned(x)*1597334677u+unsigned(y)*3812015801u;
    n=(n^(n>>16))*2246822519u;
    return float((n^(n>>13))&65535)/65535;
}
float field(int x,int y,int period){
    int i=x/period,j=y/period,k=(i+1)%(N/period),l=(j+1)%(N/period);
    float a=ramp(0,period,x%period),b=ramp(0,period,y%period);
    return (1-b)*((1-a)*noise(i,j)+a*noise(k,j))+b*((1-a)*noise(i,l)+a*noise(k,l));
}
// Two installations stand on an asteroid. Keep hull plating off the rock.
bool stone(int slot,int x,int y){
    return slot==KetracelAsteroid||(slot==AsteroidPlatform&&x<208&&y<222);
}
void png(const fs::path &dir,int index,const Buffer &pixels,int channels){
    png_image image{};
    image.version=PNG_IMAGE_VERSION;image.width=N;image.height=N;
    image.format=channels==1?PNG_FORMAT_GRAY:channels==3?PNG_FORMAT_RGB:PNG_FORMAT_RGBA;
    image.flags=PNG_IMAGE_FLAG_FAST;
    auto path=dir/(std::string(files[index])+".png");
    if(!png_image_write_to_file(&image,path.c_str(),0,pixels.data(),0,nullptr))
        throw std::runtime_error("Cannot write "+path.string());
}
// Catmull-Rom in texel centers. The original UVs extend across wrap boundaries.
struct Kernel {
    int index[4];
    float weight[4];
    Kernel(int x,int size){
        float q=(x+.5f)*size/N-.5f,t=q-floorf(q);
        for(int k=0;k<4;k++)index[k]=(int(floorf(q))+k-1)&(size-1);
        weight[0]=-.5f*t+t*t-.5f*t*t*t;weight[1]=1-2.5f*t*t+1.5f*t*t*t;
        weight[2]=.5f*t+2*t*t-1.5f*t*t*t;weight[3]=.5f*(t-1)*t*t;
    }
};
void build(int slot,const catalog::Image &img,const fs::path &dir){
    if(img.w!=img.h||(img.w!=128&&img.w!=256))throw std::runtime_error("Unexpected source dimensions");
    constexpr int area=N*N;
    Buffer rgb(area*4),normal(area*3),rough(area),metal(area),ao(area),height(area),light(area*3);
    for(int y=0;y<N;y++){
        Kernel v(y,img.h);
        for(int x=0;x<N;x++){
            Kernel u(x,img.w);
            int i=y*N+x;
            float c[3]={};
            for(int j=0;j<4;j++)for(int k=0;k<4;k++){
                unsigned p=img.pixels[v.index[j]*img.w+u.index[k]];
                for(int h=0;h<3;h++)c[h]+=float((p>>(h*8))&255)*u.weight[k]*v.weight[j]/255.f;
            }
            float r=sat(c[0]),g=sat(c[1]),b=sat(c[2]),l=.2126f*r+.7152f*g+.0722f*b;
            float grain=noise(x,y)-.5f;
            float fine=field(x,y,4)-.5f,mid=field(x,y,16)-.5f;
            float h,variation;
            if(oceanWorld(slot)){
                float ocean=ramp(.025f,.18f,b-r)*(1-ramp(.33f,.74f,g));
                float cloud=ramp(.40f,.82f,std::min(r,g));
                float land=(1-ocean)*(1-cloud);
                variation=(.29f*fine+.17f*mid+.10f*grain)*(1-.82f*ocean);
                h=.26f+land*(.12f+.42f*l+.12f*mid+.075f*fine+.024f*grain);
                rough[i]=byte(.85f-.68f*ocean+.08f*fine);
                // Ocean worlds use the metallic channel as a dielectric water mask.
                metal[i]=byte(ocean);
                float cluster=ramp(.54f,.85f,field(x,y,32));
                float city=land*cluster*ramp(.82f,.98f,noise(x/2,y/2))*ramp(.07f,.21f,g);
                light[3*i]=byte(city);light[3*i+1]=byte(.72f*city);light[3*i+2]=byte(.32f*city);
            }else if(slot==Moon){
                // Keep bright mineral deposits matte. Expose a little polished
                // rock in crater rims and warm fissures in the darkest basins.
                float dust=ramp(.39f,.79f,l);
                float rock=1-dust;
                float ridge=1-std::abs(2*mid);
                float broad=field(x,y,64);
                variation=(.27f*fine+.17f*mid+.10f*grain)*(.55f+.45f*rock);
                h=.18f+.46f*l+.075f*ridge+.06f*fine+.022f*grain;
                rough[i]=byte(.65f+.23f*dust+.14f*fine-.18f*ridge*rock);
                metal[i]=byte(rock*(.09f+.32f*ridge+.10f*mid));
                float crack=1-ramp(.008f,.054f,std::abs(fine+.27f*mid));
                float heat=crack*(1-ramp(.13f,.31f,l))*ramp(.52f,.8f,broad);
                light[3*i]=byte(heat);light[3*i+1]=byte(.32f*heat);light[3*i+2]=byte(.052f*heat);
            }else if(gasWorld(slot)||slot==Storm){
                // Follow the existing cloud belts without embossing solid terrain.
                float belt=field(x,y,64)-.5f;
                variation=.065f*mid+.033f*fine+.015f*grain;
                h=.39f+.14f*l+.045f*belt+.012f*mid;
                rough[i]=byte(.87f+.07f*mid);
                metal[i]=byte(.045f+.04f*l);
                if(slot==Storm){
                    float fire=ramp(.35f,.9f,r)*ramp(.085f,.5f,g);
                    light[3*i]=byte(fire*.40f);light[3*i+1]=byte(fire*.12f);
                    light[3*i+2]=byte(fire*.02f);
                }
            }else if(!ship(slot)||stone(slot,x*img.w/N,y*img.h/N)){
                // Airless rock, ice and dust reflect sunlight without emitting it.
                float ice=ramp(.52f,.92f,std::min({r,g,b}));
                float relief=slot==Mars?.30f:.43f;
                variation=(.15f*mid+.09f*fine+.055f*grain)*(1-.6f*ice);
                h=.22f+relief*l+.054f*mid+.025f*fine+.009f*grain;
                rough[i]=byte(.85f-.26f*ice+.075f*mid);
                metal[i]=byte(.05f+.13f*ice+.045f*fine);
                if(wreck(slot)){
                    // Molten rock in the fractures and the exposed core.
                    float fire=ramp(.30f,.85f,r-.6f*b)*ramp(.10f,.35f,r-b);
                    light[3*i]=byte(fire);light[3*i+1]=byte(fire*g);light[3*i+2]=byte(fire*.3f*b);
                }
            }else{
                // Filtered hull seams and brushed panels inspired by ARM scene3d.
                float blue=ramp(.13f,.50f,b-r),red=ramp(.19f,.52f,r-g);
                float window=ramp(.55f,.82f,l)*ramp(.023f,.11f,r-b);
                if(slot!=Sabre){
                    auto lamps=emitters(groups[slot],slot-primary(slot),x*img.w/N,y*img.h/N,img.pixels.data(),img.w);
                    red=lamps[0]/255.f;blue=lamps[1]/255.f;window=lamps[2]/255.f;
                }
                float paint=1-std::max({blue,red,window});
                int row=y/32,col=(x+16*(row%2))/64;
                float panel=noise(col,row)-.5f;
                float seam=(y%32==0||(x+16*(row%2))%64==0)?1.f:0.f;
                variation=paint*(.115f*panel+.037f*grain+.024f*(noise(x/12,y)-.5f)-.14f*seam);
                h=.2f+.55f*l+paint*(.086f*panel-.11f*seam+.015f*grain);
                rough[i]=byte(.42f+.18f*panel+.13f*(1-paint)+.095f*grain);
                metal[i]=byte(paint*(.54f+.27f*panel+.16f*(1-l)));
                if(groups[slot]==40||groups[slot]==39){red=std::max(red,blue*.7f);blue=0;}
                if(groups[slot]==44||groups[slot]==45||groups[slot]==49||groups[slot]==29||groups[slot]==74){
                    red+=.74f*blue;blue*=.89f;
                }
                light[3*i]=byte(.87f*red+window+.06f*blue);
                light[3*i+1]=byte(.14f*red+.85f*window+.56f*blue);
                light[3*i+2]=byte(.08f*red+.48f*window+blue);
            }
            height[i]=byte(h);
            for(int k=0;k<3;k++)rgb[4*i+k]=byte(c[k]*(1+variation));
            rgb[4*i+3]=img.pixels[(y*img.h/N)*img.w+x*img.w/N]>>24;
        }
    }
    // umk3-3d bake_material: tangent normals from local height differences.
    // AO here measures texture cavities, without assuming unique mesh UVs.
    auto z=[&](int x,int y){return height[(y&(N-1))*N+(x&(N-1))]/255.f;};
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        int i=y*N+x;
        float dx=2.8f*(z(x-1,y)-z(x+1,y)),dy=2.8f*(z(x,y+1)-z(x,y-1));
        float f=.5f/std::sqrt(1+dx*dx+dy*dy);
        normal[3*i]=byte(.5f+f*dx);normal[3*i+1]=byte(.5f+f*dy);normal[3*i+2]=byte(.5f+f);
        float near=.25f*(z(x+5,y)+z(x-5,y)+z(x,y+5)+z(x,y-5));
        ao[i]=byte(1-std::clamp((near-z(x,y))*2.3f,0.f,.48f));
    }
    png(dir,0,rgb,4);png(dir,1,normal,3);png(dir,2,rough,1);png(dir,3,metal,1);
    png(dir,4,ao,1);png(dir,5,height,1);png(dir,6,light,3);
    std::ofstream out(dir/"material.json");
    out<<"{\n  \"version\": 1,\n  \"source\": \""<<keys[slot]<<"\",\n  \"size\": "<<N<<"\n}\n";
    out.close();
    if(!out)throw std::runtime_error("Cannot write material manifest");
}
}
void bake(){
    fs::create_directories("materials");
    // A run that was interrupted leaves a staging directory nobody owns.
    for(const auto &entry:fs::directory_iterator("materials"))
        if(entry.path().filename().string().find(".tmp-")!=std::string::npos)
            fs::remove_all(entry.path());
    auto item=[](int group){
        for(auto entry:catalog::worlds)if(entry.group==group)return entry;
        for(auto entry:catalog::ships)if(entry.group==group)return entry;
        throw std::runtime_error("Unknown HD model");
    };
    for(int i=0;i<Count;++i){
        auto dest=fs::path("materials")/names[i];
        // A launcher follows these lines to show how much is left.
        fprintf(stderr,"HD pack %d of %d\n",i,int(Count));
        if(fs::exists(dest))continue;
        catalog::Archive archive("rs/bolts/ds9blt.blt");
        auto model=archive.load(item(groups[i]));
        auto temp=fs::path(dest.string()+".tmp-"+std::to_string(getpid()));
        if(!fs::create_directory(temp))throw std::runtime_error("Cannot stage material");
        try{
            build(i,model.images.at(i-primary(i)),temp);
            // Another session may have finished this material meanwhile.
            if(fs::exists(dest))fs::remove_all(temp);
            else fs::rename(temp,dest);
        }catch(...){fs::remove_all(temp);throw;}
        if(fs::exists(dest))fprintf(stderr,"Baked %s material at %d x %d\n",names[i],N,N);
    }
}
}
