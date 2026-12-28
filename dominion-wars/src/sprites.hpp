#pragma once
#include "catalog.hpp"
#include "visual/gl.hpp"
#include "visual/mods.hpp"
#include <string_view>
#include <unordered_map>

// Combat sprites from groups 144 to 159 of the local archive, by the hash of
// their original pixels. The archive names tell the treatment each one needs.
namespace sprites {
using Kind=retro::gl::SpriteKind;
inline Kind classify(std::string_view name){
    auto has=[&](std::string_view part){return name.find(part)!=name.npos;};
    if(has("gh_"))return Kind::None; // sensor contacts and faction badges
    if(has("shockwave"))return Kind::Shockwave;
    if(has("impact")||has("xta_null"))return Kind::Explosion;
    if(has("xta_plasma")||has("sysburst"))return Kind::Plasma;
    if(has("electric")||has("klingontorp"))return Kind::Discharge;
    // Muzzle flashes repeat the name of the beam that they belong to.
    if(has("flash")||has("torp")||has("hotspot")||has("breen")||has("card")||has("cannon")||
       has("canon")||has("ferengidisable"))return Kind::Glow;
    if(has("beam")||has("phaso")||has("phasa")||has("phasb")||has("disruptor"))return Kind::Beam;
    return Kind::None;
}
using Table=std::unordered_map<std::string,Kind>;
inline Table load(const catalog::Archive &archive){
    Table table;
    for(int group=144;group<=159;++group)for(int i=0;i<archive.count(group);++i){
        if(archive.type(group,i)!=28)continue;
        auto kind=classify(archive.resource(group,i,28).name(24));
        // Group 144 also holds platform panels, whose names say nothing here.
        if(kind==Kind::None||(group<146&&kind!=Kind::Shockwave))continue;
        auto image=archive.sprite(group,i);
        table.emplace(retro::Mods::keyOf(image.pixels,image.w,image.h),kind);
    }
    return table;
}
}
