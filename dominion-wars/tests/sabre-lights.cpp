#include "sabre-lights.hpp"
#include <filesystem>
#include <stdexcept>
static void check(bool ok){
    if(!ok)throw std::runtime_error("Sabre lighting profile regression");
}
int main(){
    namespace fs=std::filesystem;
    auto original=fs::current_path();
    char dir[]="/tmp/retroprism-sabre-XXXXXX";
    check(mkdtemp(dir)!=nullptr);
    fs::current_path(dir);
    sabre::Profile p;
    check(!p.preview.mask&&!fs::exists(sabre::file));
    p.preview.adjust(0,20);
    p.preview.adjust(1,-200);
    p.preview.adjust(2,500);
    p.preview.mask^=2;
    p.preview.adjust(3,-30);
    check(!sabre::Profile{}.preview.mask);
    check(p.apply(false));
    sabre::Profile reopened;
    check(reopened.saved==p.preview&&reopened.saved.mask==13);
    auto levels=reopened.saved.levels();
    check(levels[0]>1.19f&&levels[1]==0&&levels[2]==2&&levels[3]>.69f);
    check(reopened.saved.percent[1]==10);
    check(reopened.apply(true)&&sabre::Profile{}.saved==sabre::Settings{});
    std::ofstream(sabre::file)<<"unknown 1 50\nwarp 1 400\nbussard -1 100\nwindows 1 50\n";
    sabre::Profile malformed;
    check(malformed.saved.mask==4&&malformed.saved.levels()[2]==.5f);
    check(!fs::exists("material-sabre.conf"));
    sabre::Profile other("freighter");
    other.preview.mask=15;
    check(other.apply(false)&&sabre::Profile("freighter").saved.mask==15);
    check(sabre::Profile("hideki").saved.mask==0&&sabre::Profile{}.saved.mask==malformed.saved.mask);
    fs::remove(other.path);
    fs::remove(sabre::file);
    fs::current_path(original);
    fs::remove(dir);
}
