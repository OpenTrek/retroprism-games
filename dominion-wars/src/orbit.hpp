#pragma once
#include "planet-filter.hpp"
#include <cstdio>
#include <unistd.h>

namespace orbit {
constexpr const char *keys[]={"surface","scattering","weather","terrain-shadow","cloud-shadow",
                              "bounce","eclipse","agx","compute-layer","tessellation"};
constexpr unsigned available(int version){return version>=46?1023u:255u;}
struct Settings {
    unsigned mask=0;
    int angle=145;
    bool operator==(Settings b)const{return mask==b.mask&&angle==b.angle;}
};
struct Profile {
    int group;
    const char *path;
    Settings saved{},preview{};
    bool original=false;
    Profile(int id,const char *name):group(id),path(name){
        std::ifstream input(path);
        std::string key;
        int value;
        while(input>>key>>value){
            if(key=="original")original=value==1;
            if(key=="angle"&&value>=0&&value<360)saved.angle=value;
            for(unsigned i=0;i<std::size(keys);++i)
                if(key==keys[i]&&value==1)saved.mask|=1u<<i;
        }
        preview=saved;
    }
    bool apply(bool reset,int version){
        Settings next=reset?Settings{}:preview;
        // Keep choices made on a newer GPU when editing on a 3.3 machine.
        unsigned allowed=available(version);
        next.mask=(next.mask&allowed)|(saved.mask&~allowed);
        if(!writeConfig(next,false))return false;
        saved=preview=next;
        return true;
    }
    // Bypass enhancements without committing pending edits or losing saved ones.
    bool setOriginal(bool enabled){return writeConfig(saved,enabled);}
  private:
    bool writeConfig(Settings next,bool bypass){
        std::string data="angle "+std::to_string(next.angle)+"\noriginal "+(bypass?"1\n":"0\n");
        for(unsigned i=0;i<std::size(keys);++i)
            data+=std::string(keys[i])+((next.mask&(1u<<i))?" 1\n":" 0\n");
        char temp[]="orbit.XXXXXX";
        int fd=mkstemp(temp);
        if(fd<0)return false;
        bool wrote=write(fd,data.data(),data.size())==ssize_t(data.size());
        if(close(fd)||!wrote||std::rename(temp,path)){unlink(temp);return false;}
        original=bypass;
        return true;
    }
};
struct Profiles {
    Profile moon{106,"orbit-badland-moon.conf"},earth{102,"orbit-earth.conf"};
    Profile *find(int group){return group==106?&moon:group==102?&earth:nullptr;}
    bool original(int group)const{
        return ((group==106||group==126)&&moon.original)||(group==102&&earth.original);
    }
    bool active(int version)const{return (moon.preview.mask|earth.preview.mask)&available(version);}
    Settings current(int group,int version){
        auto p=find(group);
        Settings s=p?p->preview:Settings{};
        s.mask&=available(version);
        return s;
    }
};
}
