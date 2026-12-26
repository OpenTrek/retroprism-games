#include "classic.hpp"
#include "artwork.hpp"
#include <cairo.h>

namespace hud::classic {
namespace {
using catalog::Image;
constexpr double pi=3.141592653589793;
constexpr int scale=3;

struct Pen {
    cairo_t *cr;
    const Image &src;
    unsigned ink(int x,int y)const{
        return x<src.w&&y<src.h?src.pixels[y*src.w+x]&0xffffff:0;
    }
    void color(unsigned c){
        cairo_set_source_rgb(cr,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.);
    }
    void fill(unsigned c){color(c);cairo_fill(cr);}
    void stroke(unsigned c,double w){
        color(c);
        cairo_set_line_width(cr,w);
        cairo_stroke(cr);
    }
    void box(double x,double y,double w,double h,unsigned c){
        cairo_rectangle(cr,x,y,w,h);
        fill(c);
    }
    void capsule(double x,double y,double w,double h,unsigned c){
        double r=h/2;
        cairo_arc(cr,x+w-r,y+r,r,-pi/2,pi/2);
        cairo_arc(cr,x+r,y+r,r,pi/2,3*pi/2);
        cairo_close_path(cr);
        fill(c);
    }
    void ring(double x,double y,double r,double width,unsigned c){
        cairo_arc(cr,x,y,r,0,2*pi);
        stroke(c,width);
    }
    void cut(){
        cairo_set_operator(cr,CAIRO_OPERATOR_CLEAR);
        cairo_fill(cr);
        cairo_set_operator(cr,CAIRO_OPERATOR_OVER);
    }

    // The radar viewport draws contacts, terrain and grid first. Only the
    // bezel is opaque. The opening must also clip lines at maximum zoom.
    void radar(bool dominion){
        if(!dominion){
            box(0,0,165,173,0x080808);
            box(0,0,165,29,0x523910);
            capsule(1,4,162,21,0x211508);
            capsule(2,5,160,19,0x624110);
            capsule(116,5,45,18,0x080808);
            box(52,0,62,13,0x100808);
            for(int j=0;j<2;j++){
                box(54,5*j,25,4,ink(66,5*j+2));
                box(81,5*j,32,4,ink(96,5*j+2));
            }
            capsule(3,151,158,18,0xa46a20);
            for(int x:{28,133})box(x,147,1,22,0x624110);
            for(int x:{4,153})for(int y:{31,36,137,142})
                capsule(x,y,9,2.5,0x8b5a18);
        }
        double x=82.5,y=88;
        double radius=dominion?75.5:74.8;
        cairo_arc(cr,x,y,radius+2,0,2*pi);
        cut();
        unsigned rim=dominion?0x42694e:0x956529;
        unsigned tick=dominion?0x739a87:0x6a4a18;
        unsigned light=dominion?0x8bd5aa:0xdeac39;
        ring(x,y,radius+3.2,6.6,dominion?0x172524:0x201508);
        for(double d:{0.,2.7,6.4})ring(x,y,radius+d,.58,rim);
        for(int i=0;i<144;++i){
            double a=i*pi/72;
            double start=radius+(i%3?2.7:0.);
            cairo_move_to(cr,x+start*std::cos(a),y+start*std::sin(a));
            cairo_line_to(cr,x+(radius+6.4)*std::cos(a),y+(radius+6.4)*std::sin(a));
            stroke(tick,i%3?.36:.64);
        }
        for(int i=0;i<10;++i){
            double a=i*pi/5;
            cairo_arc(cr,x,y,radius+1.15,a-.041,a+.041);
            stroke(light,1.9);
        }
    }
    void contact(int id){
        if(id==20){
            cairo_move_to(cr,16,1);cairo_line_to(cr,28,31);
            cairo_line_to(cr,16,24);cairo_line_to(cr,4,31);
            cairo_close_path(cr);fill(0xffffff);
        }else if(id==35){
            ring(16,16,14.4,1.1,0xffef31);
            cairo_arc(cr,16,16,2.8,0,2*pi);fill(0xffef31);
        }else{
            // Sample the brightest edge of the selected friend/foe sprite.
            unsigned edge=0,brightness=0;
            for(auto c:src.pixels){
                unsigned b=(c&255)+((c>>8)&255)+((c>>16)&255);
                if(b>brightness){brightness=b;edge=c;}
            }
            bool down=id==41;
            if(down){cairo_translate(cr,0,32);cairo_scale(cr,1,-1);}
            cairo_move_to(cr,16,2.5);cairo_line_to(cr,30,28);
            cairo_line_to(cr,2,28);cairo_close_path(cr);
            color(ink(16,16));cairo_fill_preserve(cr);
            cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
            stroke(edge,1.65);
        }
    }

