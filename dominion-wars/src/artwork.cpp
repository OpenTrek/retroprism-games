#include "artwork.hpp"
#include "classic.hpp"
#include "hud.hpp"
#include "type.hpp"
#include "chart.hpp"
#include "plates.hpp"
#include "captains.hpp"
#include "portrait.hpp"
#include "visual/mods.hpp"
#include "visual/gl.hpp"
#include <cairo.h>
#include <cstdio>
#include <cmath>
#include <iterator>
#include <cstdlib>
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>

namespace hud {
namespace {
using catalog::Image;
using catalog::Archive;
using catalog::require;
constexpr int scale=3;
int padded(int n){
    int result=1;
    while(result<n)result*=2;
    return result;
}
// Menu images use RGB565 truncation, mission uploads use rounded RGB555.
// Keep images in native Cairo ARGB order until the final OpenGL upload.
Image bitmap(const Archive &a,int g,int i,int pg,int pi,bool mission=false){
    auto b=a.resource(g,i,19),pal=a.resource(pg,pi,15);
    if(mission&&b.size()<=24)return {}; // Empty tactical-wheel placeholders.
    int w=b.read<uint16_t>(10),h=b.read<uint16_t>(12);
    require(b.at(5)==8&&w>0&&w<=800&&h>0&&h<=600&&b.size()==24+size_t(w*h));
    Image img{w,h,{}};
    img.pixels.reserve(w*h);
    for(size_t k=24;k<b.size();++k){
        unsigned rgb=0;
        for(int c=0;c<3;++c){
            int v=pal.at(6+3*b[k]+c);
            if(mission)v=std::min(31,(v+4)/8)*255/31;
            rgb=(rgb<<8)|v;
        }
        img.pixels.push_back(rgb?rgb|0xff000000u:0);
    }
    return img;
}
uint16_t rgb565(unsigned c){return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);}
unsigned rgba(unsigned c){
    unsigned a=c>>24;
    if(!a)return 0;
    auto straight=[&](unsigned v){return std::min(255u,((v&255)*255+a/2)/a);};
    return (a<<24)|(straight(c)<<16)|(straight(c>>8)<<8)|straight(c>>16);
}
struct Surface {
    cairo_surface_t *s;
    cairo_t *cr;
    explicit Surface(Image &im):s(cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char*>(im.pixels.data()),CAIRO_FORMAT_ARGB32,im.w,im.h,im.w*4)),
        cr(cairo_create(s)){}
    ~Surface(){cairo_destroy(cr);cairo_surface_destroy(s);}
    Surface(const Surface&)=delete;
    Surface &operator=(const Surface&)=delete;
};
void paint(cairo_t *cr,const Image &im,double x,double y,double w,double h,bool crop=false,bool fine=false){
    auto src=cairo_image_surface_create_for_data(
        reinterpret_cast<unsigned char*>(const_cast<uint32_t*>(im.pixels.data())),
        CAIRO_FORMAT_ARGB32,im.w,im.h,4*im.w);
    cairo_save(cr);
    cairo_rectangle(cr,x,y,w,h);
    cairo_clip(cr);
    double width=crop?std::max(w,h*im.w/im.h):w;
    cairo_translate(cr,x+(w-width)/2,y);
    cairo_scale(cr,width/im.w,h/im.h);
    cairo_set_source_surface(cr,src,0,0);
    cairo_pattern_set_filter(cairo_get_source(cr),!fine&&im.w>=w*3?CAIRO_FILTER_BILINEAR:CAIRO_FILTER_BEST);
    cairo_pattern_set_extend(cairo_get_source(cr),CAIRO_EXTEND_PAD);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_destroy(src);
}
void color(cairo_t *cr,unsigned c){
    cairo_set_source_rgb(cr,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.);
}
// The six idle title sprites use a different, engraved alphabet. Coordinates
// are ink edges in the 180x100 sprite, including the tight joins (EW, TS).
struct Inscription {const char *letters;double top,height;double edge[24];};
constexpr Inscription menuRows[]={
    {"NEWGAME",41,14.8,{32,43.7, 45.3,59.5, 59,78.6, 85.2,98, 97.7,115.5, 114.5,132.6, 132.7,147}},
    {"LOADGAME",40.8,15.4,{28,36.7, 36.8,51.9, 51.3,68.4, 69,82, 89.2,101.8, 101.4,119, 118,135.5, 136,150.2}},
    {"MULTIPLAYER",41.9,14.9,{27.6,43, 43.3,54, 55.7,63, 62,75.4, 76.1,78.3, 85,94.8, 95.9,104, 100.8,117, 114.7,126.9, 125.6,138.5, 139.1,150.7}},
    {"PREFERENCES",43.8,14,{27,36.8, 37.5,48.6, 48.5,60.2, 60.8,70.3, 69.6,81, 82,92.6, 93.2,104.3, 105.1,115.1, 116.2,127.8, 127.7,139.5, 139,151.4}},
    {"CREDITS",41.6,16,{44.6,58.6, 59.1,71.6, 72.1,86, 87.3,100.1, 102,104.4, 105.4,119.5, 119.5,133.6}},
    {"QUIT",41.7,16,{65,80.4, 81.3,92.7, 95.2,97.9, 99.1,113.2}}
};

// Build closed outlines rather than stroking a substitute system face.
// Each contour is fitted in its measured ink box and shaded by the game.
void engraved(cairo_t *cr,char code){
    auto m=[&](double x,double y){cairo_move_to(cr,x,y);};
    auto l=[&](double x,double y){cairo_line_to(cr,x,y);};
    auto c=[&](double x,double y,double a,double b,double u,double v){cairo_curve_to(cr,x,y,a,b,u,v);};
    auto close=[&]{cairo_close_path(cr);};
    switch(code){
    case 'C':case 'E':case 'G':
        m(16,0);l(14.4,3.1);l(8,3.1);c(1.5,3.1,1.5,12.9,8,12.9);
        if(code=='G'){l(13.4,12.9);l(13.4,9);l(7.7,9);l(9.4,6.1);l(16,6.1);l(16,16);}
        else{l(16,12.9);l(14,16);}
        l(7,16);c(-2.35,16,-2.35,0,7,0);close();
        if(code=='E'){m(3.2,6.2);l(14.9,6.2);l(12.9,9.35);l(3.2,9.35);close();}
        break;
    case 'A':
        m(0,16);l(8,0);l(16,16);l(12.9,16);l(10.55,10.45);l(5.45,10.45);l(3.1,16);close();
        m(6.55,8.1);l(8,4.95);l(9.45,8.1);close();break;
    case 'M':m(0,16);l(3.6,0);l(8,10.1);l(12.5,0);l(16,16);l(13.45,16);l(11.7,6.6);l(8,16);l(4.3,6.6);l(2.55,16);close();break;
    case 'W':m(0,0);l(2.65,0);l(4.65,9.8);l(8,0);l(11.4,9.8);l(13.45,0);l(16,0);l(11.6,16);l(8,6.9);l(4.4,16);close();break;
    case 'N':m(0,16);l(0,0);l(13.2,10.4);l(13.2,0);l(16,0);l(16,16);l(2.8,5.75);l(2.8,16);close();break;
    case 'L':m(0,0);l(4,0);l(4,12.85);l(16,12.85);l(13,16);l(0,16);close();break;
    case 'O':case 'Q':
        m(8,0);c(18.65,0,18.65,16,8,16);c(-2.65,16,-2.65,0,8,0);close();
        m(8,3.1);c(1.3,3.1,1.3,12.9,8,12.9);c(14.7,12.9,14.7,3.1,8,3.1);close();
        if(code=='Q'){m(7.4,9.3);l(10.6,9.3);l(16.5,16.6);l(13.25,16.6);close();}
        break;
    case 'D':m(0,0);l(7.7,0);c(18.7,0,18.7,16,7.7,16);l(0,16);close();
        m(3,3);l(3,13);l(7.6,13);c(14.75,13,14.75,3,7.6,3);close();break;
    case 'U':m(0,0);l(3.45,0);l(3.45,9);c(3.45,14.65,12.55,14.65,12.55,9);l(12.55,0);
        l(16,0);l(16,9);c(16,18.35,0,18.35,0,9);close();break;
    case 'T':m(1.4,0);l(16,0);l(14.5,3.1);l(9.3,3.1);l(9.3,16);l(6.5,16);l(6.5,3.1);l(0,3.1);close();break;
    case 'I':cairo_rectangle(cr,0,0,16,16);break;
    case 'P':case 'R':
        m(0,16);l(0,0);l(10,0);
        if(code=='P'){
            c(18,0,18,8.9,10,8.9);l(3.65,8.9);l(3.65,16);close();
            m(3.65,2.85);l(3.65,6.2);l(9.9,6.2);c(13.9,6.2,13.9,2.85,9.9,2.85);close();
        }else{
            c(15,0,16.3,3.2,10.2,6.25);c(14,6.25,16,9.2,16,16);l(13,16);
            c(12.8,10.3,11,8.1,6.3,8.5);l(3.3,10);l(3.3,16);close();
            m(3.3,2.85);l(3.3,7.4);l(9.5,4.35);c(11.6,3,10,2.85,8.8,2.85);close();
        }break;
    case 'Y':m(0,0);l(3.4,0);l(8,6.5);l(12.6,0);l(16,0);l(9.65,9.3);l(9.65,16);l(6.35,16);l(6.35,9.3);close();break;
    case 'F':m(0,16);l(0,0);l(16,0);l(14.1,3.1);l(3.7,3.1);l(3.7,6.25);l(12.65,6.25);l(10.8,9.25);l(3.7,9.25);l(3.7,16);close();break;
    case 'S':m(16,0);l(14,3);l(5.3,3);c(1,3,3.2,5.2,7.5,6.3);c(14.3,8,16,10.5,16,16);l(0,16);
        l(1.7,13);l(12.7,13);c(12,10.7,9.4,10,5.8,9);c(-1.8,7,-1.7,0,5,0);close();break;
    }
}

