#pragma once
#include "visual/gl.hpp"
#include <fstream>
#include <string>
#include <string_view>

namespace planet {
constexpr unsigned modes[]={0,retro::gl::Linear,retro::gl::Mipmapped,retro::gl::Cubic};
constexpr const char *names[]={"original","bilinear","trilinear","bicubic"};
constexpr const char *file="planet-filter.conf";
inline int load(){
    std::string value;
    std::ifstream(file)>>value;
    for(int i=0;i<4;i++)if(value==names[i])return i;
    return -1; // Use the regular F1 settings.
}
// Original RGBA8 keys from the USA 1.01 catalog, before texture mods.
inline bool matches(const std::string &key){
    static constexpr std::string_view keys[]={
        "256x256-d3dea8d142aee72d9a0e6ab9b736dfc26a3e42da43a4f69ae59761712cd06abf", // 106
        "256x256-0ef571aac77dd532eb085429114c4f36afd5aa007244cbd00c8efd4bfc055511", // 102
        "256x256-943c3dc14306468f7c332b8337b72cd44a501877bf817e4fb2f3a3bd375280e8", // 103
        "256x256-b26865a7f9595dfaa912cbac9e3983f9c66e5d339e326c66a6efdfe3bee483c4", // 104
        "256x256-9eac954c3f18f88bac4dbc9574e7f531ccc6ccddd806b2e573ed6356889417ab", // 105
        "256x256-c4b9fd6a72d41f12cafc1e082ae12fc4c6e2a6f80d484b6906c32f82edfde564", // 134
        "256x256-70b3d2c4b6f5298cf2d1307f0f06cf4f4a0cb0dde522151bd374b60e7831b33b", // 133
        "256x256-7b8dab2280adfa995cb7de8445656a9b8c64c0900e95f60474ff3f066a5a5134", // 114
        "256x256-26047115483e1edbbd10988e8a0c532b48fd2be538557bfdce807990e54850fa", // 111
        "256x256-9fd64d41c02774c8fd0e5e9843bcfe7b113a5659697f60febd86251dd3c0d15e", // 112
        "256x256-7553d2f5e6ffaa46f1b3d0ceb7348a1acadb7c8f06252c9e24f2d995a6a1684d", // 113
        "256x256-b8f2b955de8ea9c5af91eaa6f7f3fa4b269961b27768600228d3e620970e4979", // 127
        "256x256-649d594bdbedd6089078247bd998a622942167c348149ddd4be329b2b773eb48", // 129
        "256x256-fd773cc819060a158abc656654a93f1bd8aa1c1e2b860a505b47a682d8277df3", // 130
        "256x256-da96f57947dcbf4e6b418f6957757d18cb41d6dc200f46cb059bc51bdb7b0f26", // 126
    };
    for(auto k:keys)if(k==key)return true;
    return false;
}
}
