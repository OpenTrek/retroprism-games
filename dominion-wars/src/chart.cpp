#include "chart.hpp"
#include "artwork.hpp"
#include "type.hpp"

namespace hud::chart {
using catalog::Image;
using catalog::require;
namespace {
constexpr int scale=3;
unsigned rgb(unsigned c){
    return 0xff000000u|(((c>>11)*255/31)<<16)|((((c>>5)&63)*255/63)<<8)|((c&31)*255/31);
}
struct Canvas {
    cairo_surface_t *surface;
    cairo_t *cr;
    explicit Canvas(Image &im):surface(cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char*>(im.pixels.data()),CAIRO_FORMAT_ARGB32,im.w,im.h,im.w*4)),
        cr(cairo_create(surface)){
        cairo_scale(cr,scale,scale);
    }
    Canvas(const Canvas&)=delete;
    ~Canvas(){cairo_destroy(cr);cairo_surface_destroy(surface);}
};
// Left edges in the actual printed map, in guest pixels. The typesetting
// is independent of group 20 advances. Preserve the large gap before SPACE
// on the Romulan label and the smaller o's on the Klingon homeworld.
struct Setting {int top;double height;unsigned ink;int x[30];};
constexpr Setting settings[]={
    {2,11,0x9d37,{1,6,12,18,21,26,29,35,42,47,52,57,63}},
    {2,11,0x8494,{1,5,11,13,20,26,31,34,39,46,52,57,62,65,70,75,83,86,89,94,99,106,112,116,121,127}},
    {1,11,0x9d37,{1,6,12,17,25,30,35,40,45}},
    {1,11,0x8494,{1,6,12,19,25,33,38,44,49,54,60,65,70}},
    {1,11,0x8494,{1,7,11,16,21,29,35,40,45,51,56,61,66}},
    {1,11,0xa579,{1,6,11,15,20,25,30,33,41,46,52,57}},
    {2,11,0xa579,{2,8,12,15,19,27,33,38,43,49,54,59,64}},
    {1,11,0xa579,{1,7,11,15,23,28,34,39,44,50,55,60}},
    {1,11,0x8494,{2,7,13,18,23,29,34,39,41,49,55,60,63,69}},
    {1,11,0xc69d,{2,7,13,20,25,29,34}},
    {1,11,0x9d37,{1,6,11,18,23,27,33,43,48,53,58,63}},
    {1,11,0x8517,{1,6,12,17,21,26,32,37}},
    {1,11,0x8517,{2,7,12,15,21}},
    {0,11,0x8517,{2,7,12,14,20,25}},
    {1,11,0x8494,{2,7,12,15,21,26,29,34,42,49,55,60,67,72,77,81}},
    {1,11,0x7474,{1,5,10,15,20}},
    {2,17,0,{9,15,22,30,36,44,51,58,62,70}},
    {2,17,0,{30,38,46,54,62,70,77,85,89}},
    {2,17,0,{4,12,18,22,30,38,46,58,65,72,80,91,97,107,115,120,128}},
    {2,17,0,{23,27,34,47,51,59,67,75,83}}
};
double width(char c,bool faction){
    if(faction){
        if(c=='I'||c=='\''||c=='J')return 2.65;
        if(c=='M')return 9.35;
        if(c=='L'||c=='F'||c=='E')return 5.35;
        return c=='A'?7.05:6.15;
    }
    if(c=='I'||c=='\''||c==',')return 1.28;
    if(c=='M')return 5.5;
    if(c=='W')return 6.6;
    if(c=='A'||c=='Y'||c=='X')return 4.55;
    if(c=='E'||c=='L'||c=='J'||c=='-')return 3.08;
    return 3.96;
}
void paths(cairo_t *cr,const Setting &s,std::string_view text,bool faction,int w){
    size_t k=0;
    for(char c:text){
        if(c==' ')continue;
        require(k<std::size(s.x)&&s.x[k]>0&&s.x[k]<w);
        double x=s.x[k++],y=s.top,height=s.height;
        double extent=std::min(width(c,faction),w-x);
        if(k<std::size(s.x)&&s.x[k])extent=std::min(extent,s.x[k]-x-.52);
        bool arch=c=='N'&&text=="QO'NOS";
        if((c=='O'||arch)&&text=="QO'NOS"){y=2;height=9;extent=arch?4.3:3.32;}
        cairo_save(cr);
        cairo_translate(cr,x,y);
        if(c=='-'||c=='\''||c==','){
            double top=c=='-'?6.:c==','?height-1.7:0.;
            cairo_rectangle(cr,0,top,extent,c=='-'?1.:c==','?2.45:height*.27);
            cairo_fill(cr);
        }else{
            // The printed A is tapered. Other letters use the narrow
            // technical bowls, at the cap height of the printed artwork.
            int face=faction?8:c=='A'?7:5;
            double nominal=face==8?25.:face==7?18.:12.;
            double cell=extent*nominal/height;
            if(face==5&&c!='E'&&c!='L'&&c!='F'&&c!='I')cell+=.62;
            if(c=='I'){cairo_rectangle(cr,0,0,extent,height);cairo_fill(cr);}
            else{
                cairo_scale(cr,height/nominal,height/nominal);
                if(arch){cairo_translate(cr,0,nominal);cairo_scale(cr,1,-1);}
                technical(cr,arch?'U':c,face,cell,nominal);
            }
        }
        cairo_restore(cr);
    }
    require(k==std::size(s.x)||s.x[k]==0);
}

// Sample only unprinted neighbours. Interpolate across the shortest clean
// spans, keeping nearby stars, connectors and the color-key holes intact.
Image backing(const std::vector<uint16_t> &source,int w,int h,const std::vector<uint8_t> &ink,bool keyed){
    Image base{w,h,{}};
    for(auto c:source)base.pixels.push_back(keyed&&!c?0:rgb(c));
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int k=y*w+x;
        if(!ink[k])continue;
        int sum[3]={},weight=0;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            if(!dx&&!dy)continue;
            for(int d=1;d<=12;++d){
                int u=x+dx*d,v=y+dy*d;
                if(u<0||v<0||u>=w||v>=h)break;
                int q=v*w+u;
                if(ink[q]||(keyed&&!source[q]))continue;
                int a=256/((dx*dx+dy*dy)*d*d);
                for(int j=0;j<3;++j)sum[j]+=a*((base.pixels[q]>>(j*8))&255);
                weight+=a;break;
            }
        }
        if(weight)base.pixels[k]=0xff000000u|(sum[0]/weight)|((sum[1]/weight)<<8)|((sum[2]/weight)<<16);
    }
    return enlargeIcon(base);
}
}