// Marching squares on pixel centers, shared by flat ink, trim and flares.
template<class Coverage>
void contours(cairo_t *cr,int w,int h,Coverage coverage){
    struct Node {double x,y;int link[2]={-1,-1};};
    std::vector<Node> nodes(2*(w+2)*(h+2));
    for(int y=-1;y<h;++y)for(int x=-1;x<w;++x){
        int base=2*((y+1)*(w+2)+x+1);
        int keys[]={base,base+3,base+2*(w+2),base+1};
        double v[]={coverage(x,y),coverage(x+1,y),coverage(x+1,y+1),coverage(x,y+1)};
        int edges[4],n=0;
        for(int i=0;i<4;++i){
            double a=v[i],b=v[(i+1)%4];
            if((a>=.5)==(b>=.5))continue;
            auto &p=nodes[keys[i]];
            double t=(.5-a)/(b-a);
            p.x=x+.5+(i==0?t:i==1?1.:i==2?1-t:0.);
            p.y=y+.5+(i==0?0.:i==1?t:i==2?1.:1-t);
            edges[n++]=keys[i];
        }
        if(n==4&&((v[0]+v[1]+v[2]+v[3]>=2)!=(v[0]>=.5)))
            std::swap(edges[1],edges[3]);
        for(int i=0;i<n;i+=2){
            auto connect=[&](int a,int b){auto &p=nodes[a];p.link[p.link[0]!=-1]=b;};
            connect(edges[i],edges[i+1]);connect(edges[i+1],edges[i]);
        }
    }
    cairo_set_fill_rule(cr,CAIRO_FILL_RULE_EVEN_ODD);
    for(int start=0;start<int(nodes.size());++start){
        if(nodes[start].link[0]<0)continue;
        int prev=nodes[start].link[0],k=start;
        double x=(nodes[prev].x+nodes[k].x)*.5,y=(nodes[prev].y+nodes[k].y)*.5;
        cairo_move_to(cr,x,y);
        do{
            auto &p=nodes[k];
            int next=p.link[p.link[0]==prev];
            catalog::require(next>=0);
            double u=(p.x+nodes[next].x)*.5,v=(p.y+nodes[next].y)*.5;
            cairo_curve_to(cr,(x+2*p.x)/3,(y+2*p.y)/3,(u+2*p.x)/3,(v+2*p.y)/3,u,v);
            p.link[0]=-1;prev=k;k=next;x=u;y=v;
        }while(k!=start);
        cairo_close_path(cr);
    }
}
// Trace the keyed cutout and the individual painted facets separately. Use
// the source colors in the small bevels between two solid regions.
Image trimFrame(const Image &im){
    auto base=enlargeIcon(im);
    Image out{base.w,base.h,std::vector<uint32_t>(base.pixels.size())};
    Surface surface(out);
    auto cr=surface.cr;
    cairo_scale(cr,scale,scale);
    auto pixel=[&](int x,int y){
        return x<0||y<0||x>=im.w||y>=im.h?0u:im.pixels[y*im.w+x];
    };
    contours(cr,im.w,im.h,[&](int x,int y){return pixel(x,y)?1.:0.;});
    cairo_clip(cr);
    // Extend colors to the cutout edges before applying coverage once.
    for(auto &c:base.pixels)if(c){
        auto v=rgba(c);
        c=0xff000000u|((v&255)<<16)|(v&0xff00)|((v>>16)&255);
    }
    paint(cr,base,0,0,im.w,im.h);
    std::map<unsigned,int> counts;
    for(auto c:im.pixels)if(c)++counts[c];
    for(auto [c,n]:counts)if(n>=12){
        contours(cr,im.w,im.h,[&](int x,int y){return pixel(x,y)==c?1.:0.;});
        color(cr,c);
        cairo_fill(cr);
    }
    cairo_surface_flush(surface.s);
    return out;
}

// Isolated debris forms short streaks, separate from the central bloom.
// Recover position, direction and length from each component's moments.
void sparks(cairo_t *cr,std::vector<uint16_t> &light){
    constexpr int w=TitleTrack::width,h=TitleTrack::height;
    std::vector<uint8_t> seen(light.size());
    std::vector<int> part;
    cairo_save(cr);
    cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
    for(int start=0;start<w*h;++start){
        if(seen[start]||!light[start])continue;
        part.assign(1,start);
        seen[start]=1;
        for(size_t i=0;i<part.size();++i){
            int x=part[i]%w,y=part[i]/w;
            for(int v=std::max(y-1,0);v<=std::min(y+1,h-1);++v)
                for(int u=std::max(x-1,0);u<=std::min(x+1,w-1);++u){
                    int k=v*w+u;
                    if(!seen[k]&&light[k]){part.push_back(k);seen[k]=1;}
                }
        }
        if(part.size()>32)continue;
        double mass=0,x=0,y=0,xx=0,xy=0,yy=0;
        unsigned peak=0;
        for(int k:part){
            unsigned c=light[k],v=(c>>5)&63;
            if(v>((peak>>5)&63))peak=c;
            double a=k%w+.5,b=k/w+.5;
            mass+=v;x+=v*a;y+=v*b;xx+=v*a*a;xy+=v*a*b;yy+=v*b*b;
        }
        if(!peak||mass<5)continue;
        x/=mass;y/=mass;
        if(y>=40&&y<=60&&((peak>>11)>(peak&31)+1))continue;
        xx=xx/mass-x*x;yy=yy/mass-y*y;xy=xy/mass-x*y;
        double theta=.5*std::atan2(2*xy,xx-yy);
        double major=.5*(xx+yy+std::hypot(xx-yy,2*xy));
        double radius=std::max(0.,std::sqrt(3*major)-.4);
        double dx=radius*std::cos(theta),dy=radius*std::sin(theta);
        double area=mass/((peak>>5)&63);
        cairo_set_line_width(cr,std::clamp(area/(2*radius+.8),.58,1.55));
        cairo_set_source_rgb(cr,(peak>>11)/31.,((peak>>5)&63)/63.,(peak&31)/31.);
        cairo_move_to(cr,x-dx,y-dy);cairo_line_to(cr,x+dx,y+dy);cairo_stroke(cr);
        for(int k:part)light[k]=0;
    }
    cairo_restore(cr);
}

// Resolve the final white core and diffraction rays at display resolution
// from nested luminance contours. Preserve the original colored falloff.
void flash(cairo_t *cr,const std::vector<uint16_t> &src){
    paint(cr,lettering(src,180,100,true),0,0,180,100);
    for(int level=12;level<64;level+=2){
        contours(cr,180,100,[&](int x,int y){
            if(x<0||x>=180||y<0||y>=100)return 0.;
            int value=(src[y*180+x]>>5)&63;
            return std::clamp(.5+(value-level)/12.,0.,1.);
        });
        double v=std::min(1.,(level+2)/63.);
        cairo_set_source_rgba(cr,v,v,v,.27);
        cairo_fill(cr);
    }
}

