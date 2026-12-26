#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace hd {
// Source texels, before mip filtering. Narrow windows have local contrast,
// unlike white hull paint. Keep each UV island on its own atlas.
using Lamps=std::array<unsigned char,3>;
inline Lamps emitters(int group,int sheet,int x,int y,const uint32_t *pixels){
    auto pixel=pixels[y*256+x];
    int r=pixel&255,g=(pixel>>8)&255,b=(pixel>>16)&255;
    auto luma=[](uint32_t c){return int((c&255)+2*((c>>8)&255)+((c>>16)&255))/4;};
    int edge=0;
    for(int d:{-2,2}){
        edge=std::max(edge,luma(pixel)-luma(pixels[256*y+((x+d)&255)]));
        edge=std::max(edge,luma(pixel)-luma(pixels[256*((y+d)&255)+x]));
    }
    auto power=[](int k){return static_cast<unsigned char>(std::clamp(k,0,255));};
    Lamps light{0,0,power(std::min((luma(pixel)-181)*4,(edge-40)*4))};
    // A bright stripe needs dark neighbours on both sides. A single
    // contrast edge also picks up registry lettering and large white panels.
    if(group==32||group==34){
        light={};
        int peak=0;
        if(x>=2&&x<254&&y>=2&&y<254){
            auto p=pixels+256*y+x;
            for(int d:{2,512})peak=std::max(peak,luma(pixel)-std::max(luma(p[-d]),luma(p[d])));
        }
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
    }else if(group==40){
        light={};
        if(x>207&&x<235&&y>230)light[0]=power((r-172)*3);
        if(x>69&&x<165&&y>48&&y<80)light[1]=power((r-127)*2);
        if(x>218&&y>151&&y<207)light[2]=power((g-120)*3);
    }else if(group==64){
        if((x<24&&y>96&&y<125)||(x>234&&y>230))light[0]=power((r-g-24)*3);
        if(x>186&&y>106&&y<130)light[1]=power((b-r-12)*4);
        if(y>243&&x>126&&x<174)light[1]=power((b-r-29)*3);
        if(x<20&&y>154&&y<216)light[2]=power((g-140)*3);
    }
    if(light[0]||light[1])light[2]=0;
    return light;
}
}
