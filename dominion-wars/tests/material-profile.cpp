#include "material.hpp"
#include "catalog.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <cstdlib>

static void check(bool ok){
    if(!ok)throw std::runtime_error("Material resolution profile regression");
}

int main(){
    for(auto world:catalog::worlds){
        int slot=hd::slotForGroup(world.group);
        check(slot>=0&&!hd::ship(slot)&&hd::sheets(slot)==(hd::wreck(slot)?2:1));
        if(hd::wreck(slot)){
            // It must not reach the globe replacement.
            check(!planet::group(hd::keys[slot])&&!planet::group(hd::keys[slot+1]));
            continue;
        }
        check(hd::match(hd::keys[slot])==slot&&planet::group(hd::keys[slot])==world.group);
    }
    check(hd::match(planet::keyForGroup(126))==-1);
    for(auto ship:catalog::ships){
        int first=hd::slotForGroup(ship.group);
        check(hd::ship(first)&&hd::primary(first)==first);
        for(int n=0;n<hd::sheets(first);++n){
            check(hd::primary(first+n)==first&&hd::match(hd::keys[first+n])==first+n);
        }
    }
    check(hd::sheets(hd::Galaxy)==3&&hd::sheets(hd::Galor)==4);
    check(hd::slotForGroup(63)==hd::Galor&&hd::groups[hd::Galor]==39);
    // Release only idle packs, the oldest first, and never the preloaded ones.
    {
        std::vector<hd::Pack> packs(hd::Count);
        const unsigned now=100000;
        for(int i=0;i<=hd::Library::limit;++i){
            auto &p=packs[hd::Achilles+i];
            p.size=1;p.used=now;
        }
        packs[hd::Earth].size=1;
        auto oldest=[&](int keep){return hd::Library::oldest(packs.data(),hd::Count,keep,now);};
        check(oldest(-1)==-1);
        packs[hd::Galaxy].used=now-hd::Library::idle-1;
        packs[hd::DS9].used=now-hd::Library::idle-2;
        check(oldest(-1)==hd::DS9&&oldest(hd::DS9)==hd::Galaxy);
        packs[hd::Earth].size=packs[hd::Achilles].size=0;
        check(oldest(-1)==-1);
        for(auto &p:packs)p.size=0;
    }
    namespace fs=std::filesystem;
    char dir[]="/tmp/retroprism-material-XXXXXX";
    auto cwd=fs::current_path();
    check(mkdtemp(dir)!=nullptr);
    fs::current_path(dir);
    std::ofstream("material-sabre.conf")<<"color4k 1\nnormal 1\n";
    hd::Library initial;
    check(initial.pack[hd::Sabre].mask==(hd::fourK|3u));
    check(initial.pack[hd::Defiant].save(hd::Defiant,hd::scaled|hd::all));
    hd::Library reopened;
    for(int slot:{hd::Defiant,hd::DefiantA}){
        auto &pack=reopened.pack[slot];
        check(pack.saved==(hd::scaled|hd::all)&&pack.colorSize()==2048);
    }
    check(reopened.pack[hd::Sabre].colorSize()==4096);
    check(reopened.pack[hd::Defiant].save(hd::Defiant,hd::fourK|hd::all));
    hd::Library full;
    check(full.pack[hd::DefiantA].mask==(hd::fourK|hd::all));
    check(full.pack[hd::Defiant].save(hd::Defiant,0));
    check(!hd::Library{}.pack[hd::DefiantA].mask);
    check(setenv("DW_MATERIALS_4K",dir,1)==0);
    auto addSheet=[](int slot){
        fs::create_directory(hd::names[slot]);
        std::ofstream(fs::path(hd::names[slot])/"diffuse-2k.png")<<"selection fixture";
    };
    addSheet(hd::Sabre);
    addSheet(hd::Defiant);
    addSheet(hd::DefiantA);
    addSheet(hd::Hideki);
    addSheet(hd::Moon);
    addSheet(hd::Luna);
    addSheet(hd::Bajor);
    std::ofstream("material-bajor.conf")<<"color4k 1\nnormal 1\n";
    std::ofstream("material-badland-moon.conf")<<"diffuse 1\n";
    hd::Library game(1920,1080);
    check(game.pack[hd::Sabre].mask==(hd::scaled|3u));
    check(game.pack[hd::Moon].mask==1);
    check(game.pack[hd::Luna].mask==(hd::scaled|1u));
    check(game.pack[hd::Bajor].mask==(hd::scaled|3u));
    check(!game.pack[hd::Defiant].mask&&!game.pack[hd::DefiantA].mask);
    check(!game.pack[hd::Hideki].mask&&!game.pack[hd::HidekiPanels].mask);
    addSheet(hd::HidekiPanels);
    hd::Library complete(1920,1080);
    for(int slot:{hd::Hideki,hd::HidekiPanels})
        check(complete.pack[slot].mask==(hd::scaled|1u));
    check(!fs::exists("material-hideki.conf"));
    hd::Library large(3840,2160);
    check(large.pack[hd::Sabre].mask==(hd::fourK|3u)&&!large.pack[hd::Hideki].mask);
    check(large.pack[hd::Bajor].mask==(hd::fourK|3u)&&!large.pack[hd::Luna].mask);
    fs::remove("material-bajor.conf");
    for(int slot:{hd::Luna,hd::Bajor,hd::Sabre,hd::Defiant,hd::DefiantA,hd::Hideki,hd::HidekiPanels,hd::Moon}){
        fs::remove(fs::path(hd::names[slot])/"diffuse-2k.png");
        fs::remove(hd::names[slot]);
    }
    fs::remove("material-badland-moon.conf");
    fs::remove("material-sabre.conf");
    fs::remove("material-defiant.conf");
    fs::current_path(cwd);
    fs::remove(dir);
}
