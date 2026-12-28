#include "orbit.hpp"
#include <filesystem>
#include <stdexcept>

static void check(bool ok){
    if(!ok)throw std::runtime_error("Planet profile regression");
}
int main(){
    namespace fs=std::filesystem;
    auto original=fs::current_path();
    char dir[]="/tmp/retroprism-orbit-XXXXXX";
    check(mkdtemp(dir)!=nullptr);
    fs::current_path(dir);
    orbit::Profiles first;
    check(!first.active(46)&&!first.find(103)&&!first.find(126));
    first.moon.preview={1023,130};
    first.earth.preview={5,40};
    check(first.moon.apply(false,46)&&first.earth.apply(false,46));
    first.moon.preview={1,0};
    check(first.moon.setOriginal(true));
    orbit::Profiles bypass;
    check(bypass.original(106)&&bypass.original(126)&&!bypass.original(102));
    check(bypass.moon.saved==orbit::Settings{1023,130});
    check(bypass.moon.setOriginal(false));
    orbit::Profiles legacy;
    check(!legacy.original(106));
    check(legacy.current(106,33)==orbit::Settings{255,130});
    check(legacy.current(102,33)==orbit::Settings{5,40});
    legacy.moon.preview.mask=3;
    check(legacy.moon.apply(false,33));
    orbit::Profiles modern;
    check(modern.current(106,46)==orbit::Settings{771,130});
    check(modern.moon.apply(true,46));
    orbit::Profiles reset;
    check(reset.current(106,46)==orbit::Settings{});
    check(reset.current(102,46)==first.earth.saved);
    check(!fs::exists(planet::file));
    std::ofstream(reset.moon.path)<<"unknown 1\nangle -1\ntessellation 1\nweather 9\n";
    orbit::Profiles invalid;
    check(invalid.current(106,46)==orbit::Settings{512,145});
    check(!invalid.current(106,33).mask);
    fs::remove(reset.moon.path);
    fs::remove(reset.earth.path);
    fs::current_path(original);
    fs::remove(dir);
}
