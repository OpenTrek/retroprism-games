#pragma once
#include <algorithm>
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
constexpr Item worlds[]={
    {106,3,"Badland Moon"},{102,3,"Tierra"},{103,3,"Luna"},{104,3,"Marte"},
    {105,3,"Bajor"},{134,3,"Cardassia"},{133,3,"AR-588"},{114,3,"Storm Planet"},
    {111,3,"Gas Planet A"},{112,3,"Gas Planet B"},{113,3,"Gas Planet C"},
    {127,3,"Brown Planet"},{129,3,"Green Planet"},{130,3,"Purple Planet"}
};
constexpr Item ships[]={
    {55,15,"Sabre"},{32,39,"Defiant"},{34,27,"Akira"},{31,27,"Achilles"},
    {36,30,"Galaxy"},{38,27,"Deep Space Nine"},{39,27,"Galor"},
    {41,15,"B’rel"},{43,12,"Vor’cha"},{52,15,"Negh’Var"},
    {44,15,"Jem’Hadar Warship"},{45,18,"Jem’Hadar Fighter"},{49,15,"Jem’Hadar Strike"}
};
struct Vertex {float x,y,z,nx,ny,nz,u,v;};
struct Image {int w,h;std::vector<uint32_t> pixels;};
struct Part {unsigned image;std::vector<Vertex> triangles;};
struct Model {std::vector<Image> images;std::vector<Part> parts;};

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
        for(;offset<size()&&at(offset)&&result.size()<256;++offset){
            char c=at(offset);
            if(c=='.')break;
            if(c=='\\'||c=='/')result.clear();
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
    Bytes font(int index)const{return get(20,index,22);}
    Model load(Item item)const{
        Model model;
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
        // Mesh offsets are relative to byte four. Fleet meshes store four
        // intact parts first, followed by damage variants and lower LODs.
        size_t meshes=data.word(60);
        require(meshes==1||meshes==48);
        for(int k=0;k<(meshes==1?1:4);++k){
            size_t m=4+data.word(56)+40*k,base=data.word(m)+4;
            require(data.word(m+12)<=256);
            for(size_t j=0;j<data.word(m+12);++j){
                size_t draw=4+data.word(m+8)+j*12;
                auto name=data.name(4+data.word(data.word(draw)+12));
                if(!ids.count(name)){
                    require(refs.count(name));
                    ids[name]=model.images.size();
                    model.images.push_back(decode(g,refs.at(name)));
                }
                Part part{ids.at(name),{}};
                size_t count=data.word(draw+8);
                require(count<=65535&&count%3==0);
                for(size_t i=0;i<count;++i){
                    size_t index=data.read<uint16_t>(4+data.word(draw+4)+2*i);
                    require(index<data.word(m+4));
                    auto v=data.read<Vertex>(base+32*index);
                    require(std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz+v.u+v.v));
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
