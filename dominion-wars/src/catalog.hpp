#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace catalog {
struct Item {int group,index;const char *label;};
// BOLT ships use two local frames. The station shares the Y-up frame.
constexpr bool forwardZ(int group){
    return group==31||group==32||group==34||group==36||group==38||group==39||group==43||group==44||group==45||group==49||group==64||
        group==30||group==46||group==47||(group>=50&&group<=74&&group!=52&&group!=55);
}
constexpr bool forwardNegativeY(int group){
    return group==40||group==41||group==48||group==52;
}
constexpr Item worlds[]={
    {106,3,"Badland Moon"},{102,3,"Tierra"},{103,3,"Luna"},{104,3,"Marte"},
    {105,3,"Bajor"},{134,3,"Cardassia"},{133,3,"AR-588"},{114,3,"Storm Planet"},
    {111,3,"Gas Planet A"},{112,3,"Gas Planet B"},{113,3,"Gas Planet C"},
    {127,3,"Brown Planet"},{129,3,"Green Planet"},{130,3,"Purple Planet"},
    {108,6,"Debris Planet"}
};
constexpr Item ships[]={
    {55,15,"Sabre"},{32,39,"Defiant"},{34,27,"Akira"},{31,27,"Achilles"},
    {36,30,"Galaxy"},{38,27,"Deep Space Nine"},{39,27,"Galor"},
    {41,15,"B’rel"},{43,12,"Vor’cha"},{52,15,"Negh’Var"},
    {44,15,"Jem’Hadar Warship"},{45,18,"Jem’Hadar Fighter"},{49,15,"Jem’Hadar Strike"},
    {40,12,"Hideki"},{64,12,"Carguero"},{48,15,"Steamrunner"},
    {29,27,"Super Carrier"}, {46,27,"Hutet"}, {47,15,"Tonga"},
    {50,12,"K’t’inga"}, {51,18,"K’Vort’cha"}, {53,15,"D’deridex"},
    {54,15,"Norin"}, {56,12,"Raider"}, {57,18,"Marauder"},
    {58,12,"Carguero cardas."}, {59,12,"Breen"}, {60,12,"Carguero klingon"},
    {61,15,"Asalto bajorano"}, {62,18,"Oberth"}, {63,27,"Keldon"},
    {74,21,"Super Cruiser"}, {28,12,"Platf. asteroide"}, {30,18,"Planta ketracel"},
    {65,27,"Base estelar"}, {66,9,"Dique Flota"}, {67,9,"Dique klingon"},
    {68,16,"Sensores cardas."}, {69,12,"Sensores Dom."}, {70,9,"Sensores"},
    {71,10,"Platf. de armas"}, {72,9,"Platf. federada"}, {73,12,"Platf. klingon"}
};
struct Vertex {float x,y,z,nx,ny,nz,u,v;};
inline float texel(float x){return std::isfinite(x)?x:0.f;}
struct Image {int w,h;std::vector<uint32_t> pixels;};
using Damage=std::array<unsigned,4>;
struct Part {unsigned image;std::vector<Vertex> triangles;unsigned section=0;};
struct Model {std::vector<Image> images;std::vector<Part> parts;std::vector<std::string> names;int group=0;};

inline void require(bool valid){
    if(!valid)throw std::runtime_error("Invalid or unsupported Dominion Wars asset");
}
struct Bytes:std::vector<uint8_t>{
    using vector::vector;
    template<class T> T read(size_t offset)const{
        require(offset<=size()&&sizeof(T)<=size()-offset);
        T value;
        std::memcpy(&value,data()+offset,sizeof value);
        return value;
    }
    size_t word(size_t a)const{return read<uint32_t>(a);}
    std::string name(size_t offset)const{
        std::string result;
        bool extension=false;
        for(;offset<size()&&at(offset)&&result.size()<256;++offset){
            char c=at(offset);
            // One source directory contains a dot, so only a dot in the last
            // component starts the extension.
            if(c=='.')extension=true;
            else if(c=='\\'||c=='/'){result.clear();extension=false;}
            else if(extension)continue;
            else if(c!=' '&&c!='\'')result+=char(std::tolower((unsigned char)c));
        }
        return result;
    }
};

