#pragma once
#include "catalog.hpp"
#include <string_view>

namespace hud {struct PointerMask;}
namespace hud::chart {
inline constexpr int plate=710;
bool matches(const std::vector<uint16_t> &source,const std::vector<uint16_t> &frame,
             const PointerMask &pointer);
catalog::Image decorations();
catalog::Image background(const std::vector<uint16_t> &source);
struct Control {int x,y,width;const char *text;};
inline constexpr Control controls[]={
    {329,54,167,"FEDERATION ALLIANCE MISSIONS"},
    {336,100,154,"DOMINION ALLIANCE MISSIONS"},
    {196,146,79,"PLAY TUTORIAL"},
    {517,146,90,"CUSTOM MISSION"},
    {84,564,51,"PREVIOUS"}
};
catalog::Image button(const catalog::Bytes &strike,const Control &run,std::vector<uint16_t> &mask);
catalog::Image legend(const std::vector<uint16_t> &source,int w,int h,std::string_view text,
                      unsigned index,const std::vector<uint16_t> &peer={});
}
