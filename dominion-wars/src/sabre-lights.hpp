#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <unistd.h>

namespace sabre {
constexpr const char *keys[]={"bussard","warp","windows","bloom"};
constexpr const char *labels[]={"Colectores Bussard","Rejillas warp","Ventanas","Bloom selectivo"};
constexpr const char *file="lighting-sabre.conf";
constexpr unsigned all=15;
struct Settings {
    unsigned mask=0;
    std::array<int,4> percent{100,100,100,100};
    bool operator==(const Settings &other)const{return mask==other.mask&&percent==other.percent;}
    std::array<float,4> levels()const{
        std::array<float,4> value{};
        for(unsigned i=0;i<value.size();i++)if(mask&(1u<<i))value[i]=percent[i]*.01f;
        return value;
    }
    void adjust(int row,int delta){
        percent[row]=std::clamp(percent[row]+delta,10,200);
        mask|=1u<<row;
    }
};
struct Profile {
    Settings saved{},preview{};
    std::string path;
    Profile(std::string name="sabre"):path("lighting-"+name+".conf"){
        std::ifstream in(path);
        std::string key;
        int enabled,strength;
        while(in>>key>>enabled>>strength){
            if((enabled!=0&&enabled!=1)||strength<10||strength>200)continue;
            for(unsigned i=0;i<std::size(keys);i++)if(key==keys[i]){
                saved.percent[i]=strength;
                if(enabled)saved.mask|=1u<<i;
                else saved.mask&=~(1u<<i);
            }
        }
        preview=saved;
    }
    bool apply(bool reset){
        auto next=reset?Settings{}:preview;
        std::string data;
        for(unsigned i=0;i<std::size(keys);i++)
            data+=std::string(keys[i])+((next.mask&(1u<<i))?" 1 ":" 0 ")+std::to_string(next.percent[i])+"\n";
        char temp[]="lighting.XXXXXX";
        int fd=mkstemp(temp);
        if(fd<0)return false;
        bool wrote=write(fd,data.data(),data.size())==ssize_t(data.size());
        if(close(fd)||!wrote||std::rename(temp,path.c_str())){unlink(temp);return false;}
        saved=preview=next;
        return true;
    }
};
}