void title(cairo_t *cr,const TitleTrack &track,int phase,size_t row){
    const auto &src=track.frames.at(phase).pixels;
    const auto &spec=menuRows[row];
    cairo_save(cr);
    cairo_translate(cr,TitleTrack::left,track.top);
    auto pose=titlePose(row,phase);
    // The flare outlives the type. There is no lettering in these frames.
    if(!pose.width){
        flash(cr,src);
        cairo_restore(cr);
        return;
    }
    double sx=pose.width,sy=pose.height;
    double y=spec.top+(50-spec.top)*(1-sy)+pose.lift;
    auto paths=[&]{
        for(int i=0;spec.letters[i];++i){
            double l=spec.edge[i*2],r=spec.edge[i*2+1];
            cairo_save(cr);
            cairo_translate(cr,89.5+(l-89.5)*sx,y);
            cairo_scale(cr,(r-l)*sx/16,spec.height*sy/16);
            engraved(cr,spec.letters[i]);
            cairo_restore(cr);
        }
    };
    // Reuse the moving specular highlights from the matching RGB565 frame
    // inside the new contours. The relief is also a pair of vector edges.
    auto image=lettering(src,180,100,true);
    if(phase>1){
        auto lights=src;
        sparks(cr,lights);
        // Keep the blue-white bloom, including the moving center. Strip
        // bronze pixels from this layer, they belong to the engraved face.
        for(int k=0;k<int(lights.size());++k){
            int red=lights[k]>>11,blue=lights[k]&31;
            // Specular flecks on the outermost letters are also white.
            // They are sampled on the bevel below, never on the sky.
            if(k/180>=41&&k/180<=58&&std::abs(k%180-89)>48&&red>10){
                lights[k]=0;
                continue;
            }
            if(red<=blue+1||blue>=19)continue;
            // A bronze stroke may interrupt the inner glow. Recover the
            // local neutral component without retaining the low-res edge.
            int neutral=0;
            if(k%180>=50&&k%180<130&&k/180>=40&&k/180<60){
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    int c=src[k+dy*180+dx];
                    neutral+=std::min(c>>11,c&31);
                }
                neutral/=9;
            }
            lights[k]=neutral*(2048+64+1);
        }
        paint(cr,lettering(lights,180,100,true),0,0,180,100);
    }
    if(pose.face>0){
        cairo_push_group(cr);
        cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
        paths();
        cairo_set_line_width(cr,.48);
        color(cr,0x442a1c);cairo_stroke_preserve(cr);
        auto gradient=cairo_pattern_create_linear(0,y,0,y+spec.height*sy);
        cairo_pattern_add_color_stop_rgb(gradient,0,.82,.69,.56);
        cairo_pattern_add_color_stop_rgb(gradient,.17,.49,.34,.25);
        cairo_pattern_add_color_stop_rgb(gradient,.45,.68,.52,.41);
        cairo_pattern_add_color_stop_rgb(gradient,.62,.43,.29,.19);
        cairo_pattern_add_color_stop_rgb(gradient,.84,.66,.49,.37);
        cairo_pattern_add_color_stop_rgb(gradient,1,.27,.16,.10);
        cairo_set_source(cr,gradient);cairo_fill_preserve(cr);
        cairo_pattern_destroy(gradient);
        cairo_save(cr);
        cairo_clip(cr);
        paint(cr,image,0,0,180,100);
        cairo_translate(cr,.18,.30);
        paths();cairo_set_line_width(cr,.42);cairo_set_source_rgba(cr,1,.87,.7,.58);cairo_stroke(cr);
        cairo_restore(cr);
        cairo_pop_group_to_source(cr);
        cairo_paint_with_alpha(cr,pose.face);
    }
    if(pose.face<1){
        // Sample the moving bevel on both sides of each new outline. A
        // separate rim keeps the dark, edge-on pose free of a solid fill.
        cairo_push_group(cr);
        paths();
        cairo_set_source_rgba(cr,.43,.30,.21,.76);
        cairo_set_line_width(cr,.62);
        cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
        cairo_stroke(cr);
        cairo_push_group(cr);
        paint(cr,image,0,0,180,100);
        cairo_pop_group_to_source(cr);
        paths();
        cairo_set_operator(cr,CAIRO_OPERATOR_SCREEN);
        cairo_set_line_width(cr,.78);
        cairo_stroke(cr);
        cairo_pop_group_to_source(cr);
        cairo_paint_with_alpha(cr,(1-pose.face)*pose.rim);
    }
    cairo_restore(cr);
}
} // Public helpers, shared with the tests.
// The device selector has wide margins. Scale the visible part into the
// square inventory slot without stretching the device or its color key.
// The art is the original or a whole multiple of it, cut with the same box.
Image thumbnail(const Image &im,const Image &art){
    int l=im.w,t=im.h,r=0,b=0;
    for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)
        if(im.pixels[y*im.w+x]){
            l=std::min(l,x);t=std::min(t,y);r=std::max(r,x+1);b=std::max(b,y+1);
        }
    require(l<r&&t<b);
    int k=art.w/im.w,size=std::max(r-l,b-t);
    Image out{size*k,size*k,std::vector<uint32_t>(size*size*k*k)};
    int left=(size-r+l)/2,top=(size-b+t)/2;
    for(int y=0;y<(b-t)*k;++y)
        std::copy_n(&art.pixels[(t*k+y)*art.w+l*k],(r-l)*k,&out.pixels[(top*k+y)*out.w+left*k]);
    return out;
}
// A ship thumbnail places the ship differently from the full picture, so map
// the box the art covers there onto the box it covers in the thumbnail.
Image fitted(const Image &shape,const Image &original,const Image &art){
    auto bounds=[](const Image &im){
        // A few thumbnails carry a faint one pixel frame around the picture.
        int edge=0,lit=0;
        for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)
            if(!x||!y||x==im.w-1||y==im.h-1){++edge;lit+=im.pixels[y*im.w+x]!=0;}
        const int skip=lit*10>edge*9;
        int l=im.w,t=im.h,r=0,b=0;
        for(int y=skip;y<im.h-skip;++y)for(int x=skip;x<im.w-skip;++x)
            if(im.pixels[y*im.w+x]){
                l=std::min(l,x);t=std::min(t,y);r=std::max(r,x+1);b=std::max(b,y+1);
            }
        require(l<r&&t<b);
        return std::array<int,4>{l,t,r,b};
    };
    constexpr int fine=4; // Above the 1.8 display scale of the menu.
    const auto to=bounds(shape),from=bounds(original);
    const double k=double(art.w)/original.w;
    Image out{shape.w*fine,shape.h*fine,std::vector<uint32_t>(shape.w*shape.h*fine*fine)};
    Surface surface(out);
    auto cr=surface.cr;
    cairo_translate(cr,to[0]*fine,to[1]*fine);
    cairo_scale(cr,(to[2]-to[0])*fine/((from[2]-from[0])*k),
                   (to[3]-to[1])*fine/((from[3]-from[1])*k));
    paint(cr,art,-from[0]*k,-from[1]*k,art.w,art.h,false,true);
    cairo_surface_flush(surface.s);
    return out;
}
// The part of a captain photograph shown by a small picture of w by h pixels,
// drawn k times larger. Coordinates refer to the original 100x115 photograph.
Image framed(const Image &photo,const captains::Crop &part,int w,int h,int k){
    Image out{w*k,h*k,std::vector<uint32_t>(w*h*k*k)};
    Surface surface(out);
    const double sx=w*k/double(part[2]),sy=h*k/double(part[3]);
    paint(surface.cr,photo,-part[0]*sx,-part[1]*sy,100*sx,115*sy,false,true);
    cairo_surface_flush(surface.s);
    return out;
}
// Private HD art for one small bitmap. A missing or mismatched file leaves
// the original in place.
Image remaster(const std::filesystem::path &folder,const std::string &name,const Image &im){
    std::error_code error;
    const auto path=folder/(name+".png");
    if(folder.empty()||!std::filesystem::exists(path,error))return {};
    auto art=readPNG(path);
    int k=art.w/im.w;
    if(k<2||k>8||art.w!=im.w*k||art.h!=im.h*k){
        std::fprintf(stderr,"HD art ignored: %s\n",name.c_str());
        return {};
    }
    // Cairo expects premultiplied color.
    for(auto &c:art.pixels){
        unsigned a=c>>24,out=a<<24;
        for(int shift:{0,8,16})out|=((((c>>shift)&255)*a+127)/255)<<shift;
        c=out;
    }
    return art;
}
namespace {
// Draw the navigation symbols as paths, retaining the surrounding skin.
void symbol(cairo_t *cr,int group,int index){
    bool dom=group==199||group==200;
    bool arrow=group==183||group==200;
    if(arrow){
        if(index>=57){cairo_translate(cr,11,0);cairo_scale(cr,-1,1);}
        color(cr,dom?0x080911:0x071044);
        cairo_rectangle(cr,1.1,1.1,8.8,9.8);
        cairo_fill(cr);
        unsigned colors[]={0x48b4ff,0x40daff,0xb0f1ff,0x29cfa6,0x41eda5,0xc2ffde};
        color(cr,colors[(dom?3:0)+(index-54)%3]);
        cairo_move_to(cr,1.7,6);
        cairo_line_to(cr,8.6,2.1);
        cairo_line_to(cr,8.6,9.9);
        cairo_close_path(cr);
        cairo_fill(cr);
        return;
    }
    bool plus=index<90;
    double x=plus?8.5:dom?11:10.5,y=dom?10:8;
    unsigned colors[]={0xa989df,0xc485ed,0xeeacff,0x94b6ad,0xbfdbd2,0xdcfff3};
    auto ink=colors[(dom?3:0)+(index%3)];
    cairo_arc(cr,x,y,6.6,0,6.283185307);
    color(cr,dom?0x273335:0x20152e);
    cairo_fill_preserve(cr);
    color(cr,ink);
    cairo_set_line_width(cr,.85);
    cairo_stroke(cr);
    cairo_set_line_width(cr,2);
    cairo_move_to(cr,x-4,y);cairo_line_to(cr,x+4,y);
    if(plus){cairo_move_to(cr,x,y-4);cairo_line_to(cr,x,y+4);}
    cairo_stroke(cr);
}
int distance(unsigned a,unsigned b){
    int sum=0;
    for(int s=0;s<32;s+=8){
        int d=int((a>>s)&255)-int((b>>s)&255);
        sum+=d*d;
    }
    return sum;
}
// Baked labels occupy different cells in the two faction skins. The archive
// sprite signature identifies the exact word and state before this runs.
// Sample the ink and the backing strip from that state (including disabled).
void control(Image &out,const Image &src,int group,int id){
    bool dom=group==205||group==206,weapon=group==189||group==206;
    if(id<2||id>(weapon?7:20))return;
    struct Run {const char *word;int x,y,w,h,sample;};
    Run label{};
    if(weapon){
        if(id<5)label=dom?Run{"TORPEDO",9,39,32,9,8}:Run{"TORPEDO",13,40,27,9,12};
        else label=dom?Run{"PHASER",11,39,30,9,10}:Run{"PHASER",13,40,26,9,12};
    }else if(id<6)label=dom?Run{"TRANSPORT",15,4,46,12,60}:Run{"ENERGIZE",18,5,36,12,56};
    else if(id<9)label={"CREW",4,3,19,9,27};
    else if(id<12)label=dom?Run{"CARGO",22,3,21,9,18}:Run{"CARGO",24,3,21,9,18};
    else if(id<15)label=dom?Run{"ENG",13,5,11,9,8}:Run{"ENG",11,7,11,9,8};
    else if(id<18)label=dom?Run{"SEC",13,5,11,9,8}:Run{"SEC",11,8,11,9,8};
    else label=dom?Run{"CMD",11,5,13,9,8}:Run{"CMD",11,7,13,9,8};
    auto [word,x,y,w,h,sample]=label;
    if(x+w>src.w||y+h>src.h||sample>=src.w)return;
    unsigned ink=0;
    int contrast=0;
    for(int j=y;j<y+h;++j){
        unsigned bg=weapon?0:src.pixels[j*src.w+sample];
        for(int i=x;i<x+w;++i){
            unsigned c=src.pixels[j*src.w+i];
            int delta=distance(bg&0xffffff,c&0xffffff);
            if(delta>contrast){contrast=delta;ink=c;}
        }
        for(int v=0;v<scale;++v)
            std::fill_n(&out.pixels[(scale*j+v)*out.w+x*scale],w*scale,bg);
    }
    Surface surface(out);
    auto cr=surface.cr;
    cairo_scale(cr,scale,scale);
    cairo_rectangle(cr,x,y,w,h);cairo_clip(cr);
    // The compositor keys black to transparent on some Dominion controls.
    if(!ink)cairo_set_operator(cr,CAIRO_OPERATOR_CLEAR);
    color(cr,ink);
    double total=-1;
    auto width=[&](char c){return c=='I'?1.35:c=='W'||c=='M'?5.:h==12?4.:3.;};
    for(auto p=word;*p;++p)total+=width(*p)+1;
    cairo_translate(cr,x,y);
    cairo_scale(cr,w/total,1);
    for(auto p=word;*p;++p){
        double cw=width(*p);
        technical(cr,*p,h==12?5:4,cw,h);
        cairo_translate(cr,cw+1,0);
    }
    cairo_surface_flush(surface.s);
}
// Recover the half-coverage contour of two-ink artwork. Intersect adjacent
// sample centers, join the crossings into closed paths (including counters)
// and use quadratic arcs through their midpoints. No digit OCR is needed.
Image outlined(const std::vector<uint16_t> &src,int w,int h,uint16_t back,uint16_t front,double threshold=.5){
    auto rgb=[](unsigned c){return ((c>>11)*255/31<<16)|(((c>>5)&63)*255/63<<8)|((c&31)*255/31);};
    unsigned bg=rgb(back),fg=rgb(front);
    int length=distance(bg,fg);
    if(!length)return lettering(src,w,h,false);
    auto coverage=[&](int x,int y){
        if(x<0||y<0||x>=w||y>=h)return 0.;
        auto c=rgb(src[y*w+x]);
        return std::clamp(1.-threshold+.5*(distance(c,bg)-distance(c,fg))/length,0.,1.);
    };
    Image out{w*scale,h*scale,std::vector<uint32_t>(w*h*scale*scale)};
    Surface surface(out);
    auto cr=surface.cr;
    cairo_scale(cr,scale,scale);
    color(cr,bg);cairo_paint(cr);
    contours(cr,w,h,coverage);
    color(cr,fg);cairo_fill_preserve(cr);
    // The insignia contain faint, subpixel serif strokes. Capture them at
    // lower coverage, then compensate for the added width on both edges.
    if(threshold<.5){
        color(cr,bg);cairo_set_line_width(cr,(.5-threshold)*1.16);
        cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);cairo_stroke(cr);
    }else cairo_new_path(cr);
    cairo_surface_flush(surface.s);
    return out;
}
}
void Results::prepare(const catalog::Archive &archive){
    for(int i=0;i<2;++i){
        int group=i?193:176;
        auto base=bitmap(archive,group,0,group,1);
        require(base.w==800&&base.h==600);
        auto &plate=plates[i];
        plate.clear();
        for(auto c:base.pixels)plate.push_back(rgb565(c));
    }
}

