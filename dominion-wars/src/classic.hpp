#pragma once
#include "catalog.hpp"

namespace hud::classic {
// Input and output use native Cairo ARGB. The padded extent is part of
// the UV mapping, even for controls with only a few visible pixels.
catalog::Image rebuild(const catalog::Image &source,int group,int index);
}
