#include "hud.hpp"
#include "classic.hpp"
#include "type.hpp"
#include "chart.hpp"
#include "artwork.hpp"
#include "pause.hpp"
#include "plates.hpp"
#include "portrait.hpp"
#include "devpanel.hpp"
#include <stdexcept>
#include <unistd.h>

static void check(bool test,const char *what){
    if(!test)throw std::runtime_error(what);
}

int main(){
    std::vector<uint16_t> words(65536);
    for(unsigned i=0;i<words.size();++i)words[i]=i;
    std::vector<uint32_t> expanded;
    hud::expandTextLayer(words,expanded);
    check(expanded.size()==words.size(),"text surface size");
    for(unsigned c:words){
        unsigned r=(c>>11)&31,g=(c>>5)&63,b=c&31;
        unsigned expected=(c?0xff000000u:0)|(r*255/31)|((g*255/63)<<8)|((b*255/31)<<16);
        check(expanded[c]==expected,"lossless keyed RGB565 text");
    }
    // Two nearly identical bitmap glyphs separated by a one-pixel gap.
    // A palette change in a single corner must survive without OCR or reflow.
    const std::vector<uint16_t> strip={
        0x4208,0xffff,0x4208,0,0x4208,0xffff,0x4208,
        0xffff,0,0xffff,0,0xffff,0,0xffff,
        0xffff,0,0xffff,0,0xffff,0,0xffff,
        0x4208,0xffff,0x4208,0,0x4208,0xffff,0x07e0
    };
    for(bool keyed:{true,false}){
        auto hd=hud::lettering(strip,7,4,keyed);
        check(hd.w==21&&hd.h==12,"unchanged lettering aspect ratio");
        for(int y=0;y<4;++y)for(int x=0;x<7;++x){
            unsigned c=strip[y*7+x];
            unsigned sample=hd.pixels[(3*y+1)*hd.w+3*x+1];
            check((sample>>24)==(!c&&keyed?0u:255u),"black ink or transparent gap");
            unsigned packed=((sample>>8)&0xf800)|((sample>>5)&0x7e0)|((sample>>3)&31);
            check(packed==c,"letter position, color or spacing");
        }
    }
    bool invalid=false;
    try{hud::lettering(strip,8,4,false);}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated lettering");
    // One synthetic type-22 glyph with two nonzero coverage levels.
    catalog::Bytes data(26,0);
    data[0]=2;data[18]=3;data[20]=5;data[22]=26;
    data.insert(data.end(),{2,2,2, 1,2,1, 0,2,0, 0,2,0, 2,2,2});
    hud::Fonts fonts;
    fonts.add(1,data);
    std::vector<uint16_t> frame(800*600);
    auto put=[&](int at,int ink){
        for(int i=0;i<15;++i)
            if(auto level=data[26+i])frame[at+800*(i/3)+i%3]=level==2?ink:123;
    };
    int p=800*500+100;
    put(p,0xf81f);
    frame[p+10]=0xabcd;
    auto &letters=fonts.extract(frame,false);
    check(letters.size()==1&&letters[0].x==100&&letters[0].y==500&&
          letters[0].color==0xf81f,"mission glyph or position");
    check(!frame[p]&&!frame[p+800]&&frame[p+10]==0xabcd,"mask removal");
    put(p,456);frame[p+800]=111;
    put(800*412+77,789);
    auto before=frame;
    check(fonts.extract(frame,false).empty()&&frame==before,"partial glyph or split viewport");
    std::fill(frame.begin(),frame.end(),321);
    put(p,0);
    before=frame;
    check(fonts.extract(frame,true).empty()&&frame==before,"isolated menu decoration");
    put(p+5,0);
    check(fonts.extract(frame,true).size()==2&&frame[p]==321&&frame[p+5]==321,"dark menu run");
    data.pop_back();
    invalid=false;
    try{fonts.add(1,data);}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated font");

    // Technical strikes are rasterized from paths. The 12px A must have
    // an arch with a counter, a solid crossbar and open space below it.
    auto surface=cairo_image_surface_create(CAIRO_FORMAT_A8,50,120);
    auto cr=cairo_create(surface);
    cairo_scale(cr,10,10);
    cairo_set_source_rgb(cr,1,1,1);
    check(hud::technical(cr,'A',5,5,12),"technical A");
    cairo_surface_flush(surface);
    auto mask=cairo_image_surface_get_data(surface);
    int stride=cairo_image_surface_get_stride(surface);
    check(mask[6*stride+21]>245&&mask[30*stride+21]==0&&mask[56*stride+21]>245&&
          mask[90*stride+21]==0&&mask[90*stride+5]>245,"12px A landmarks");
    check(!hud::technical(cr,'a',1,6,6),"no forced case conversion");
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    std::fill(frame.begin(),frame.end(),0);

    int w=64,h=32;
    std::vector<uint32_t> pixels(w*h,0);
    check(!hud::button("unrelated",pixels,w,h)&&w==64&&h==32,"unknown texture");
    check(!hud::button("64x32-58fb64c15d0d92ce3576ad54f4a14b3d08e1867abc5d1655c17e62cbddea3b4e",
                       pixels,w,h)&&w==64&&h==32,"keep original station lettering");
    check(hud::button("64x32-0ae00bd7fe9209411954fe6f741e169c71fa05de8622e27c6d76651659a9fbec",
                      pixels,w,h)&&w==192&&h==96,"unlettered cap dimensions");
    check(pixels[25*w+12]>>24==255&&pixels.back()==0,"coverage and padding");
    // Transparent RGB edges must stay premultiplied during enlargement.
    auto icon=hud::enlargeIcon({2,2,{0xffff0000,0,0xffff0000,0xffff0000}});
    check(icon.w==6&&icon.h==6&&icon.pixels.size()==36,"icon dimensions");
    check(icon.pixels[7]==0xffff0000&&icon.pixels[10]==0,"texel centers");
    check((icon.pixels[14]>>24)>220,"continuous diagonal");
    for(auto c:icon.pixels)
        check((c>>24)==((c>>16)&255)&&!(c&65535),"transparent red edge");
    auto single=hud::enlargeIcon({1,1,{0xff804020}});
    check(single.pixels==std::vector<uint32_t>(9,0xff804020),"edge clamp");
    invalid=false;
    try{hud::enlargeIcon({2,2,{0}});}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated icon");
    // Synthetic padded mission sprites exercise the same reconstruction
    // as the local archive without shipping any of the original artwork.
    auto build=[](int group,int index,int w,int h,unsigned ink=0xff93c4e0){
        return hud::classic::rebuild({w,h,std::vector<uint32_t>(w*h,ink)},group,index);
    };
    auto sample=[](const catalog::Image &im,int x,int y){return im.pixels.at((3*y+1)*im.w+3*x+1);};
    auto bezel=build(191,2,256,256);
    check(bezel.w==768&&bezel.h==768&&!sample(bezel,82,88)&&sample(bezel,4,88)&&
          !sample(bezel,190,90),"radar aperture, ring or padding");
    auto slot=build(183,10,128,64);
    check(sample(slot,6,5)&&!sample(slot,54,26)&&!sample(slot,79,40),"fleet cutout");
    auto summary=build(181,1,256,128);
    check(!sample(summary,80,55)&&sample(summary,80,99),"preview and status border");
    auto weapon=build(189,4,128,64);
    check(sample(weapon,45,12)&&!sample(weapon,19,25),"weapon bank and live readout");
    auto top=build(187,64,64,64),bottom=build(187,72,64,64);
    check(sample(top,3,33)&&!sample(top,3,3)&&sample(bottom,3,3)&&!sample(bottom,3,33),
          "independent mirrored shield LEDs");
    auto dim=build(188,5,128,32,0xff132548),bright=build(188,4,128,32);
    check(dim.pixels!=bright.pixels&&!sample(dim,89,8),"control state and padding");
    check(build(161,23,32,32).pixels.empty(),"captain portrait overwritten");
    hud::Artwork art;
    auto copy=pixels;
    check(!art.upgrade("unknown",pixels,w,h)&&pixels==copy,"unknown artwork");
    auto untouched=frame;
    art.menu(frame,640,480);
    check(!art.overlay()&&untouched==frame,"unexpected menu dimensions");
    art.menu(frame,800,600);
    check(!art.overlay()&&untouched==frame,"unrecognized menu");
    // Map captions use their own spacing. Match only the original strike
    // pixels, preserving the transparent gap under the software cursor.
    catalog::Bytes chartFont(420+18*5);
    int rec=2+12*('A'-32);
    chartFont[rec+4]=5;chartFont[rec+6]=18;
    chartFont[rec+8]=164;chartFont[rec+9]=1;
    chartFont[420+2]=8;chartFont[420+5+1]=4;
    std::vector<uint16_t> ink;
    auto button=hud::chart::button(chartFont,{0,0,15,"A A"},ink);
    check(button.w==45&&button.h==54&&ink[2]==0x7390&&ink[16]==0x39c8&&
          ink[12]==0x7390&&!ink[7],"map button mask and advance");
    chartFont.pop_back();
    invalid=false;
    try{hud::chart::button(chartFont,{0,0,5,"A"},ink);}
    catch(const std::runtime_error &){invalid=true;}
    check(invalid,"short map strike");
    std::vector<uint16_t> peer(82*21),active(peer);
    for(int y=2;y<19;++y)active[y*82+10]=0xf800;
    auto label=hud::chart::legend(active,82,21,"FEDERATION",16,peer);
    check(label.w==246&&label.h==63&&!label.pixels[0]&&
          label.pixels[20*246+29]==0xffff0000,"keyed faction color and position");
    for(size_t row=0;row<6;++row){
        int end=row==2?30:29;
        auto idle=hud::titlePose(row,0),hover=hud::titlePose(row,15);
        check(idle.width==1&&idle.height==1&&idle.face==1,"idle engraving");
        check(hover.width>1&&hover.height<1&&hover.face==0&&hover.rim==1,"luminous bevel");
        check(hud::titlePose(row,end).width>0&&!hud::titlePose(row,end+1).width,
              "collapse before flash");
    }
    // The sky plate must never hide unknown screens or live controls.
    std::vector<uint16_t> field(800*600,0);
    auto observed=field;
    hud::PointerMask chartPointer;
    observed[60*800+300]=0xffff;
    observed[532*800+208]=0xfeef;
    check(hud::chart::matches(field,observed,chartPointer),"map buttons and faction states");
    observed[400*800+459]=0x5a5a;
    check(!hud::chart::matches(field,observed,chartPointer),"changed map marker");
    chartPointer.x=459;chartPointer.y=400;chartPointer.ink[0]=0x5a5a;
    check(hud::chart::matches(field,observed,chartPointer),"pointer on map marker");
    check(!hud::chart::matches(field,{},chartPointer),"truncated star field");
    field[100*800+184]=0xffff;
    auto chart=hud::chart::background(field);
    auto at=[&](int x,int y){return chart.pixels[((y*9+4)/5)*chart.w+(x*9+4)/5];};
    check(chart.w==1440&&chart.h==1080&&!at(300,60)&&!at(208,532),"chart cutouts");
    check(at(184,100)>0xff555555&&at(180,100)==0xff000000,"isolated star position");
    check(at(693,448)==0xffff0008&&at(114,457)==0xff418152,"faction inks");
    check(at(374,491)==0xffa19c93&&at(459,400)==0xffc5c2c5,"system marker anchors");
    check(at(60,497)!=0xff000000&&at(60,502)==0xff000000,"chart guide width");
    // A live result changes across both tile seams. The cached partial
    // repaint must agree with a clean render, including after dismissal.
    hud::Results results;
    std::vector<uint16_t> report(800*600);
    check(!results.matches(report)&&!results.matches({}),"no results without a plate");
    auto &blank=results.render(report);
    check(blank.w==1440&&blank.h==1080,"native results viewport");
    for(int y=55;y<69;++y)for(int x=75;x<88;++x)
        report[y*800+x]=x<82?0x07e0:0xf800;
    auto changed=results.render(report);
    check(changed.pixels[108*1440+140]==0xff00ff00,"live result color");
    check(changed.pixels==hud::Results{}.render(report).pixels,"results tile boundaries");
    std::fill(report.begin(),report.end(),0);
    auto &clean=results.render(report);
    check(std::all_of(clean.pixels.begin(),clean.pixels.end(),[](auto c){return c==0xff000000;}),
          "results clear old score");

    // A synthetic two-state animation with a transparent margin and pointer.
    hud::TitleTrack track;
    track.top=50;
    std::vector<uint16_t> sky(800*600,0x0290),sprite(180*100);
    for(int y=38;y<60;++y)for(int x=12;x<168;++x)sprite[y*180+x]=0x42a1;
    track.add(sprite);
    sprite[50*180+100]=0xffff;
    track.add(sprite);
    track.add(std::vector<uint16_t>(180*100)); // blank transition
    frame=sky;
    for(int k=0;k<18000;++k)if(sprite[k])
        frame[(50+k/180)*800+320+k%180]=sprite[k];
    hud::PointerMask pointer;
    check(track.detect(frame,pointer)==1,"guest animation phase");
    check(track.detect(frame,pointer)==1,"stationary phase");
    int corner=800*98+376;
    pointer.ink[0]=0x51a4;pointer.ink[23]=0xe21a;
    frame[corner]=pointer.ink[0];frame[corner+801]=pointer.ink[23];
    check(track.detect(frame,pointer)==-1,"unrecognized overlay");
    check(pointer.locate(frame)&&pointer.covers(376,98)&&!pointer.covers(377,98),
          "cursor mask and transparent hole");
    check(track.detect(frame,pointer)==1,"occluded title");
    frame[corner+801]=0;
    check(!pointer.locate(frame)&&track.detect(frame,pointer)==-1,"partial pointer");
    track.restore(frame,sky,1);
    check(frame==sky&&track.detect(frame,pointer)==-1,"starfield restoration");
    check(!pointer.locate({0x51a4}),"truncated cursor surface");
    bool shortFrame=false;
    try{track.add({0});}catch(const std::runtime_error &){shortFrame=true;}
    check(shortFrame,"truncated animation");

    // A synthetic dialog kit: three distinct corner pieces and one window.
    using Kit=hud::Dialogs;
    auto piece=[](unsigned seed){
        Kit::Piece p(Kit::width*Kit::height);
        for(size_t i=0;i<p.size();++i)p[i]=uint16_t(seed+i*37%8191);
        return p;
    };
    const auto left=piece(0x2000),right=piece(0x6000),base=piece(0xa000);
    Kit kit;
    kit.set(left,right,base);
    std::vector<uint16_t> scene(800*600,0x0841);
    auto stamp=[&](std::vector<uint16_t> &to,const Kit::Piece &p,int x,int y){
        for(int row=0;row<Kit::height;++row)
            std::copy_n(p.begin()+row*Kit::width,Kit::width,to.begin()+(y+row)*800+x);
    };
    auto fill=[](std::vector<uint16_t> &to,int x,int y,int w,int h,uint16_t color){
        for(int row=y;row<y+h;++row)std::fill_n(to.begin()+row*800+x,w,color);
    };
    auto window=[&](int x,int y,int w,int h){
        auto out=scene;
        fill(out,x,y,w,h,0x0001);
        stamp(out,left,x,y);stamp(out,right,x+w-Kit::width,y);
        stamp(out,base,x,y+h-Kit::height);
        return out;
    };
    auto dialog=window(200,69,400,462);
    auto found=kit.find(dialog);
    check(found.size()==1&&found[0].x==200&&found[0].y==69&&found[0].w==400&&
          found[0].h==462,"dialog rectangle");
    // Side tiles hide all but the last row of the lower corner.
    fill(dialog,200,499,400,31,0x0001);
    check(kit.find(dialog).size()==1,"covered lower corner");
    fill(dialog,240,75,22,22,0xffff);
    check(kit.find(dialog).size()==1,"pointer over a corner");
    check(kit.find(scene).empty(),"no dialog");
    check(!Kit::loading(found)&&Kit::loading(kit.find(window(200,245,400,110))),"loading box");

    hud::PauseHold hold;
    check(!hold.menu(window(200,69,400,462),found),"menu before any mission");
    hold.mission();
    auto first=window(200,69,400,462);
    check(hold.menu(first,kit.find(first))&&hold.active(),"pause holds the mission");
    auto second=window(250,200,300,200);
    check(hold.menu(second,kit.find(second)),"next dialog over the same picture");
    auto other=second;
    fill(other,0,0,800,60,0x7bef);
    check(!hold.menu(other,kit.find(other))&&!hold.active(),"different screen");
    check(!hold.menu(scene,{}),"menu without a dialog");
    check(hold.menu(second,kit.find(second)),"same picture returns");
    auto clipped=second;
    hold.clip(clipped);
    check(!clipped[0]&&clipped[200*800+250]==second[200*800+250],"clip to the dialog");
    // Badlands: the clouds move behind the menu and the combat HUD stays.
    auto combat=[&](std::vector<uint16_t> picture,uint16_t cloud,uint16_t panel){
        for(int y=0;y<600;++y)for(int x=0;x<800;++x){
            if(x>=200&&x<600&&y>=69&&y<531)continue;
            picture[y*800+x]=y<420?uint16_t(cloud+x%7):x%3?panel:0;
        }
        return picture;
    };
    hud::PauseHold storm;
    storm.mission();
    const auto calm=combat(first,0x1000,0x39e7),moved=combat(first,0x2000,0x39e7);
    check(storm.menu(calm,kit.find(calm))&&storm.menu(moved,kit.find(moved)),
          "moving clouds behind a pause");
    const auto fleet=combat(first,0x2000,0x7000);
    check(!storm.menu(fleet,kit.find(fleet)),"another screen with a lower panel");
    hud::PauseHold empty;
    empty.mission();
    const auto dark=combat(first,0x1000,0),night=combat(first,0x2000,0);
    check(empty.menu(dark,kit.find(dark))&&!empty.menu(night,kit.find(night)),
          "a flat lower half proves nothing");
    hold.mission();
    check(!hold.active()&&!hold.menu(scene,{})&&!hold.menu(first,kit.find(first)),
          "a full screen after the mission is not a pause");

    hud::Plates plates;
    std::vector<uint16_t> stars(800*600,0),rings(800*600,0);
    fill(stars,0,0,800,100,0x7bef);
    fill(rings,0,400,800,100,0x7bef);
    plates.add("stars",stars,{});
    plates.add("rings",rings,{});
    check(plates.match(stars)==0&&plates.match(rings)==1,"each picture matches itself");
    check(plates.match(std::vector<uint16_t>(800*600,0))<0,"black sky matches nothing");
    auto covered=stars;
    fill(covered,100,0,500,600,0x0001);
    check(plates.match(covered)==0,"picture behind a dialog");
    std::vector<uint32_t> layer;
    plates.cut(covered,0,{{100,0,500,600}},layer);
    check(!layer[0]&&!layer[700]&&layer[100]==0xff000008u,"picture pixels are holes");
    // Black inside the dialog stays opaque where the picture is black too.
    check(layer[300*800+300]==0xff000008u&&layer[300*800+50]==0,"dialog keeps its pixels");

    // Private device and crew art replaces a bitmap only when it lines up.
    const auto folder=std::filesystem::temp_directory_path()/
                      ("retroprism-hud-"+std::to_string(getpid()));
    std::filesystem::create_directories(folder);
    auto save=[&](const char *name,int width,int height){
        std::vector<uint32_t> data(width*height,0x80ff8040u);
        png_image image{};
        image.version=PNG_IMAGE_VERSION;
        image.width=width;image.height=height;image.format=PNG_FORMAT_BGRA;
        check(png_image_write_to_file(&image,(folder/name).c_str(),0,data.data(),0,nullptr),
              "write test art");
    };
    catalog::Image original{4,3,std::vector<uint32_t>(12)};
    original.pixels[1*4+1]=original.pixels[1*4+2]=0xffffffffu;
    save("fits.png",8,6);
    save("skewed.png",8,8);
    auto replacement=hud::remaster(folder,"fits",original);
    check(replacement.w==8&&replacement.h==6&&replacement.pixels[0]==0x80804020u,"premultiplied private art");
    check(hud::remaster(folder,"skewed",original).pixels.empty(),"mismatched art ignored");
    check(hud::remaster(folder,"missing",original).pixels.empty(),"missing art");
    check(hud::remaster({},"fits",original).pixels.empty(),"no art folder");
    auto small=hud::thumbnail(original,original),large=hud::thumbnail(original,replacement);
    check(small.w==2&&small.h==2&&large.w==4&&large.h==4,"thumbnail follows the original box");
    check(small.pixels[0]&&large.pixels[0]&&!small.pixels[3]&&!large.pixels[10]&&
          large.pixels[0]==large.pixels[1],"same placement at twice the size");
    std::filesystem::remove_all(folder);
    // A ship thumbnail takes its placement from the small original. A faint
    // frame around it does not count.
    catalog::Image shape{8,8,std::vector<uint32_t>(64)};
    for(int i=0;i<8;++i)for(int at:{i,56+i,i*8,i*8+7})shape.pixels[at]=0xff080808u;
    for(int y=2;y<4;++y)for(int x=4;x<6;++x)shape.pixels[y*8+x]=0xffffffffu;
    catalog::Image whole{4,4,std::vector<uint32_t>(16)},bigger{8,8,std::vector<uint32_t>(64)};
    whole.pixels[0]=0xffffffffu;
    for(int at:{0,1,8,9})bigger.pixels[at]=0xffffffffu;
    auto placed=hud::fitted(shape,whole,bigger);
    check(placed.w==32&&placed.h==32&&placed.pixels[12*32+20]>>24==255&&
          !placed.pixels[0]&&!placed.pixels[4*32+4]&&!placed.pixels[24*32+8],
          "ship placed in the thumbnail box");
    // A captain thumbnail shows a close crop of the photograph. The whole
    // picture squeezed into it would leave the old, larger head around it.
    catalog::Image sitter{200,230,std::vector<uint32_t>(200*230,0xff202020u)};
    for(int y=60;y<120;++y)for(int x=60;x<140;++x)sitter.pixels[y*200+x]=0xffe0e0e0u;
    const auto close=hud::framed(sitter,{20,20,70,80},35,40,2);
    auto lit=[&](int x,int y){return (close.pixels[(y*2+1)*70+x*2+1]&255)>0x80;};
    check(close.w==70&&close.h==80&&!lit(3,10)&&lit(7,7)&&lit(23,18)&&!lit(27,10)&&!lit(15,22),
          "captain framed like the thumbnail");
    for(auto list:{hud::captains::thumbnails,hud::captains::combat})for(int i=0;i<60;++i)
        check(list[i][0]>-1&&list[i][1]>-1&&list[i][0]+list[i][2]<101&&
              list[i][1]+list[i][3]<116,"captain crop inside the photograph");
    // Captain photographs keep their flat tones, apart from a faint film grain,
    // and their empty backdrop. Palette speckles fade while a real outline
    // keeps its position and contrast.
    catalog::Image photo{24,24,std::vector<uint32_t>(24*24)};
    for(int y=0;y<24;++y)for(int x=6;x<24;++x)
        photo.pixels[y*24+x]=x<15?0xff406080u:0xffa0b0c0u;
    photo.pixels[12*24+10]=0xff446484u;
    const auto portrait=hud::portrait::enlarge(photo);
    auto shown=[&](int x,int y){return portrait.pixels[(y*3+1)*portrait.w+x*3+1];};
    check(portrait.w==72&&portrait.h==72,"portrait size");
    auto flat=[&](int x,int y,unsigned tone){
        // Average a few source pixels, or the grain hides a shifted tone.
        for(int k=0;k<24;k+=8){
            float mean=0;
            for(int v=0;v<9;++v)for(int u=0;u<9;++u)
                mean+=((portrait.pixels[(y*3+v)*portrait.w+x*3+u]>>k)&255)/81.f;
            if(std::abs(mean-float((tone>>k)&255))>2)return false;
        }
        return true;
    };
    check(!shown(1,12)&&flat(9,3,0x406080u)&&flat(19,3,0xa0b0c0u),"flat portrait areas");
    check((shown(10,12)&255)<0x82,"palette speckle softened");
    check((shown(14,4)&255)<0x88&&(shown(15,4)&255)>0xb8,"portrait outline kept");
    for(auto c:portrait.pixels){
        const unsigned alpha=c>>24;
        check((c&255)<=0xd0&&((c>>8)&255)<=0xc0&&((c>>16)&255)<=0xb0&&(c&255)<=alpha,
              "portrait stays in range");
    }
    // The development panel only takes input while open, apart from F4.
    dw::DevPanel panel;
    Input jump{};
    auto key=[&](SDL_Keycode code,Uint32 type=SDL_KEYDOWN){
        SDL_Event e{};
        e.type=type;
        e.key.keysym.sym=code;
        e.key.keysym.scancode=SDL_GetScancodeFromKey(code);
        return panel.handle(nullptr,e,jump);
    };
    check(!key(SDLK_RETURN)&&!key(SDLK_UP)&&!panel.open(),"closed panel passes keys");
    panel.current(1,3);
    check(key(SDLK_F4)&&key(SDLK_F4,SDL_KEYUP)&&panel.open(),"F4 opens the panel");
    check(key(SDLK_DOWN)&&!jump.type&&key(SDLK_RETURN)&&!panel.open(),"choose a mission");
    check(jump.type==DevJump&&jump.key==1&&jump.x==4,"jump from the current mission");
    check(key(SDLK_RETURN,SDL_KEYUP)&&!key(SDLK_RETURN,SDL_KEYUP),"release follows its press");
    key(SDLK_F4);
    check(!key(SDLK_F12)&&key(SDLK_ESCAPE)&&!panel.open(),"quit passes, Escape closes");
}