bool Results::matches(const std::vector<uint16_t> &frame)const{
    if(frame.size()!=800*600)return false;
    // Require both the crossbar and the six fleet columns. A pointer or
    // highlighted slot can obscure some probes without changing the page.
    for(const auto &plate:plates){
        if(plate.size()!=frame.size())continue;
        auto region=[&](int top,int bottom,int step){
            int ink=0,hits=0;
            for(int y=top;y<bottom;y+=step)for(int x=90;x<795;x+=5){
                int p=y*800+x;
                if(!plate[p])continue;
                ++ink;
                hits+=plate[p]==frame[p];
            }
            return ink>80&&hits*5>=ink*4;
        };
        if(region(262,302,4)&&region(323,580,7))return true;
    }
    return false;
}

const Image &Results::render(const std::vector<uint16_t> &frame){
    require(frame.size()==800*600);
    if(output.pixels.empty())output={1440,1080,std::vector<uint32_t>(1440*1080)};
    if(previous==frame)return output;
    Surface surface(output);
    auto cr=surface.cr;
    // Tile boundaries land on integer HD pixels. Include neighbouring
    // samples for contour tangents and filtering across each boundary.
    constexpr int w=80,h=60,pad=2;
    for(int y=0;y<600;y+=h)for(int x=0;x<800;x+=w){
        int l=std::max(0,x-pad),t=std::max(0,y-pad);
        int r=std::min(800,x+w+pad),b=std::min(600,y+h+pad);
        bool dirty=previous.empty();
        for(int j=t;j<b&&!dirty;++j)
            dirty=!std::equal(frame.begin()+j*800+l,frame.begin()+j*800+r,previous.begin()+j*800+l);
        if(!dirty)continue;
        Image tile{r-l,b-t,{}};
        std::map<unsigned,int> counts;
        for(int j=t;j<b;++j)for(int i=l;i<r;++i){
            unsigned v=frame[j*800+i];
            auto boost=[](unsigned c){return std::min(255u,c*5/4);};
            unsigned c=0xff000000u|(boost((v>>11)*255/31)<<16)|
                       (boost(((v>>5)&63)*255/63)<<8)|boost((v&31)*255/31);
            tile.pixels.push_back(c);
            ++counts[c];
        }
        cairo_save(cr);
        cairo_rectangle(cr,x*9/5,y*9/5,w*9/5,h*9/5);
        cairo_clip(cr);
        cairo_scale(cr,1.8,1.8);
        cairo_translate(cr,l,t);
        // Preserve photos and shaded miniatures. Trace flat LCARS trim,
        // status bars and oversized digits from the current mission.
        if(counts.size()==1){
            color(cr,counts.begin()->first);
            cairo_paint(cr);
        }else{
            paint(cr,tile,0,0,tile.w,tile.h);
            for(auto [ink,n]:counts){
                if(n<20||counts.size()>32)continue;
                contours(cr,tile.w,tile.h,[&](int u,int v){
                    return u>=0&&u<tile.w&&v>=0&&v<tile.h&&tile.pixels[v*tile.w+u]==ink?1.:0.;
                });
                color(cr,ink);
                cairo_fill(cr);
            }
        }
        cairo_restore(cr);
    }
    cairo_surface_flush(surface.s);
    previous=frame;
    return output;
}