class Archive {
    Bytes file;
    size_t table(int group)const{return 16+16*group;}
    size_t record(int group,int index)const{
        require(group>=0&&group<file.at(11));
        int count=file.at(table(group)+3);
        require(index>=0&&index<(count?count:256));
        return file.word(table(group)+8)+16*index;
    }
    // BOLT records use prefix bytes for long distances and run lengths.
    // Copies can overlap. Restrict decompression to the current record.
    Bytes get(int group,int index,int type)const{
        size_t a=record(group,index),length=file.word(a+4),p=file.word(a+8);
        require(file.at(a+3)==type&&length<=4*1024*1024);
        int n=file.at(table(group)+3);
        size_t end=index+1<(n?n:256)?file.word(a+24):a+16+file.word(table(group)+4);
        require(p<=end&&end<=file.size());
        if(file.at(a)&8){
            require(length<=end-p);
            return Bytes(file.begin()+p,file.begin()+p+length);
        }
        Bytes out;
        out.reserve(length);
        size_t high=0,run=0,prefix=0;
        while(out.size()<length){
            require(p<end&&++prefix<=8);
            unsigned code=file.at(p++);
            if(code>=192){high=64*high+(code&63);continue;}
            if(code>=160){run=32*run+(code&31);continue;}
            if(code>=144){high=4*high+((code>>2)&3);run=4*run+(code&3);continue;}
            if(code>=128){
                size_t count=16*run+(code&15)+1;
                require(count<=end-p&&count<=length-out.size());
                out.insert(out.end(),file.begin()+p,file.begin()+p+count);
                p+=count;
            }else{
                size_t dist=high*16+(code&15)+1,count=run*8+(code>>4)+prefix+1;
                require(dist<=out.size()&&count<=length-out.size());
                while(count--)out.push_back(out[out.size()-dist]);
            }
            high=run=prefix=0;
        }
        return out;
    }
    Image decode(int group,const Bytes &ref)const{
        auto bitmap=get(group,ref.at(10),19),palette=get(group,ref.at(14),15);
        int w=bitmap.read<uint16_t>(10),h=bitmap.read<uint16_t>(12);
        require(w>0&&w<=1024&&h>0&&h<=1024&&bitmap.size()==24+size_t(w*h));
        Image img{w,h,{}};
        img.pixels.reserve(w*h);
        for(size_t k=24;k<bitmap.size();++k){
            unsigned col=0xff000000;
            // Akira's critical atlas uses 255 as black beyond its 255 colors.
            if(group==34&&palette.size()==771&&bitmap[k]==255){
                img.pixels.push_back(col);
                continue;
            }
            for(int c=0;c<3;++c){
                int value=palette.at(6+3*bitmap[k]+c);
                // Match the game's rounded RGB555 upload exactly.
                col|=unsigned(std::min(31,(value+4)/8)*255/31)<<(8*c);
            }
            img.pixels.push_back(col);
        }
        return img;
    }
public:
    explicit Archive(const char *path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(in.tellg()!=45037052)throw std::runtime_error("Expected DS9BLT.BLT from USA 1.01");
        file.resize(in.tellg());
        in.seekg(0);
        require(bool(in.read((char*)file.data(),file.size()))&&file.word(0)==0x544c4f42);
    }
    int count(int group)const{
        require(group>=0&&group<file.at(11));
        int n=file.at(table(group)+3);
        return n?n:256;
    }
    int type(int group,int index)const{return file.at(record(group,index)+3);}
    Bytes resource(int group,int index,int type)const{return get(group,index,type);}
    Image sprite(int group,int index)const{
        auto ref=get(group,index,28);
        require(ref.at(11)==group&&ref.at(15)==group);
        return decode(group,ref);
    }
    Bytes font(int index)const{return get(20,index,22);}
    Model load(Item item,Damage damage={})const{
        Model model;model.group=item.group;
        int g=item.group;
        auto data=get(g,item.index,27);
        std::map<std::string,Bytes> refs;
        for(int i=0;i<item.index;++i){
            if(file.at(record(g,i)+3)!=28)continue;
            auto ref=get(g,i,28);
            refs.emplace(ref.name(24),ref);
        }
        std::map<std::string,unsigned> ids;
        require(data.word(4)==22);
        // Fleet meshes have three LODs, each with four damage stages
        // of four independently swappable sections. Stay in the first LOD.
        size_t meshes=data.word(60);
        require(meshes==1||meshes==48);
        require(meshes==48||damage==Damage{});
        for(unsigned section=0;section<(meshes==1?1:4);++section){
            require(damage[section]<4);
            unsigned k=4*damage[section]+section;
            size_t m=4+data.word(56)+40*k,base=data.word(m)+4;
            require(data.word(m+12)<=256);
            for(size_t j=0;j<data.word(m+12);++j){
                size_t draw=4+data.word(m+8)+j*12;
                size_t path=data.word(data.word(draw)+12);
                auto name=path?data.name(4+path):std::string{};
                if(!ids.count(name)){
                    ids[name]=model.images.size();
                    model.names.push_back(name);
                    // A null texture path occurs on one Galaxy damage face.
                    if(!path)model.images.push_back({1,1,{0xff808080}});
                    else{
                        require(refs.count(name));
                        model.images.push_back(decode(g,refs.at(name)));
                    }
                }
                Part part{ids.at(name),{},section};
                size_t count=data.word(draw+8);
                require(count<=65535&&count%3==0);
                for(size_t i=0;i<count;++i){
                    size_t index=data.read<uint16_t>(4+data.word(draw+4)+2*i);
                    require(index<data.word(m+4));
                    auto v=data.read<Vertex>(base+32*index);
                    require(std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz));
                    // Two D'deridex corners have no texture coordinates.
                    v.u=texel(v.u);v.v=texel(v.v);
                    part.triangles.push_back(v);
                }
                model.parts.push_back(std::move(part));
            }
        }
        require(!model.parts.empty());
        return model;
    }
};
}