    void fleetSlot(int id){
        // The left shoulder carries the captain name, while the ellipse
        // opens onto the live damage silhouette and its two banks of LEDs.
        auto left=ink(8,5),right=ink(74,5);
        box(1,0,76,12,left);
        box(39,0,38,12,right);
        box(54,12,23,39,right);
        box(35,49,42,2,right);
        if(id==10)box(38,0,1,12,0x081831);
        cairo_save(cr);
        cairo_translate(cr,54,25.6);
        cairo_scale(cr,20,24);
        cairo_arc(cr,0,0,1,0,2*pi);
        cairo_restore(cr);
        cut();
    }

    void status(){
        // The live 3D preview and the six variable-length bars sit below
        // this transparent frame. Leave the original text anchors clear.
        box(0,0,163,14,0x000008);
        box(0,14,163,1,0x000008);
        box(0,15,4,91,0x000008);
        box(159,15,4,91,0x000008);
        box(0,99,163,4,0x000008);
        unsigned gold=ink(10,8);
        for(int side=0;side<2;side++){
            cairo_save(cr);
            if(side){cairo_translate(cr,163,0);cairo_scale(cr,-1,1);}
            cairo_move_to(cr,1,17);cairo_line_to(cr,1,8);
            cairo_arc(cr,6,8,5,pi,1.5*pi);
            cairo_line_to(cr,side?9:21,3);
            cairo_line_to(cr,side?9:21,14.5);
            cairo_line_to(cr,4,14.5);cairo_line_to(cr,4,17);
            cairo_close_path(cr);fill(gold);
            box(1,20,2.6,side?20:15,gold);
            box(1,side?63:37,2.6,side?35:61,gold);
            cairo_arc(cr,6,96,3.7,pi/2,pi);
            stroke(gold,2.5);
            cairo_restore(cr);
        }
        box(5,98.5,6,2.5,gold);
        box(14,98.5,144,2.5,gold);
        for(int i=0;i<3;++i)box(159,42+i*7,3.6,4.8,ink(161,44+i*7));
    }
    void crew(int id){
        if(id<=5){
            capsule(0,0,65,20,ink(56,10));
            cairo_rectangle(cr,0,0,14,20);
            cairo_clip(cr);
            capsule(0,0,65,20,ink(8,10));
        }else if(id<=8){
            capsule(0,0,53,14,ink(49,7));
            box(0,0,42,14,ink(27,7));
            box(42,0,1.5,14,0x081831);
        }else if(id<=11){
            capsule(0,0,48,14,ink(18,7));
            box(24,0,24,14,ink(18,7));
        }else{
            capsule(0,0,40,19,ink(8,10));
            box(25,0,19,19,ink(32,9));
        }
    }
    void weapon(int id){
        // Power bars are separate game primitives drawn *after* this bank.
        bool phaser=id>=5;
        auto blue=ink(9,1),red=ink(56,44);
        cairo_move_to(cr,1.6,11);
        cairo_arc(cr,8,8,6.4,pi,pi*1.5);
        cairo_arc(cr,62,8,6.4,-pi/2,0);
        cairo_line_to(cr,68.4,11);
        stroke(blue,2.6);
        box(67,13,3,18,blue);
        box(0,13,3,18,ink(1,23));
        capsule(5,8,9,9,ink(8,11));
        box(10,8,5,9,0x080808);
        for(int side=0;side<2;side++){
            cairo_save(cr);
            if(side){cairo_translate(cr,70,0);cairo_scale(cr,-1,1);}
            cairo_move_to(cr,0,33);cairo_line_to(cr,3,33);
            cairo_arc_negative(cr,9,33,6,pi,pi/2);
            double end=side?29:12;
            cairo_line_to(cr,end,39);cairo_line_to(cr,end,49);
            cairo_line_to(cr,8,49);
            cairo_arc(cr,8,41,8,pi/2,pi);
            cairo_close_path(cr);fill(side?red:ink(7,44));
            cairo_restore(cr);
        }
        for(int i=0;i<(phaser?6:2);i++){
            double y=(phaser?4:6)+i*(phaser?6:16);
            box(39,y,23,phaser?4:15,0x414141);
            box(39,y+(phaser?1:5),23,phaser?2:5,phaser?0x6a6a6a:0x838b8b);
        }
        for(int i=0;i<5;i++)box(39+i*5.75,3,.65,36,0x8b8b8b);
        if(phaser)for(int i=0;i<3;i++)box(43+i*3,43,1.4,5,0x620008);
    }