Image traceTrim(const Image &im){return trimFrame(im);}
// Interpolate along the more continuous diagonal of each texel cell.
// Smooth transitions with similar gradients remain bilinear. All channels
// are premultiplied, so transparent padding cannot introduce black fringes.
Image enlargeIcon(const Image &im,bool lettering){
    require(im.w>0&&im.h>0&&im.w<=320&&im.h<=256&&im.pixels.size()==size_t(im.w*im.h));
    Image out{im.w*scale,im.h*scale,{}};
    out.pixels.resize(out.w*out.h);
    auto at=[&](int x,int y){
        return im.pixels[std::clamp(y,0,im.h-1)*im.w+std::clamp(x,0,im.w-1)];
    };
    for(int y=-1;y<im.h;++y)for(int x=-1;x<im.w;++x){
        unsigned a=at(x,y),b=at(x+1,y),c=at(x,y+1),d=at(x+1,y+1);
        int ad=distance(a,d),bc=distance(b,c);
        float bias=float(bc-ad)/(ad+bc+1024);
        for(int j=0;j<scale;++j)for(int i=0;i<scale;++i){
            int u=x*scale+1+i,v=y*scale+1+j;
            if(u<0||v<0||u>=out.w||v>=out.h)continue;
            // The final footprint of a 1.8x display pixel covers 5/9 of
            // a guest pixel. Keep exact texel centers and narrow the ramps
            // between them for one-pixel lettering and its negative space.
            float f=i/float(scale),g=j/float(scale);
            if(lettering){
                f=std::clamp((f-.5f)*1.8f+.5f,0.f,1.f);
                g=std::clamp((g-.5f)*1.8f+.5f,0.f,1.f);
            }
            float k=f*g+std::abs(bias)*((bias>0?std::min(f,g):std::max(0.f,f+g-1))-f*g);
            unsigned result=0;
            for(int s=0;s<32;s+=8){
                float value=(1-f-g+k)*((a>>s)&255)+(f-k)*((b>>s)&255)
                          +(g-k)*((c>>s)&255)+k*((d>>s)&255);
                result|=unsigned(value+.5f)<<s;
            }
            out.pixels[v*out.w+u]=result;
        }
    }
    return out;
}

