#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace hd {
// Source texels, before mip filtering. Narrow windows have local contrast,
// unlike white hull paint. Keep each UV island on its own atlas.
using Lamps=std::array<unsigned char,3>;
inline Lamps emitters(int group,int sheet,int x,int y,const uint32_t *pixels,int size=256){
    auto pixel=pixels[y*size+x];
    int r=pixel&255,g=(pixel>>8)&255,b=(pixel>>16)&255;
    auto luma=[](uint32_t c){return int((c&255)+2*((c>>8)&255)+((c>>16)&255))/4;};
    auto power=[](int k){return static_cast<unsigned char>(std::clamp(k,0,255));};
    // Require a narrow peak on both sides of a light. Do not wrap the
    // detector across unrelated UV islands at the edges of the sheet.
    int peak=0,point=0;
    if(x>=2&&x<size-2&&y>=2&&y<size-2){
        auto p=pixels+size*y+x;
        int across=luma(pixel)-std::max(luma(p[-2]),luma(p[2]));
        int along=luma(pixel)-std::max(luma(p[-2*size]),luma(p[2*size]));
        peak=std::max(across,along);
        point=std::min(across,along);
    }
    Lamps light{};
    auto window=[&](int threshold){
        return power(std::min({(luma(pixel)-threshold)*3,(peak-45)*3,(point-14)*5}));
    };
    if(group==32||group==34){
        bool row=group==32?(x>148&&x<206&&y>163&&y<174):
            (x<166&&y>2&&y<23)||(((x>19&&x<65)||(x>105&&x<153))&&y>41&&y<133);
        if(!sheet&&row)light[2]=power(std::min((g-154)*3,(peak-32)*3));
    }
    if(group==32){
        if(sheet&&y>156&&y<216&&x>124&&x<186)light[1]=power((b-r-26)*3);
        if(sheet&&x<68&&y>218)light[1]=power((b-r-34)*3);
        // Amber slits in the forward intake. The red centerline is paint.
        if(sheet&&y>174&&y<201&&x>61&&x<107)light[0]=power((r-b-26)*4);
    }else if(group==34){
        if(!sheet&&x>185&&x<226&&y<23)light[0]=power((r-g-29)*3);
        if(!sheet&&x>194&&x<225&&y>=24&&y<198)light[1]=power((b-r-14)*4);
        if(!sheet&&x>75&&x<98&&y>40&&y<68)light[1]=power((b-g-22)*4);
    }else if(group==31){
        // Achilles has white hull paint and red registration lines.
        light={};
        if(sheet&&x>=80&&x<100&&y>118)light[0]=power((r-g-47)*3);
        if(!sheet&&x>110&&x<205)light[1]=power((b-r-28)*4);
        if(!sheet&&x<60&&y>195)light[2]=power((g-b-55)*3);
    }else if(group==36){
        // Galaxy: portholes along the concentric rows on the saucer.
        // The large aztec panels on the underside are reflective paint.
        if(!sheet){
            int dx=x-103,dy=y-104,r2=dx*dx+dy*dy;
            if(r2>69*69&&r2<100*100)light[2]=window(200);
            if(x>31&&x<68&&y>=217&&y<=222)light[0]=power((r-g-60)*3);
        }else if(sheet==1){
            if(x<35&&y>=76&&y<101)light[0]=power((r-g-53)*3);
            if(x>=53&&y>=72&&y<103)light[1]=power((b-r-35)*4);
            if(x<126&&y<39)light[1]=power((b-r-50)*3);
        }else if(sheet==2)light[0]=power((r-g-70)*2);
    }else if(group==38){
        if(!sheet&&((x<133&&y>=75&&y<175)||(x<47&&y<45)))light[2]=window(188);
        if(sheet&&x>210&&y<52)light[0]=power((r-b-75)*3);
        if(sheet&&y>=178&&y<=206&&x<127)light[2]=window(192);
    }else if(group==39){
        if((!sheet&&y<50)||(sheet==1&&y>=80))light[2]=window(180);
        if(sheet==2&&x<48&&y<34)light[1]=power((g-90)*3);
        if(sheet==3)light[0]=power((r-g-55)*2);
    }else if(group==41){
        // The B'rel's red wing feathers are paint.
        if(x>231&&y<45)light[0]=power((r-b-65)*3);
    }else if(group==43||group==52){
        light[0]=power(std::min((r-145)*4,(r-g-75)*3));
        if(group==52&&x>=118&&x<148&&y>=135&&y<211)light[2]=window(174);
    }else if(group==44||group==45||group==49){
        // Keep pale violet plating out of the drive mask.
        bool grille=group==44 ? (x<66&&y>=125&&y<207)||(x>=108&&x<182&&y<176)||(x>=235&&y>=98&&y<165)
                  : group==45 ? (x<21&&y<158)||(x>=25&&x<116&&y>=158&&y<233)
                              : (x<114&&y<144)||(x>=176&&y>=132&&y<176);
        if(grille)light[1]=power(std::min({(b-183)*4,(b-g-12)*6,(r-g+4)*6}));
    }else if(group==40){
        if(x>207&&x<235&&y>230)light[0]=power((r-172)*3);
        if(!sheet&&x>69&&x<165&&y>48&&y<80)light[1]=power((r-127)*2);
        if(!sheet&&x>218&&y>151&&y<207)light[2]=power((g-150)*3);
    }else if(group==48){
        if(x>104&&x<134&&y<24)light[0]=power((r-g-36)*3);
        if(x>=187&&x<205&&y>=182&&y<213)light[1]=power((b-r-37)*3);
        if(y>125&&x<182)light[2]=window(195);
    }else if(group==64){
        if((x<24&&y>96&&y<125)||(x>234&&y>230))light[0]=power((r-g-24)*3);
        if(x>186&&y>106&&y<130)light[1]=power((b-r-12)*4);
        if(y>243&&x>126&&x<174)light[1]=power((b-r-29)*3);
        if(x<20&&y>154&&y<216)light[2]=window(190);
        if(x>=44&&x<86&&y>=236&&y<244)light[2]=power((b-r-45)*3);
    }
    else if(group==29||group==74){
        light[1]=power(std::min({(b-183)*4,(b-g-12)*6,(r-g+4)*6}));
    }else if(!sheet&&(group==46||group==47||group==50||group==51||group==54||group==67||group==68)){
        // Saturated yellow panels. Tan plating keeps more blue.
        light[2]=power(std::min((r-190)*4,(r-b-95)*3));
        if(group==51)light[0]=power(std::min((r-150)*4,(r-g-90)*3));
        if(!light[0]&&!light[2]&&(group==46||group==47||group==50))light[2]=window(185);
    }else if(group==46&&sheet){
        // Orange reactor ports in the upper left corner.
        if(x<30&&y<74)light[2]=power(std::min((r-190)*4,(r-b-95)*3));
    }else if(group==65&&!sheet){
        light[0]=power(std::min((r-150)*4,(r-g-90)*3));
    }else if(group==72){
        // The outer red lines are paint. The hub and the ports are lamps.
        if((x>112&&x<132&&y>54&&y<74)||(x>184&&y>204&&y<224))
            light[0]=power(std::min((r-150)*4,(r-g-90)*3));
    }
    if(light[0]||light[1])light[2]=0;
    return light;
}
}