Image legend(const std::vector<uint16_t> &src,int w,int h,std::string_view text,unsigned index,
             const std::vector<uint16_t> &peer){
    require(index<std::size(settings)&&w>0&&w<=160&&h>0&&h<=24&&src.size()==size_t(w*h));
    const auto &s=settings[index];
    bool faction=index>=16;
    require(!faction||peer.size()==src.size());
    Image mask{w*scale,h*scale,std::vector<uint32_t>(w*h*scale*scale)};
    {
        Canvas layer(mask);
        cairo_set_source_rgb(layer.cr,1,1,1);
        paths(layer.cr,s,text,faction,w);
        cairo_surface_flush(layer.surface);
    }
    std::vector<uint8_t> ink(src.size());
    unsigned color=s.ink;
    std::map<unsigned,int> colors;
    int most=0;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int k=y*w+x;
        if(faction){
            ink[k]=src[k]!=peer[k];
            if(ink[k]&&++colors[src[k]]>most){most=colors[src[k]];color=src[k];}
        }else{
            // The blue-grey type shares many palette entries with the
            // nebula. Restrict removal to the immediate stroke footprint.
            int g=(src[k]>>5)&63;
            if(g<16)continue;
            for(int v=std::max(0,3*y-1);v<=std::min(mask.h-1,3*y+3)&&!ink[k];++v)
                for(int u=std::max(0,3*x-1);u<=std::min(mask.w-1,3*x+3);++u)
                    if(mask.pixels[v*mask.w+u]>>28){ink[k]=1;break;}
        }
    }
    auto out=backing(src,w,h,ink,faction);
    Canvas layer(out);
    unsigned c=rgb(color);
    cairo_set_source_rgb(layer.cr,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.);
    paths(layer.cr,s,text,faction,w);
    cairo_surface_flush(layer.surface);
    return out;
}

Image button(const catalog::Bytes &strike,const Control &run,std::vector<uint16_t> &mask){
    constexpr unsigned palette[]={0,0,0x18e4,0x2946,0x39c8,0x422a,0,0x630e,0x7390};
    auto w=run.width;
    require(w>0&&w<=200);
    mask.assign(w*18,0);
    Image out{scale*w,scale*18,std::vector<uint32_t>(w*18*scale*scale)};
    Canvas layer(out);
    cairo_set_source_rgb(layer.cr,14/31.,28/63.,16/31.);
    int x=0;
    for(char c:std::string_view(run.text)){
        if(c==' '){x+=4;continue;}
        require(c>='A'&&c<='Z');
        size_t record=2+12*(c-32);
        int width=strike.read<uint16_t>(record+4);
        size_t offset=strike.word(record+8);
        require(width>0&&x+width<=w&&strike.read<uint16_t>(record+6)==18&&offset+18*width<=strike.size());
        for(int j=0;j<18;++j)for(int i=0;i<width;++i){
            auto level=strike[offset+j*width+i];
            require(level<std::size(palette)&&(!level||palette[level]));
            mask[j*w+x+i]=palette[level];
        }
        cairo_save(layer.cr);
        cairo_translate(layer.cr,x,0);
        technical(layer.cr,c,7,width,18);
        cairo_restore(layer.cr);
        x+=width+1;
    }
    require(x==w+1);
    cairo_surface_flush(layer.surface);
    return out;
}
}