void Artwork::prepare(const Archive &a,const std::filesystem::path &remasters){
    trace=getenv("DW_UI_TRACE")!=nullptr;
    auto add=[&](int g,int id,int bg,int bi,int pg,int pi){
        if(a.type(bg,bi)!=19||a.type(pg,pi)!=15)return;
        auto im=bitmap(a,bg,bi,pg,pi,true);
        if(!im.w||im.w>256||im.h>256)return;
        int w=padded(im.w),h=padded(im.h);
        std::vector<uint32_t> data(w*h);
        for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)
            data[y*w+x]=rgba(im.pixels[y*im.w+x]);
        auto key=retro::Mods::keyOf(data,w,h);
        auto inserted=sprites.emplace(key,Sprite{g,id,im.w,im.h}).second;
        // Trace the radar and tactical wheel before the simulation starts.
        // Reuse only exact archive matches, once, then release the CPU copies.
        if(inserted && ((g==191&&(id==2||id==23||id==26)) ||
                        (g==187&&id<64) || (g==187&&id>=96&&id<=110))){
            Image base{w,h,{}};
            base.pixels.reserve(data.size());
            for(auto c:data)base.pixels.push_back(rgba(c));
            prepared.emplace(key,Panels{enlargeIcon(base),classic::rebuild(base,g,id)});
        }
        // The engine reflects the upper shield segments vertically inside
        // their unpadded rectangle to make the lower bank.
        if((g==187||g==204)&&((id>=64&&id<=71)||(id>=80&&id<=87))){
            for(int y=0;y<im.h/2;++y)
                std::swap_ranges(data.begin()+y*w,data.begin()+(y+1)*w,data.begin()+(im.h-y-1)*w);
            sprites.emplace(retro::Mods::keyOf(data,w,h),Sprite{g,id+8,im.w,im.h});
        }
    };
    // Groups 171–174 carry the separately tinted damage quadrants of
    // the fleet silhouettes. The game chooses each quadrant independently.
    for(int g:{161,162,163,171,172,173,174,175,180,182,183,184,187,191,192,197,199,200,201,204,208}){
        for(int i=0;i<a.count(g);++i){
            if(a.type(g,i)!=28)continue;
            // Fog tiles are gameplay masks, not minimap icons.
            if((g==191||g==208)&&i>=5&&i<=17)continue;
            auto d=a.resource(g,i,28);
            require(d.size()>=16);
            add(g,g==161?d[10]:i,d[11],d[10],d[15],d[14]);
        }
    }
    // Helm, sensor, communication and transporter indicator sequences.
    for(int g:{181,188,189,190,198,205,206,207})
        for(int i=1;i<a.count(g);++i)add(g,i,g,i,g,i>113?113:0);
    // Menu thumbnails and their full-size counterparts have separate IDs.
    // Multiple slots share the same full-size image.
    auto slot=[&](const Image &im,int id,int x,int y,int inset=0,bool replaced=false){
        Patch p{x,y,im.w,im.h,{},"",id,true,inset,nullptr,replaced};
        for(auto c:im.pixels)p.source.push_back(rgb565(c));
        patches.push_back(std::move(p));
    };
    for(int i=1;i<=60;++i){
        auto small=bitmap(a,11,i,11,0);
        auto large=bitmap(a,11,i+60,11,0);
        // The thumbnail is a closer crop, so clear it below the new one.
        const int mini=330+i;
        slot(small,mini,273,82,0,true);
        slot(large,i,627,191,0,true);
        for(int k=0;k<6;++k){
            slot(small,mini,358+76*k,79,3,true);
            slot(small,mini,65+126*k,489,0,true);
            slot(small,mini,267+92*k,402,0,true);
        }
        char name[16];
        std::snprintf(name,sizeof name,"captain-%02d",i);
        auto art=remaster(remasters,name,large);
        if(art.pixels.empty())photographs.insert(i);
        images[i]=std::move(art.pixels.empty()?large:art);
    }
    for(int i=2;i<a.count(9);++i){
        if(a.type(9,i)!=19||a.type(10,i-1)!=19)continue;
        auto small=bitmap(a,9,i,9,0);
        auto large=bitmap(a,10,i-1,9,0);
        char name[16];
        std::snprintf(name,sizeof name,"ship-%03d",i-1);
        auto art=remaster(remasters,name,large);
        const bool replaced=!art.pixels.empty();
        slot(large,100+i,70,193,0,replaced);
        patches.back().captioned=replaced;
        // Without private art the thumbnails keep sharing the full picture.
        const int mini=replaced?246+i:100+i;
        if(replaced)images[mini]=fitted(small,large,art);
        for(int k=0;k<6;++k){
            slot(small,mini,43+126*k,420,0,replaced);
            slot(small,mini,245+92*k,329,0,replaced);
        }
        images[100+i]=std::move(replaced?art:large);
    }
    for(int i=1;i<=30;++i){
        auto large=bitmap(a,12,i+32,12,0);
        char name[16];
        std::snprintf(name,sizeof name,"device-%02d",i);
        auto art=remaster(remasters,name,large);
        const bool replaced=!art.pixels.empty();
        for(int k=0;k<6;++k)slot(large,200+i,338+76*k,69,2,replaced);
        slot(large,200+i,252,90,0,replaced);
        auto small=bitmap(a,12,i,12,0);
        images[300+i]=thumbnail(large,replaced?art:large);
        for(int k=0;k<5;++k)slot(small,300+i,255+22*k,272,0,replaced);
        images[200+i]=std::move(replaced?art:large);
    }
    // The game draws the crew figures itself. They only need a patch when
    // there is private art to put over them.
    for(int g:{178,195})for(int i=115;i<=117;++i){
        auto im=bitmap(a,g,i,g,114);
        auto art=remaster(remasters,"crew-"+std::to_string(g)+"-"+std::to_string(i),im);
        if(art.pixels.empty())continue;
        const int id=240+(g==195?3:0)+i-115;
        for(int k=0;k<3;++k)slot(im,id,338+76*k,69,0,true);
        slot(im,id,250,80,0,true);
        images[id]=std::move(art);
    }
    // Keep the source masks of animation frames separate. Multiple HUD
    // pieces can occupy the same rectangle with disjoint transparent holes.
    auto trim=[&](int g,int first,int last,int x,int y){
        for(int i=first;i<=last;++i){
            int id=1000+g*256+i;
            auto it=images.find(id);
            if(it==images.end()){
                auto im=bitmap(a,g,i,g,0);
                // The game paints the objective number inside this marker.
                // Do not include its live text in the template or overlay.
                if((g==177||g==194)&&(i==18||i==19)){
                    require(im.w==46&&im.h==49);
                    for(int row=18;row<=31;++row)
                        std::fill_n(&im.pixels[row*im.w+17],14,0);
                }
                it=images.emplace(id,std::move(im)).first;
            }
            slot(it->second,id,x,y);
        }
    };
    for(int g:{178,195}){
        trim(g,12,16,650,542); // launch light chase
        for(int k=0;k<6;++k){
            trim(g,23,24,34+126*k,420);
            trim(g,25,26,21+126*k,408);
            trim(g,27,33,338+76*k,69);
        }
        trim(g,40,43,782,46);
        trim(g,75,83,171,326);
        trim(g,84,90,559,327);
        for(int x:{215,564})trim(g,91,96,x,553);
        trim(g,109,113,679,309);
    }
    for(int g:{177,194}){
        for(int y:{189,389})trim(g,8,10,69,y);
        for(int y:{168,369})trim(g,11,13,69,y);
        for(int y:{342,408,474})trim(g,18,20,461,y);
    }
    // Generate each 3x frame once, not once per slot or per menu update.
    for(auto &[id,im]:images)if(id>=1000)im=trimFrame(im);
    // The badge interiors and launch strips use two inks per state.
    for(int g:{178,195}){
        bool dom=g==195;
        for(int i=50;i<70;++i){
            auto im=bitmap(a,g,i,g,0);
            require(im.w==23&&im.h>=20);
            bool captain=i>=60;
            int id=(dom?450:430)+i-50;
            for(int row:{0,23,45}){
                Patch p{captain?590:398,(captain?190:191)+row,19,16,{},"rating",id};
                for(int y=2;y<18;++y)for(int x=2;x<21;++x)
                    p.source.push_back(rgb565(im.pixels[y*im.w+x]));
                if(!row){
                    unsigned ink=dom?0x9cc6c6:0x84ffef;
                    images[id]=outlined(p.source,p.w,p.h,p.source[18],rgb565(ink));
                }
                patches.push_back(std::move(p));
            }
        }
        for(int i:{10,11}){
            auto im=bitmap(a,g,i,g,0);
            int l=19,t=dom?16:11;
            Patch p{650+l,542+t,dom?108:106,dom?19:25,{},"LAUNCH FLEET",(dom?472:470)+i-10};
            require(im.w>=l+p.w&&im.h>=t+p.h);
            for(int y=0;y<p.h;++y)for(int x=0;x<p.w;++x)
                p.source.push_back(rgb565(im.pixels[(y+t)*im.w+x+l]));
            auto bg=dom?p.source[3*p.w]:uint16_t(0);
            auto ink=dom?p.source[2*p.w+2]:p.source[3*p.w];
            images[p.image]=outlined(p.source,p.w,p.h,bg,ink);
            patches.push_back(std::move(p));
        }
    }
    struct Label {int group,x,y,w,h;const char *name;};
    constexpr Label labels[]={
        {8,195,226,66,13,"DOMINION SPACE"},
        {8,21,249,132,14,"EXIT POINT - 70,000 LIGHT YEARS"},
        {8,500,230,50,13,"BORG SPACE"},
        {8,16,313,75,13,"GAMMA QUADRANT"},
        {8,16,331,73,13,"ALPHA QUADRANT"},
        {8,508,303,61,13,"GALACTIC CORE"},
        {8,718,312,70,14,"DELTA QUADRANT"},
        {8,722,331,65,13,"BETA QUADRANT"},
        {8,243,342,73,13,"CARDASSIA PRIME"},
        {8,485,374,41,13,"ROMULUS"},
        {8,506,417,70,13,"ROMULAN SPACE"},
        {8,205,427,42,13,"BADLANDS"},
        {8,367,434,27,13,"BAJOR"},
        {8,473,478,30,13,"QO'NOS"},
        {8,223,505,86,13,"BAJORIAN WORMHOLE"},
        {8,291,557,25,13,"EARTH"},
        {177,672,111,112,16,"VISUAL STARLOG 31.1.4"},
        {177,703,331,82,16,"TACTICAL STATUS"},
        {194,703,331,82,16,"TACTICAL STATUS"},
        {178,254,257,27,11,"DEVICES"},
        {178,373,257,19,11,"CREW"},
        {178,473,257,51,11,"COMMENDATION"},
        {195,255,256,28,11,"DEVICES"},
        {195,404,256,19,11,"CREW"},
        {195,567,256,50,11,"COMMENDATION"}
    };
    // These panel markings include multicolor decorations and numeric strips.
    struct Detail {int group,x,y,w,h;};
    constexpr Detail details[]={
        {178,5,59,25,11},{178,9,181,22,9},{178,744,203,28,13},{178,745,285,17,12},
        {177,15,158,48,14},{177,29,222,34,23},{177,40,300,22,15},
        {177,32,344,32,20},{177,28,422,35,36},{177,423,141,18,12},
        {177,425,186,16,11},{177,420,204,26,47},{177,424,254,16,11},
        {177,755,131,30,172},
        {194,740,181,51,128},{195,739,187,52,161},{195,3,46,62,34}
    };
    int loaded=-1;
    Image bg{};
    for(auto &l:labels){
        if(loaded!=l.group){
            bg=bitmap(a,l.group,1,l.group,0);
            require(bg.w==800&&bg.h==600);
            loaded=l.group;
            if(loaded==8){
                Patch p{0,0,800,600,{},"STAR CHART",chart::plate};
                p.source.reserve(800*600);
                for(auto c:bg.pixels)p.source.push_back(rgb565(c));
                images.emplace(p.image,chart::background(p.source));
                patches.push_back(std::move(p));
            }
            for(auto &d:details)if(d.group==loaded){
                int id=600+int(&d-details);
                Patch p{d.x,d.y,d.w,d.h,{},"",id};
                Image sample{d.w,d.h,{}};
                for(int y=d.y;y<d.y+d.h;++y)for(int x=d.x;x<d.x+d.w;++x){
                    unsigned c=bg.pixels[y*800+x];
                    p.source.push_back(rgb565(c));
                    sample.pixels.push_back(c|0xff000000u);
                }
                images[id]=enlargeIcon(sample);
                patches.push_back(std::move(p));
            }
        }
        Patch p{l.x,l.y,l.w,l.h,{},l.name,400+int(&l-labels)};
        for(int y=0;y<p.h;++y)for(int x=0;x<p.w;++x)
            p.source.push_back(rgb565(bg.pixels[(p.y+y)*800+p.x+x]));
        if(l.group==8)images[p.image]=chart::legend(p.source,p.w,p.h,p.label,p.image-400);
        else{
            auto brightest=*std::max_element(p.source.begin(),p.source.end(),[](unsigned a,unsigned b){
                auto value=[](unsigned c){return 2*(c>>11)+((c>>5)&63)+2*(c&31);};
                return value(a)<value(b);
            });
            if(l.group==178||l.group==195){
                // At nine pixels the counters in COMMENDATION merge in
                // the bitmap. Use the same narrow strike as the crew panel.
                Image out{p.w*scale,p.h*scale,std::vector<uint32_t>(p.w*p.h*scale*scale,0xff000000)};
                Surface surface(out);
                auto cr=surface.cr;
                color(cr,((brightest>>11)*255/31<<16)|(((brightest>>5)&63)*255/63<<8)|((brightest&31)*255/31));
                auto width=[](char c){return c=='I'?1:c=='M'||c=='W'?5:3;};
                int total=-1;
                for(char c:p.label)total+=width(c)+1;
                cairo_translate(cr,scale,scale);
                cairo_scale(cr,scale*double(p.w-2)/total,scale);
                for(char c:p.label){
                    technical(cr,c,4,width(c),9);
                    cairo_translate(cr,width(c)+1,0);
                }
                cairo_surface_flush(surface.s);
                images[p.image]=std::move(out);
            }else images[p.image]=outlined(p.source,p.w,p.h,0,brightest);
        }
        patches.push_back(std::move(p));
    }
    // Separate map callouts have one bitmap for each selection state.
    constexpr Label factions[]={
        {9,195,523,82,21,"FEDERATION"},
        {11,153,456,101,22,"CARDASSIA"},
        {13,516,439,153,22,"KLINGON STAR EMPIRE"},
        {15,132,187,95,22,"JEM'HADAR"}
    };
    for(auto &l:factions)for(int state:{0,1}){
        auto im=bitmap(a,8,l.group+state,8,0);
        require(im.w==l.w&&im.h==l.h);
        Patch p{l.x,l.y,l.w,l.h,{},l.name,480+l.group-9+state,true};
        for(auto c:im.pixels)p.source.push_back(rgb565(c));
        // The two states share their star field. Differences identify the
        // actual ink, even on top of a bright nebula.
        auto other=bitmap(a,8,l.group+1-state,8,0);
        require(other.w==p.w&&other.h==p.h);
        std::vector<uint16_t> peer;
        for(auto c:other.pixels)peer.push_back(rgb565(c));
        images[p.image]=chart::legend(p.source,p.w,p.h,p.label,16+(l.group-9)/2,peer);
        patches.push_back(std::move(p));
    }
    // Map controls use the archive's 18px strike over a striped fill.
    auto strike=a.font(7);
    int controlId=500;
    for(auto &run:chart::controls){
        Patch p{run.x,run.y,run.width,18,{},run.text,controlId++,true};
        images[p.image]=chart::button(strike,run,p.source);
        patches.push_back(std::move(p));
    }
    // Bake each label at its final subpixel offset once. Cairo's sampling
    // origin would otherwise change with the size of the dirty rectangle
    // when the player switches alliances and back.
    for(const auto &p:patches)if(p.chartLabel()){
        auto &im=images.at(p.image);
        int x=p.x*9/5,y=p.y*9/5;
        int w=((p.x+p.w)*9+4)/5-x,h=((p.y+p.h)*9+4)/5-y;
        Image tile{w,h,std::vector<uint32_t>(w*h)};
        Surface layer(tile);
        cairo_translate(layer.cr,-x,-y);
        cairo_scale(layer.cr,1.8,1.8);
        paint(layer.cr,im,p.x,p.y,p.w,p.h);
        cairo_surface_flush(layer.s);
        im=std::move(tile);
    }
    // Briefing insignia arrive inside a video frame. Only repaint the two
    // measured RGB565 strips. A transition, subtitle or movie must pass through.
    patches.push_back({473,276,272,16,{},"UNITED FEDERATION OF PLANETS",490,false,0,
        "272x16-03c866ad151c865112167f36611725b280e20314815e1825d0564ae3c0646df3"});
    patches.push_back({490,273,244,14,{},"THE DOMINION ALLIANCE",491,false,0,
        "244x14-a367305c03b0fe28cd56792c2d3c50e26e38cc7b99fbd909f46fbc8afe1cec1a"});
    for(int i=0;i<2;++i){
        int g=i?192:175;
        auto im=bitmap(a,g,1,g,68,true);
        require(im.w==PointerMask::side&&im.h==PointerMask::side);
        // Menu pointers use rounded RGB555 shifted into the RGB565 buffer.
        // Repack the expanded 5-bit values without adding a green low bit.
        for(size_t k=0;k<im.pixels.size();++k)
            cursors[i].mask.ink[k]=rgb565(im.pixels[k])&~32u;
        cursors[i].hd=enlargeIcon(im);
    }
    auto background=bitmap(a,2,1,2,0);
    require(background.w==800&&background.h==600);
    for(auto c:background.pixels)sky.push_back(rgb565(c));
    struct Row {int first,top;};
    constexpr Row rows[]={{2,50},{107,115},{37,185},{142,255},{72,325},{177,395}};
    for(auto &row:rows){
        TitleTrack track;
        track.top=row.top;
        for(int stage=0;stage<35;++stage){
            auto im=bitmap(a,2,row.first+stage,2,0);
            require(im.w==TitleTrack::width&&im.h==TitleTrack::height);
            std::vector<uint16_t> colors;
            colors.reserve(im.pixels.size());
            for(auto c:im.pixels)colors.push_back(rgb565(c));
            track.add(std::move(colors));
        }
        titles.push_back(std::move(track));
    }
    if(trace)fprintf(stderr,"UI catalog: %zu sprites, %zu menu patches\n",sprites.size(),patches.size());
}