    // Each sprite is one independently tinted pair of shield marks.
    void shield(int id){
        bool small=id>=80;
        int n=(id-64)%16;
        double cx=small?17:31.5,cy=small?20:38;
        if(n>=8){cairo_translate(cr,0,small?19:37);cairo_scale(cr,1,-1);}
        for(int sign:{-1,1}){
            double a=(n%8+.85)*.166;
            double dx=sign*std::cos(a),dy=-std::sin(a);
            cairo_move_to(cr,cx+dx*(small?13:25),cy+dy*(small?16:32));
            cairo_line_to(cr,cx+dx*(small?16.6:31),cy+dy*(small?20:39));
            stroke(small?0xcdcdcd:0x949494,small?1.75:2.55);
        }
    }
    void targeting(int id){
        // Refit the four targeting glyphs over their traced wedge. Sample
        // the colored inks from this particular idle/hover/selected frame.
        int k=(id-1)/3;
        constexpr double centers[][2]={{24,21},{25,24},{22,22},{22,19}};
        double x=centers[k][0],y=centers[k][1];
        unsigned red=0,green=0;
        for(auto c:src.pixels){
            if(((c>>16)&255)>((red>>16)&255))red=c;
            if(((c>>8)&255)>((green>>8)&255))green=c;
        }
        auto fg=k==1?green:red;
        auto bg=ink(k==0?11:6,k==0?27:19);
        cairo_arc(cr,x,y,13.5,0,2*pi);fill(bg);
        ring(x,y,12,1.25,k==3?green:fg);
        if(k!=1)ring(x,y,9,1.1,fg);
        if(k!=3){cairo_arc(cr,x,y,k==1?6:4,0,2*pi);fill(k==1?bg:fg);}
        if(!k)return;
        cairo_save(cr);
        cairo_translate(cr,x,y);
        for(int j=0;j<4;j++){
            double r=k==3?9:13;
            cairo_move_to(cr,0,-r);
            cairo_line_to(cr,4,6-r);
            cairo_line_to(cr,-4,6-r);
            cairo_close_path(cr);
            fill(k==3?green:fg);
            cairo_rotate(cr,pi/2);
        }
        cairo_restore(cr);
    }
    void collar(int id){
        if(id<59){cairo_translate(cr,0,42);cairo_scale(cr,1,-1);}
        cairo_move_to(cr,0,42);
        cairo_curve_to(cr,4,17,21,0,48,0);
        cairo_curve_to(cr,75,0,92,17,96,42);
        cairo_line_to(cr,81,42);
        cairo_curve_to(cr,77,16,66,1.4,48,1.4);
        cairo_curve_to(cr,30,1.4,19,16,15,42);
        cairo_close_path(cr);
        fill(ink(8,id<59?4:37));
    }
};
}

Image rebuild(const Image &source,int group,int index){
    // Counterpart groups in the Dominion bank use different panel shapes.
    // Trace those skins from their own palette instead of recoloring LCARS.
    const int bank=group>=197&&group<=208?group-17:group;
    if(!((bank>=180&&bank<=184)||(bank>=187&&bank<=191)||(group>=171&&group<=174)||group==163))return {};
    catalog::require(source.w>0&&source.h>0&&source.w<=256&&source.h<=256&&
                     source.pixels.size()==size_t(source.w*source.h));
    const bool shield=bank==187&&index>=64&&index<96;
    const bool target=group==187&&index>=1&&index<=12;
    const bool collar=group==187&&index>=54&&index<=63;
    const bool radar=bank==191&&index==2;
    const bool marker=bank==191&&(index==20||index==35||index==41||index==44||index==47);
    const bool slot=group==183&&index>=8&&index<=11;
    const bool status=group==181&&index==1;
    const bool crew=group==188&&index>=2&&index<=20;
    const bool weapon=group==189&&index>=2&&index<=7;
    // Trace the keyed outline and each flat paint region for the wheel
    // sectors, command glyphs, moving readouts, trim and ship silhouettes.
    const bool redraw=shield||collar||marker||slot||status||crew||weapon||(group==191&&index==2);
    if(!redraw&&!radar&&!target)return traceTrim(source);
    Image im=redraw?Image{scale*source.w,scale*source.h,
                      std::vector<uint32_t>(source.pixels.size()*scale*scale)}:traceTrim(source);
    auto surface=cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(im.pixels.data()),
        CAIRO_FORMAT_ARGB32,im.w,im.h,im.w*4);
    auto cr=cairo_create(surface);
    cairo_scale(cr,scale,scale);
    Pen pen{cr,source};
    if(radar)pen.radar(group==208);
    else if(target)pen.targeting(index);
    else if(marker)pen.contact(index);
    else if(slot)pen.fleetSlot(index);
    else if(status)pen.status();
    else if(crew)pen.crew(index);
    else if(weapon)pen.weapon(index);
    else if(shield)pen.shield(index);
    else if(collar)pen.collar(index);
    bool ok=cairo_status(cr)==CAIRO_STATUS_SUCCESS;
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return ok?im:Image{};
}
}
