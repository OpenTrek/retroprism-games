#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <png.h>

// Skies (groups 75 to 85) and distant scenery (86 to 100) of the local archive,
// by the hash of their original pixels. Point stars and plain star glows are
// redrawn from those pixels. Painted textures take private art when present.
namespace backdrops {
enum class Kind {Stars,Glow,Painted};
struct Entry {const char *name;std::string_view key;Kind kind;};
constexpr Entry entries[]={
    {"ar558",
        "256x256-51e4f0046993d4ae0f3c5e406768903f8e7b3ea99212f18d5d495df3388b726a",Kind::Painted},
    {"bluestar",
        "256x256-6065adeab9e3dec2d07464a769d3ba975e4855f9e309b1ab8682c8f1a51cd533",Kind::Glow},
    {"ct_astroide",
        "256x256-63bdf2d9ff9adee9e1c4840e4034d2d3b5718268aad0f6b419d503476db8e475",Kind::Painted},
    {"ct_debrisa",
        "256x256-bcc239654c91fe665490fa5e1ab2a29fe779d7d4569cd6154bd79464dfc32b56",Kind::Painted},
    {"ct_debrisb",
        "256x256-790ca03e310bc5d374187f51076779e19cc7804d6f3e2abcbf481e5144c96793",Kind::Painted},
    {"ct_debrisc",
        "256x256-009a476b283ea525c7cf62b85833897b76d70f3919c06a56768e7022ecc5f635",Kind::Painted},
    {"ct_debrisg",
        "256x256-fa27cccef8c74150b4193717a9aefd7d1326d62d585caadd14b59d0c54ca4674",Kind::Painted},
    {"ct_debrisj",
        "256x256-6975befee7447282d54903b1ff5fdcbd63cb32c341fab640408807c6e8da3729",Kind::Painted},
    {"ct_debrisv",
        "256x256-2ad58a352d31cc0b5cd3a0c3385c9237ee45a0290825551d049afdc1ed244262",Kind::Painted},
    {"ct_fielda",
        "256x256-a7425730b79e0db67ce67446137b9667d5f5a9ec0f2db3cf91b5ad644c8ff332",Kind::Painted},
    {"ct_fieldb",
        "256x256-f5227249a90f447c81b5d9d6f431c03963a22fb37c843e7997a3b3d31a91d32d",Kind::Painted},
    {"ct_fieldhazea",
        "256x256-a9a1d0c4c6cbdc073639996e5194c11186e98283df7a199995cdc9370fd75ece",Kind::Stars},
    {"ct_fieldhazeb",
        "256x256-321cf48682b0b28f9a45823001750635580391ab446e06b09f5a1564adf90109",Kind::Stars},
    {"ct_fireplanet",
        "256x256-ffafdeb8e6532ac9b278bc310269fe6ae8414645445b7d91a22489b62930b603",Kind::Painted},
    {"ct_greenplanet",
        "256x256-7aabc2d10ed0381a0f293761deb617ea4b97d344a66c793cb7ee2c923fb261cf",Kind::Painted},
    {"ct_hazecard",
        "256x256-40aa9171f2a0c70372b170e0ac4040c01d3ac05a837a149655696fee1afea5ae",Kind::Painted},
    {"ct_milkybottoml",
        "256x256-e5497e7a9be52023549cec9a28de1e14b4eb6f2a771c6f493b977fe86a9ae81b",Kind::Stars},
    {"ct_milkybottomr",
        "256x256-b72311c17a9635bbf2a671209f11c86cea69bc041fa8cd8e9f54811576b9cfbc",Kind::Stars},
    {"ct_milkymiddlel",
        "256x256-b7fe0cc2f1b3325198b243a1a348ba637c7c6552453905ba95467efb89730115",Kind::Stars},
    {"ct_milkymiddler",
        "256x256-afb697d1c6d4f86e88766af691159b941e095589fa6efc89cf3a6a87c7804f9f",Kind::Stars},
    {"ct_milkytopl",
        "256x256-a6bd87658192d865151b600cdd32125e3fe5b91b3ff000a38d2716b57321a9aa",Kind::Stars},
    {"ct_milkytopr",
        "256x256-d001cf2940eb10e08659b3137a40370539d25d827de9202309adf953ed911d2f",Kind::Stars},
    {"ct_redgiantrender",
        "256x256-2e29b4ebab6e9e6595852462eb22d3f39d570ae010d512e4ca4f56e68fcd4efd",Kind::Painted},
    {"ct_redstar",
        "128x128-cb8f074c95864f5831a890959a60b52c433e4ae1d0ca266c0ac0897f42086b1b",Kind::Glow},
    {"ct_romklinga",
        "256x256-7566c6f0af68cdcc84b6fcd3a5046538095207674342aa888727e7e9eb5e3529",Kind::Stars},
    {"ct_romklingb",
        "256x256-40b3e4f886c1708ffde5f9698896b6231a71c6beb2edd2d10fe47445bfb77f80",Kind::Stars},
    {"ct_romklingc",
        "256x256-c2f3965f73dab240ca866add09f99c82ff914c0ff99e631b68bd6bdc20f985fd",Kind::Stars},
    {"ct_starfielda",
        "256x256-1eb735342ce871750903997b5245e568efab3cf7d0373e271c5786fb851f0d4d",Kind::Stars},
    {"ct_starfieldb",
        "256x256-1a1bdbdfa8d30eed3f326b4db9a5ede8264b0e07384e659b1ae2107aae768a97",Kind::Stars},
    {"ct_starfieldc",
        "256x256-5bdba442f36696b6b7d234a794890918dc6260937417c7782fbff7bfaf01b828",Kind::Stars},
    {"ct_starfieldd",
        "256x256-ab2ca2ad64a82b81ab233796b54512c8d26b2c3c45ce38114c313303c3251394",Kind::Stars},
    {"ct_starfielde",
        "256x256-4ee6a3492d5d855e4edf11b05de4e08ef971e1ee38de72d3d94fb7b5ae6f5044",Kind::Stars},
    {"ct_starfieldf",
        "256x256-046bfea06e61d2d39b18dacbe400dc70b0e9e1022a26ef23517aebf63d0ae0b5",Kind::Stars},
    {"ct_starfieldg",
        "256x256-7aa3698ff52d6564b480b48b1a3199b0fd197b7a8df999f9df7d4d6d5f9d82cd",Kind::Stars},
    {"cyanmoon",
        "256x256-00167668d22c93cc1e7c554952736f313d1de31c435ee4d78d3608b2de653724",Kind::Painted},
    {"greenstar",
        "256x256-8d6732fe238a48087aef75d2c6e118e7aac4aed07bed45fbc48b7302c0889fe4",Kind::Glow},
    {"jupiter",
        "256x256-e1f6e939a6807cadfb8569a3db39b25278709c3209250bfc14cd3de55be001c5",Kind::Painted},
    {"mercury",
        "256x256-16c86a5fc648165a01ff508805b178f20dda2b5f7976af247b233006d3f5901f",Kind::Painted},
    {"nebulablue",
        "256x256-831a4817614f64727bf7d287763985bf5d3e55cbb5e71ca332d384ba5e5352d2",Kind::Painted},
    {"neptune",
        "256x256-cabc529280312d3e719dcbee5ba3a78a51e938183caf5aef305c97b9976f7b0d",Kind::Painted},
    {"orangestar",
        "128x128-ff3a4d3258843d66f62956e4d5321969c563af5b84ff7c5ffe8a8ee3227b1e9e",Kind::Glow},
    {"pluto",
        "256x256-2b3a95c5d62ec251e752b2e1b8647eaea18dfa8c0fc6499c7e1ccb006a06b4b0",Kind::Painted},
    {"protostar",
        "256x256-7e93d0b490e8b4ff64a0ea47c94936d8ebfc9370f2052ccc8b0b3affa56c754b",Kind::Painted},
    {"purpleplanet",
        "256x256-4105aa7bb2efca0541fe1bda83a20463d5999727ded45db2dfd46c0578008221",Kind::Painted},
    {"purplestar",
        "128x128-0558ca62268769ad956020ea0794f598f96728e591537c7f00a60c73bfe9a1e8",Kind::Glow},
    {"saturn",
        "256x256-04ae30ab3c4a447d6b3fe8389d954eb0c242df147d5f7f049636de489942a4e3",Kind::Painted},
    {"sun",
        "256x256-0ccf28fec0c154fb5ba04eed7aee3acd148567532271a8449de566dde00c7b7e",Kind::Painted},
    {"uranus",
        "256x256-7b38f913d2e92f9517c36595335fc49bd5a75e3a4941f43f82f07588a4178378",Kind::Painted},
    {"venus",
        "256x256-46c0d4f96652b437c88ec7bccf8c87f9b672aba05887c9f644ba2a527b0b1b8b",Kind::Painted},
};
inline const Entry *find(std::string_view key){
    for(auto &e:entries)if(e.key==key)return &e;
    return nullptr;
}

struct Light {
    float c[3]{};
    float peak()const{return std::max({c[0],c[1],c[2]});}
};
struct Field {
    int w,h;
    std::vector<Light> light;
    Field(int width,int height):w(width),h(height),light(size_t(width)*height){}
    Light &at(int x,int y){return light[size_t(y)*w+x];}
    const Light &clamped(int x,int y)const{
        return light[size_t(std::clamp(y,0,h-1))*w+std::clamp(x,0,w-1)];
    }
};
inline Field unpack(const std::vector<uint32_t> &pixels,int w,int h){
    Field out(w,h);
    for(size_t i=0;i<out.light.size();++i)
        for(int k=0;k<3;++k)out.light[i].c[k]=float(pixels[i]>>(8*k)&255);
    return out;
}
inline std::vector<uint32_t> pack(const Field &field){
    std::vector<uint32_t> out(field.light.size());
    for(int y=0;y<field.h;++y)for(int x=0;x<field.w;++x){
        size_t i=size_t(y)*field.w+x;
        // Ordered noise below one level hides banding in slow gradients.
        unsigned n=unsigned(x)*1597334677u^unsigned(y)*3812015801u;
        n=(n^(n>>15))*2246822519u;
        float dither=float((n^(n>>13))&1023)/1024;
        unsigned pixel=0xff000000u;
        for(int k=0;k<3;++k){
            float v=field.light[i].c[k];
            pixel|=unsigned(std::clamp(v<.5f?0.f:v+dither,0.f,255.f))<<(8*k);
        }
        out[i]=pixel;
    }
    return out;
}
// Cubic B-spline in texel centers: smooth, positive, and free of ringing.
inline Field enlarge(const Field &src,int scale){
    Field wide(src.w*scale,src.h),out(src.w*scale,src.h*scale);
    std::vector<float> weights(size_t(scale)*4);
    std::vector<int> shift(scale);
    for(int s=0;s<scale;++s){
        float q=(s+.5f)/scale-.5f,f=q-std::floor(q);
        shift[s]=int(std::floor(q))-1;
        float *w=&weights[4*s];
        w[0]=(1-f)*(1-f)*(1-f)/6;w[1]=(4-6*f*f+3*f*f*f)/6;
        w[2]=(1+3*f+3*f*f-3*f*f*f)/6;w[3]=f*f*f/6;
    }
    for(int y=0;y<wide.h;++y)for(int x=0;x<wide.w;++x)for(int n=0;n<4;++n){
        auto &from=src.clamped(x/scale+shift[x%scale]+n,y);
        for(int k=0;k<3;++k)wide.at(x,y).c[k]+=weights[4*(x%scale)+n]*from.c[k];
    }
    for(int y=0;y<out.h;++y)for(int x=0;x<out.w;++x)for(int n=0;n<4;++n){
        auto &from=wide.clamped(x,y/scale+shift[y%scale]+n);
        for(int k=0;k<3;++k)out.at(x,y).c[k]+=weights[4*(y%scale)+n]*from.c[k];
    }
    return out;
}
// Every point star keeps its place, color and total light, but becomes a
// small round disc in place of a square texel. Halos stay as soft light.
inline std::vector<uint32_t> stars(const std::vector<uint32_t> &pixels,int w,int h,int scale){
    const Field src=unpack(pixels,w,h);
    Field rest=src;
    struct Star {float x,y,sigma;Light light;};
    std::vector<Star> found;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const float here=src.clamped(x,y).peak();
        if(here<8)continue;
        bool top=true;
        float ring=0;
        int bright=0;
        for(int v=-1;v<=1&&top;++v)for(int u=-1;u<=1;++u)if(u||v){
            float other=src.clamped(x+u,y+v).peak();
            // Equal neighbors: the first one in reading order wins.
            if(other>here||(other==here&&(v<0||(!v&&u<0)))){top=false;break;}
        }
        if(!top)continue;
        for(int v=-2;v<=2;++v)for(int u=-2;u<=2;++u)if(std::max(std::abs(u),std::abs(v))==2){
            float around=src.clamped(x+u,y+v).peak();
            ring+=around/16;
            bright+=around>here*.5f;
        }
        // Surrounded on one side by light: the edge of a disc, not a star.
        if(here<ring*1.5f+6||bright>4)continue;
        // Light above the ring belongs to the star, wherever it fell.
        Star star{0,0,0,{}};
        float total=0;
        Light base{};
        for(int k=0;k<3;++k){
            float low=255;
            for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)low=std::min(low,src.clamped(x+u,y+v).c[k]);
            base.c[k]=low;
        }
        for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u){
            int px=x+u,py=y+v;
            if(px<0||py<0||px>=w||py>=h)continue;
            float amount=0;
            for(int k=0;k<3;++k){
                float extra=std::max(0.f,rest.at(px,py).c[k]-base.c[k]);
                star.light.c[k]+=extra;
                amount+=extra;
                rest.at(px,py).c[k]-=extra;
            }
            star.x+=amount*(px+.5f);star.y+=amount*(py+.5f);total+=amount;
        }
        if(total<=0)continue;
        star.x/=total;star.y/=total;
        // A disc of one texel's light peaks near the original brightness.
        star.sigma=std::clamp(std::sqrt(star.light.peak()/(6.2832f*std::max(here,1.f))),.36f,.8f);
        found.push_back(star);
    }
    Field out=enlarge(rest,scale);
    for(auto &star:found){
        const float s=star.sigma*scale,cx=star.x*scale,cy=star.y*scale;
        const int reach=int(std::ceil(3.2f*s));
        // A round point needs extra light to read as bright as a hard square.
        const float gain=1.45f*scale*scale/(6.2832f*s*s);
        for(int y=std::max(0,int(cy)-reach);y<=std::min(out.h-1,int(cy)+reach);++y)
            for(int x=std::max(0,int(cx)-reach);x<=std::min(out.w-1,int(cx)+reach);++x){
                float dx=x+.5f-cx,dy=y+.5f-cy,g=gain*std::exp(-(dx*dx+dy*dy)/(2*s*s));
                for(int k=0;k<3;++k)out.at(x,y).c[k]+=g*star.light.c[k];
            }
    }
    return pack(out);
}
// A single light with a wide falloff. Its 15-bit steps get longer away from
// the core, so the smoothing radius follows the distance.
inline std::vector<uint32_t> glow(const std::vector<uint32_t> &pixels,int w,int h,int scale){
    Field src=unpack(pixels,w,h);
    float cx=0,cy=0,sum=0;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        float v=std::max(0.f,src.at(x,y).peak()-200);
        cx+=v*x;cy+=v*y;sum+=v;
    }
    if(sum<=0){cx=w*.5f;cy=h*.5f;}else{cx/=sum;cy/=sum;}
    Field soft(w,h);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        float distance=std::hypot(x-cx,y-cy)*256/w;
        float s=std::clamp(.45f+.075f*distance,.45f,7.f)*w/256;
        const int step=std::max(1,int(s/1.6f));
        int reach=std::max(1,int(std::ceil(2.5f*s/step)))*step;
        float total=0;
        Light light{};
        for(int v=-reach;v<=reach;v+=step)for(int u=-reach;u<=reach;u+=step){
            float g=std::exp(-(u*u+v*v)/(2*s*s));
            // Outside the sheet there is only black sky.
            total+=g;
            if(x+u<0||y+v<0||x+u>=w||y+v>=h)continue;
            for(int k=0;k<3;++k)light.c[k]+=g*src.at(x+u,y+v).c[k];
        }
        // End at zero before the border: the quad must not show its edge.
        float border=std::min({x,y,w-1-x,h-1-y})/(w*.09f);
        float fade=std::clamp(border,0.f,1.f);
        fade=fade*fade*(3-2*fade);
        for(int k=0;k<3;++k)soft.at(x,y).c[k]=fade*light.c[k]/total;
    }
    return pack(enlarge(soft,scale));
}
inline std::filesystem::path folder(){
    const char *root=std::getenv("DW_MATERIALS_4K");
    return std::filesystem::path(root?root:"../../../retroprism-materials/dominion-wars")/"backdrops";
}
// Private art must be a square whole multiple of the original, up to 2048.
inline bool painted(const std::filesystem::path &path,std::vector<uint32_t> &pixels,int &w,int &h){
    std::error_code error;
    if(!std::filesystem::is_regular_file(path,error))return false;
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_file(&image,path.c_str()))return false;
    if(image.width!=image.height||image.width>2048||image.width<=unsigned(w)||image.width%w){
        png_image_free(&image);
        return false;
    }
    image.format=PNG_FORMAT_RGBA;
    std::vector<uint32_t> art(size_t(image.width)*image.height);
    if(!png_image_finish_read(&image,nullptr,art.data(),0,nullptr)){png_image_free(&image);return false;}
    for(auto &p:art)p|=0xff000000u;
    w=image.width;h=image.height;
    pixels.swap(art);
    return true;
}
// Replaces the upload when the texture is a known backdrop.
inline const Entry *upgrade(std::string_view key,std::vector<uint32_t> &pixels,int &w,int &h){
    auto entry=find(key);
    if(!entry)return nullptr;
    if(entry->kind==Kind::Painted)
        return painted(folder()/(std::string(entry->name)+".png"),pixels,w,h)?entry:nullptr;
    const int scale=1024/w;
    pixels=entry->kind==Kind::Stars?stars(pixels,w,h,scale):glow(pixels,w,h,scale);
    w*=scale;h*=scale;
    return entry;
}
}