const Image &Artwork::photograph(int id){
    // Thumbnails are framed from the photograph when first shown.
    if(id>330&&id<=330+captains::count&&!images.count(id))
        images[id]=framed(photograph(id-330),captains::thumbnails[id-331],35,40,4);
    auto &im=images.at(id);
    if(photographs.erase(id))im=portrait::enlarge(im);
    return im;
}
void Artwork::invalidate(unsigned original){
    pointers.erase(original);
    auto it=variants.find(original);
    if(it==variants.end())return;
    glDeleteTextures(1,&it->second);
    variants.erase(it);
}
unsigned Artwork::classicTexture(unsigned original)const{
    auto it=variants.find(original);
    return it==variants.end()?0:it->second;
}
bool Artwork::upgrade(const std::string &key,std::vector<uint32_t> &pixels,int &w,int &h,unsigned original){
    auto it=sprites.find(key);
    if(it==sprites.end())return false;
    const auto &s=it->second;
    if(w!=padded(s.w)||h!=padded(s.h)||pixels.size()!=size_t(w*h))return false;
    // Both factions keep their software pointers apart from the console art.
    if(original&&(s.group==175||s.group==192))pointers.insert(original);
    Image base{w,h,{}};
    base.pixels.reserve(w*h);
    for(auto c:pixels)base.pixels.push_back(rgba(c));
    // Identify the backing strip before replacing the lettering.
    auto face=images.find(s.index);
    bool portrait=s.group==161&&s.index>0&&s.index<=captains::count&&face!=images.end();
    bool lettered=s.group==188||s.group==189||s.group==205||s.group==206;
    auto cached=prepared.extract(key);
    auto out=cached?std::move(cached.mapped().standard):
             portrait?Image{w*scale,h*scale,std::vector<uint32_t>(w*h*scale*scale)}
                     :enlargeIcon(base,lettered);
    if(lettered)control(out,base,s.group,s.index);
    bool navigation=((s.group==182||s.group==199)&&
                     ((s.index>=81&&s.index<=83)||(s.index>=90&&s.index<=92)))||
                    ((s.group==183||s.group==200)&&s.index>=54&&s.index<=59);
    if(portrait||navigation){
        Surface surface(out);
        cairo_scale(surface.cr,scale,scale);
        if(portrait)paint(surface.cr,framed(photograph(s.index),captains::combat[s.index-1],s.w,s.h,scale),
                          0,0,s.w,s.h,false,true);
        else symbol(surface.cr,s.group,s.index);
        cairo_surface_flush(surface.s);
        if(cairo_status(surface.cr)!=CAIRO_STATUS_SUCCESS)return false;
    }
    // Keep both versions resident so F1 can switch mid-mission without
    // asking the game to resend a texture or changing its coordinates.
    if(original){
        auto hd=cached?std::move(cached.mapped().classic):classic::rebuild(base,s.group,s.index);
        if(!hd.pixels.empty()){
            if(lettered)control(hd,base,s.group,s.index);
            if(navigation){
                Surface surface(hd);
                cairo_scale(surface.cr,scale,scale);
                symbol(surface.cr,s.group,s.index);
            }
            auto &variant=variants[original];
            glGenTextures(1,&variant);
            glBindTexture(GL_TEXTURE_2D,variant);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,hd.w,hd.h,0,GL_BGRA,GL_UNSIGNED_BYTE,hd.pixels.data());
            glBindTexture(GL_TEXTURE_2D,original);
            if(trace)fprintf(stderr,"Classic HUD %d/%d %dx%d\n",s.group,s.index,hd.w,hd.h);
        }
    }
    // Newly catalogued silhouettes and reflected banks were previously
    // passed through untouched. Preserve that path when Classic is off.
    if((s.group>=171&&s.group<=174)||
       ((s.group==187||s.group==204)&&((s.index>=72&&s.index<=79)||(s.index>=88&&s.index<=95))))
        return false;
    w=out.w;h=out.h;
    pixels.resize(w*h);
    std::transform(out.pixels.begin(),out.pixels.end(),pixels.begin(),rgba);
    if(trace)fprintf(stderr,"UI sprite %d/%d %dx%d %s\n",s.group,s.index,w,h,
        portrait?"portrait":"icon");
    return true;
}

bool Artwork::Patch::matches(const std::vector<uint16_t> &frame,const PointerMask &pointer)const{
    if(x<0||y<0||x+w>800||y+h>600)return false;
    if(image==chart::plate)return chart::matches(source,frame,pointer);
    if(signature){
        std::vector<uint32_t> values;
        values.reserve(w*h);
        for(int j=0;j<h;++j)
            values.insert(values.end(),frame.begin()+(y+j)*800+x,frame.begin()+(y+j)*800+x+w);
        return retro::Mods::keyOf(values,w,h)==signature;
    }
    // Skip selection brackets on the small captain list and tolerate only
    // pixels belonging to the pointer that will be drawn above this layer.
    int n=0,hidden=0;
    for(int j=inset;j<h-inset;++j)for(int i=inset;i<w-inset;++i){
        auto v=source[j*w+i];
        if(keyed&&!v)continue;
        if(frame[(y+j)*800+x+i]!=v){
            if(pointer.covers(x+i,y+j)){++hidden;continue;}
            if(caption(i,j)&&frame[(y+j)*800+x+i])continue;
            return false;
        }
        ++n;
    }
    return n>8&&n>=hidden;
}
Artwork::~Artwork(){
    for(auto &entry:variants)glDeleteTextures(1,&entry.second);
    if(texture)glDeleteTextures(1,&texture);
    for(auto &c:cursors)if(c.texture)glDeleteTextures(1,&c.texture);
}
bool Artwork::drawCursor(retro::gl::Canvas &canvas){
    if(!cursor)return false;
    auto &c=*cursor;
    if(!c.texture){
        glGenTextures(1,&c.texture);
        glBindTexture(GL_TEXTURE_2D,c.texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,c.hd.w,c.hd.h,0,GL_BGRA,GL_UNSIGNED_BYTE,c.hd.pixels.data());
    }
    retro::gl::Point quad[6];
    int n=0;
    for(int i:{0,1,3,0,3,2}){
        float u=i&1,v=i>>1;
        quad[n++]={c.mask.x+u*PointerMask::side,c.mask.y+v*PointerMask::side,0,1,~0u,0,u,v};
    }
    glViewport(240,0,1440,1080);
    glScissor(240,0,1440,1080);
    canvas.begin(quad,6,800,600);
    canvas.draw(0,6,c.texture,retro::gl::Premultiplied|retro::gl::Linear|retro::gl::ClampU|retro::gl::ClampV);
    return true;
}
void Artwork::menu(std::vector<uint16_t> &frame,int w,int h){
    cursor=nullptr;
    if(w!=800||h!=600||frame.size()!=800*600){
        visible.clear();phases.clear();readout.clear();active=false;return;
    }
    // Keep the pointer independent so moving it does not re-upload the
    // full 1440 x 1080 layer or invalidate the title and light animation.
    for(auto &c:cursors)if(c.mask.locate(frame)){cursor=&c;break;}
    const PointerMask absent;
    const auto &pointer=cursor?cursor->mask:absent;
    std::vector<int> next;
    for(auto &track:titles)next.push_back(track.detect(frame,pointer));
    for(size_t i=0;i<next.size();++i)if(next[i]>=0)
        titles[i].restore(frame,sky,next[i]);
    std::vector<size_t> hits;
    for(size_t i=0;i<patches.size();++i)
        if(patches[i].matches(frame,pointer))hits.push_back(i);
    // The tactical readout is composited by the mission, independently of
    // the panel background. Preserve every digit and refresh only on change.
    constexpr int rx=735,ry=350,rw=50,rh=172;
    std::vector<uint16_t> panel;
    for(auto i:hits)if(patches[i].label=="TACTICAL STATUS"){
        panel.reserve(rw*rh);
        for(int y=ry;y<ry+rh;++y){
            auto row=frame.begin()+800*y+rx;
            panel.insert(panel.end(),row,row+rw);
        }
        break;
    }
    bool changedPanel=panel!=readout;
    if(changedPanel){
        readout.swap(panel);
        if(!readout.empty())images[700]=lettering(readout,rw,rh,false);
    }
    std::vector<int> over;
    for(auto i:hits){
        auto &p=patches[i];
        // Exact video-frame signatures are checked before reading their
        // captions. Leave all other frames, including transitions, alone.
        if(p.signature&&!images.count(p.image)){
            std::vector<uint16_t> strip;
            for(int y=p.y;y<p.y+p.h;++y){
                auto row=frame.begin()+800*y+p.x;
                strip.insert(strip.end(),row,row+p.w);
            }
            // Both validated insignia use a nearly flat background.
            auto bg=p.image==490?rgb565(0x00487b):uint16_t(0);
            auto fg=rgb565(p.image==490?0xe2e8f0:0x596486);
            // Trace the weak and strong edges separately. The first path
            // keeps hairlines connected, the second restores stem contrast.
            bool federation=p.image==490;
            auto caption=outlined(strip,p.w,p.h,bg,fg,federation?.19:.48);
            auto core=outlined(strip,p.w,p.h,bg,fg,federation?.39:.66);
            Surface layer(caption);
            auto mask=cairo_image_surface_create_for_data(
                reinterpret_cast<unsigned char*>(core.pixels.data()),CAIRO_FORMAT_ARGB32,
                core.w,core.h,4*core.w);
            cairo_set_source_surface(layer.cr,mask,0,0);
            cairo_paint_with_alpha(layer.cr,.34);
            cairo_surface_destroy(mask);
            cairo_surface_flush(layer.s);
            images[p.image]=std::move(caption);
        }
        if(p.image>=500&&p.image<505){
            // Remove only verified glyph pixels. Each row has its own shade,
            // and either margin can be obscured by the software pointer.
            for(int j=0;j<p.h;++j){
                int y=p.y+j;
                auto dst=frame.data()+y*800+p.x;
                auto bg=pointer.covers(p.x-1,y)?dst[p.w]:dst[-1];
                for(int i=0;i<p.w;++i)if(p.source[j*p.w+i])dst[i]=bg;
            }
            continue;
        }
        // Clear the originals under inventory thumbnails and remastered art,
        // so they cannot show around the replacement.
        if(!p.replaced&&(p.image<300||p.image>=400))continue;
        for(int y=p.inset;y<p.h-p.inset;++y)for(int x=p.inset;x<p.w-p.inset;++x){
            const int at=(p.y+y)*800+p.x+x;
            if(p.caption(x,y)&&frame[at]&&frame[at]!=p.source[y*p.w+x]&&
               !pointer.covers(p.x+x,p.y+y))over.push_back(at);
            else if(p.source[y*p.w+x])frame[at]=0;
        }
    }
    // Ships sharing one render match together and report the same pixels.
    std::sort(over.begin(),over.end());
    over.erase(std::unique(over.begin(),over.end()),over.end());
    const bool changedCaption=over!=written;
    if(hits==visible&&phases==next&&!changedPanel&&!changedCaption)return;
    // A blinking light or a single title should not recreate a 6 MB layer.
    // Repaint its old and new footprints, including overlapping neighbours.
    int l=1440,t=1080,r=0,b=0;
    auto dirty=[&](int x,int y,int width,int height){
        l=std::min(l,std::max(0,int(x*1.8)-2));
        t=std::min(t,std::max(0,int(y*1.8)-2));
        r=std::max(r,std::min(1440,int((x+width)*1.8)+3));
        b=std::max(b,std::min(1080,int((y+height)*1.8)+3));
    };
    if(changedPanel)dirty(rx,ry,rw,rh);
    if(changedCaption){
        for(auto at:written)dirty(at%800,at/800,1,1);
        for(auto at:over)dirty(at%800,at/800,1,1);
        written.swap(over);
    }
    if(!active||phases.size()!=next.size())dirty(0,0,800,600);
    else{
        for(size_t i=0;i<next.size();++i)if(phases[i]!=next[i])
            dirty(TitleTrack::left,titles[i].top,TitleTrack::width,TitleTrack::height);
        std::vector<size_t> changed;
        std::set_symmetric_difference(visible.begin(),visible.end(),hits.begin(),hits.end(),
                                      std::back_inserter(changed));
        for(auto i:changed){
            auto &p=patches[i];
            dirty(p.x,p.y,p.w,p.h);
        }
    }
    visible.swap(hits);
    phases.swap(next);
    active=!visible.empty()||std::any_of(phases.begin(),phases.end(),[](int i){return i>=0;});
    if(!active||r<=l||b<=t)return;
    auto overlaps=[&](int x,int y,int width,int height){
        return 1.8*x<r&&1.8*y<b&&1.8*(x+width)>l&&1.8*(y+height)>t;
    };
    Image out{r-l,b-t,std::vector<uint32_t>((r-l)*(b-t))};
    Surface surface(out);
    auto cr=surface.cr;
    cairo_translate(cr,-l,-t);
    cairo_scale(cr,1.8,1.8);
    for(size_t i=0;i<phases.size();++i)if(phases[i]>=0&&
        overlaps(TitleTrack::left,titles[i].top,TitleTrack::width,TitleTrack::height)){
        if(trace)fprintf(stderr,"UI title %zu stage %d\n",i,phases[i]);
        title(cr,titles[i],phases[i],i);
    }
    if(!readout.empty()&&overlaps(rx,ry,rw,rh)){
        if(trace)fprintf(stderr,"UI tactical readout %dx%d\n",rw,rh);
        paint(cr,images.at(700),rx,ry,rw,rh);
    }
    for(auto i:visible){
        auto &p=patches[i];
        if(!overlaps(p.x,p.y,p.w,p.h))continue;
        if(trace){
            if(p.image>=1000)fprintf(stderr,"UI trim %d/%d at %d,%d\n",(p.image-1000)/256,(p.image-1000)%256,p.x,p.y);
            else fprintf(stderr,"UI menu %d,%d %d %s\n",p.x,p.y,p.image,p.label.c_str());
        }
        cairo_save(cr);
        const auto &im=photograph(p.image);
        if(p.chartLabel()||p.image==chart::plate){
            cairo_identity_matrix(cr);
            paint(cr,im,p.x*9/5-l,p.y*9/5-t,im.w,im.h);
        }else{
            cairo_rectangle(cr,p.x+p.inset,p.y+p.inset,p.w-2*p.inset,p.h-2*p.inset);
            if(p.captioned){
                for(auto at:written)cairo_rectangle(cr,at%800,at/800,1,1);
                cairo_set_fill_rule(cr,CAIRO_FILL_RULE_EVEN_ODD);
            }
            cairo_clip(cr);
            paint(cr,im,p.x,p.y,p.w,p.h,false,p.replaced);
        }
        cairo_restore(cr);
    }
    cairo_surface_flush(surface.s);
    if(!texture){
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1440,1080,0,GL_BGRA,GL_UNSIGNED_BYTE,nullptr);
    }else glBindTexture(GL_TEXTURE_2D,texture);
    glTexSubImage2D(GL_TEXTURE_2D,0,l,t,out.w,out.h,GL_BGRA,GL_UNSIGNED_BYTE,out.pixels.data());
}
}
