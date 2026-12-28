#include "sabre-hull.hpp"
#include "emitters.hpp"
#include <cstdio>
#include <unistd.h>

namespace hull {
Profile::Profile(std::string name):path("hull-"+name+".conf"){
    std::ifstream in(path);
    std::string key;
    int on,value;
    while(in>>key>>on>>value){
        for(int i=0;i<4;i++)if(key==keys[i]&&(on==0||on==1)&&
            value>=(i?10:1)&&value<=(i?200:3)){
            saved.mask=(saved.mask&~(1u<<i))|(unsigned(on)<<i);
            saved.amount[i]=value;
        }
    }
    preview=saved;
}
bool Profile::apply(bool reset){
    auto next=reset?Settings{}:preview;
    std::string data;
    for(int i=0;i<4;i++)
        data+=std::string(keys[i])+((next.mask&(1u<<i))?" 1 ":" 0 ")+std::to_string(next.amount[i])+"\n";
    char temp[]="hull.XXXXXX";
    int fd=mkstemp(temp);
    if(fd<0)return false;
    bool wrote=write(fd,data.data(),data.size())==ssize_t(data.size());
    if(close(fd)||!wrote||std::rename(temp,path.c_str())){unlink(temp);return false;}
    preview=saved=next;
    return true;
}

namespace {
struct Vec {
    float x=0,y=0,z=0;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float t)const{return {x*t,y*t,z*t};}
    float dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
    float length()const{return std::sqrt(dot(*this));}
    Vec unit()const{return *this*(1/std::max(1e-7f,length()));}
    Vec cross(Vec b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    void store(float *p)const{p[0]=x;p[1]=y;p[2]=z;}
};
struct Face {
    unsigned image;
    int id[3];
    Vec p[3],n[3],original[3],bend[3],normal,center;
    float u[3],v[3],area;
};
struct Lamp {Vec position,energy;};
struct Edge {
    int faces=0;
    Vec normals{};
    bool sharp=false;
    float minHeight=INFINITY;
};
struct Corner {int face;float angle;};
using EdgeKey=std::pair<int,int>;
EdgeKey edge(int a,int b){return {std::min(a,b),std::max(a,b)};}

// Gather light sources from the actual hull atlas, in object space. Combine
// nearby samples so texture seams and mirrored islands do not duplicate lamps.
std::vector<Lamp> emitters(const std::vector<Face> &faces,const catalog::Model &model){
    std::map<std::array<int,4>,Lamp> groups;
    for(auto &f:faces){
        int n=std::clamp(int(std::sqrt(f.area)*.7f),4,48);
        for(int j=0;j<n;j++)for(int i=0;i<n-j;i++){
            float a=(i+.33f)/n,b=(j+.33f)/n,c=1-a-b;
            int size=model.images[f.image].w;
            auto texel=[&](const float *values){
                float x=a*values[0]+b*values[1]+c*values[2];
                return int((x-std::floor(x))*size)&(size-1);
            };
            int u=texel(f.u),v=texel(f.v);
            auto rgb=model.images[f.image].pixels[v*size+u];
            int r=rgb&255,g=(rgb>>8)&255,blue=(rgb>>16)&255;
            int type=-1;
            if(model.group&&model.group!=55){
                auto mask=hd::emitters(model.group,f.image,u,v,model.images[f.image].pixels.data(),size);
                auto strongest=std::max_element(mask.begin(),mask.end());
                if(*strongest>85)type=strongest-mask.begin();
            }else if(u<30&&v>224&&r-std::max(g,blue)>65)type=0;
            else if(u>51&&u<172&&v>213&&v<227&&blue-r>50)type=1;
            else if(v<204&&r-blue>17&&g>133&&r>155)type=2;
            if(type<0)continue;
            Vec p=f.p[0]*a+f.p[1]*b+f.p[2]*c+f.normal*3;
            int scale=type==2?26:15;
            auto &lamp=groups[{type,int(std::floor(p.x/scale)),int(std::floor(p.y/scale)),int(std::floor(p.z/scale))}];
            float area=2*f.area/(n*(n+1));
            lamp.position=lamp.position+p*area;
            if(type==0)lamp.energy.x+=area;
            if(type==1)lamp.energy.y+=area;
            if(type==2)lamp.energy.z+=area;
        }
    }
    std::vector<Lamp> result;
    for(auto &[key,lamp]:groups){
        float area=lamp.energy.length();
        if(area>.02f)result.push_back({lamp.position*(1/area),lamp.energy});
    }
    return result;
}

// Precompute a one-bounce diffuse approximation. Each nearby triangle acts
// as a finite disk. Accumulate the first directional moment for relighting
// and the fraction of the receiving hemisphere covered by other panels.
void transfer(retro::gl::HullVertex &v,Vec p,Vec n,const std::vector<Face> &faces,const std::vector<Lamp> &lights){
    Vec bounce{},energy{};
    float covered=0;
    for(auto &f:faces){
        Vec d=f.center-p;
        float recv=n.dot(d),send=-f.normal.dot(d);
        if(recv<=0||send<=0)continue;
        float r2=d.dot(d)+1;
        float weight=recv*send/r2*f.area/(3.141593f*r2+f.area);
        covered+=weight;
        bounce=bounce+f.normal*weight;
    }
    bounce=bounce*(1/std::max(1.f,covered));
    bounce.store(v.bounce);
    v.bounce[3]=std::min(1.f,covered);
    for(auto &lamp:lights){
        Vec d=lamp.position-p;
        float r2=d.dot(d)+72;
        float facing=std::max(0.f,.26f+.74f*n.dot(d)/std::sqrt(r2));
        energy=energy+lamp.energy*(facing/(r2+lamp.energy.length()*.3f));
    }
    energy.store(v.lamps);
}
}

std::vector<retro::gl::HullVertex> build(const catalog::Model &model,int level){
    using retro::gl::HullVertex;
    std::vector<Face> faces;
    std::map<std::array<float,3>,int> ids;
    std::map<EdgeKey,Edge> edges;
    std::vector<std::vector<Corner>> adjacent;
    Vec low{INFINITY,INFINITY,INFINITY},high{-INFINITY,-INFINITY,-INFINITY};
    for(auto &part:model.parts){
        if(part.image>=model.images.size()||part.triangles.size()%3)return {};
        for(size_t i=0;i<part.triangles.size();i+=3){
            Face f{};f.image=part.image;
            for(int k=0;k<3;k++){
                auto v=part.triangles[i+k];
                f.original[k]={v.nx,v.ny,v.nz};f.p[k]={v.x,v.y,v.z};f.u[k]=v.u;f.v[k]=v.v;
                auto entry=ids.emplace(std::array<float,3>{v.x,v.y,v.z},int(ids.size()));
                if(entry.second)adjacent.emplace_back();
                f.id[k]=entry.first->second;
                low={std::min(low.x,v.x),std::min(low.y,v.y),std::min(low.z,v.z)};
                high={std::max(high.x,v.x),std::max(high.y,v.y),std::max(high.z,v.z)};
            }
            // The archive uses clockwise front faces.
            Vec cross=(f.p[2]-f.p[0]).cross(f.p[1]-f.p[0]);
            f.normal=cross.unit();
            f.area=.5f*cross.length();
            f.center=(f.p[0]+f.p[1]+f.p[2])*(1.f/3);
            for(int k=0;k<3;k++){
                // Weight by the corner angle so splitting a flat panel into
                // several triangles does not pull the normal toward that panel.
                Vec a=f.p[(k+1)%3]-f.p[k],b=f.p[(k+2)%3]-f.p[k];
                if(f.area>0)adjacent[f.id[k]].push_back({int(faces.size()),std::atan2(2*f.area,a.dot(b))});
                auto &e=edges[edge(f.id[k],f.id[(k+1)%3])];
                e.minHeight=std::min(e.minHeight,2*f.area/std::max(1e-7f,a.length()));
                if(e.faces&&e.normals.dot(f.normal)<.5f)e.sharp=true;
                e.normals=e.normals+f.normal;
                ++e.faces;
            }
            faces.push_back(f);
        }
    }
    for(auto &image:model.images)if(image.w!=image.h||(image.w!=256&&image.w!=128))return {};
    auto lights=emitters(faces,model);
    // Match the Sabre's maximum bend (2.8 units across a 365.5-unit hull)
    // in model space. A narrow panel on either side limits the shared bend.
    Vec span=high-low;
    float maxBend=std::max({span.x,span.y,span.z})*(2.8f/365.5f);
    auto normal=[&](int id,Vec axis,float threshold){
        Vec sum{};
        for(auto corner:adjacent[id]){
            Vec n=faces[corner.face].normal;
            if(axis.dot(n)>threshold)sum=sum+n*corner.angle;
        }
        return sum.unit();
    };
    // Use one shared bend per welded edge, independent of UV and draw order.
    // Open, non-manifold and hard edges stay straight.
    for(auto &f:faces)for(int k=0;k<3;k++){
        f.n[k]=normal(f.id[k],f.normal,.5f);
        int j=(k+1)%3;
        auto &e=edges.at(edge(f.id[k],f.id[j]));
        if(e.faces!=2||e.sharp)continue;
        Vec mid=e.normals.unit(),dir=f.p[j]-f.p[k];
        float h=dir.dot(normal(f.id[j],mid,.64f)-normal(f.id[k],mid,.64f))*.125f;
        float limit=std::min({maxBend,.068f*dir.length(),.18f*e.minHeight});
        f.bend[k]=mid*std::clamp(h,-limit,limit);
    }
    int steps=1<<std::clamp(level,0,3);
    std::vector<HullVertex> out;
    out.reserve(faces.size()*3*steps*steps);
    for(auto &f:faces){
        HullVertex grid[9][9]{};
        for(int i=0;i<=steps;i++)for(int j=0;j<=steps-i;j++){
            auto &v=grid[i][j];
            float w[]={float(steps-i-j)/steps,float(i)/steps,float(j)/steps};
            Vec p{},n{},bend{},original{};
            for(int k=0;k<3;k++){
                original=original+f.original[k]*w[k];p=p+f.p[k]*w[k];
                n=n+f.n[k]*w[k];
                bend=bend+f.bend[k]*(4*w[k]*w[(k+1)%3]);
                v.uv[0]+=w[k]*f.u[k];v.uv[1]+=w[k]*f.v[k];
            }
            p=p+bend;n=n.unit();
            original.store(v.original);p.store(v.position);n.store(v.normal);f.normal.store(v.flatNormal);
            transfer(v,p,n,faces,lights);
        }
        for(int i=0;i<steps;i++)for(int j=0;j<steps-i;j++){
            out.insert(out.end(),{grid[i][j],grid[i+1][j],grid[i][j+1]});
            if(i+j+1<steps)out.insert(out.end(),{grid[i+1][j],grid[i+1][j+1],grid[i][j+1]});
        }
    }
    return out;
}

template<class T> static std::array<float,6> uvKey(const T *t){
    using catalog::texel;
    return {texel(t[0].u),texel(t[0].v),texel(t[1].u),texel(t[1].v),texel(t[2].u),texel(t[2].v)};
}
Alignment::Alignment(const catalog::Model &model,int image){
    for(auto &part:model.parts){
        if(image>=0&&part.image!=unsigned(image))continue;
        if(part.triangles.size()%3){count=0;return;}
        for(size_t i=0;i<part.triangles.size();i+=3){
            auto t=part.triangles.data()+i;
            lookup[uvKey(t)].push_back({t[0],t[1],t[2]});
            count+=3;
        }
    }
}
bool Alignment::fit(const retro::gl::Point *p,size_t size,float cx,float cy,bool viewer,
                    retro::gl::HullPose &pose)const{
    if(size!=count||!count)return false;
    std::vector<const std::vector<Triangle>*> matches;
    matches.reserve(count/3);
    size_t unique=0;
    for(size_t i=0;i<size;i+=3){
        for(int j=0;j<3;j++){
            const auto &v=p[i+j];
            if(!(v.q>0)||!std::isfinite(v.x+v.y+v.z+v.q)||
               (!viewer&&v.color!=p[0].color))return false;
        }
        auto it=lookup.find(uvKey(p+i));
        if(it==lookup.end())return false;
        matches.push_back(&it->second);
        unique+=it->second.size()==1;
    }
    // A symmetric station can repeat every UV triangle. Then pair repeated
    // triangles in archive order. The final check rejects a wrong pairing.
    const bool ordered=unique<4;
    std::map<const std::vector<Triangle>*,size_t> seen;
    double a[4][8]{};
    for(size_t i=0;i<size;i+=3){
        auto &options=*matches[i/3];
        size_t choice=0;
        if(options.size()!=1){
            if(!ordered)continue;
            choice=seen[&options]++;
            if(choice>=options.size())return false;
        }
        for(int j=0;j<3;j++){
            auto &v=p[i+j];
            auto t=options[choice][j];
            double w=1./v.q;
            double row[]={t.x,t.y,t.z,1.,(v.x-cx)*w,(cy-v.y)*w,viewer?v.z:v.z*w,w};
            for(int k=0;k<4;k++)for(int l=0;l<8;l++)a[k][l]+=row[k]*row[l];
        }
    }
    // Solve four least-squares affine fits in homogeneous space.
    for(int k=0;k<4;k++){
        int pivot=k;
        for(int i=k+1;i<4;i++)if(std::abs(a[i][k])>std::abs(a[pivot][k]))pivot=i;
        if(std::abs(a[pivot][k])<1e-9)return false;
        if(pivot!=k)std::swap(a[pivot],a[k]);
        double scale=1/a[k][k];
        for(int j=k;j<8;j++)a[k][j]*=scale;
        for(int i=0;i<4;i++)if(i!=k){
            double factor=a[i][k];
            for(int j=k;j<8;j++)a[i][j]-=factor*a[k][j];
        }
    }
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)pose.rows[i][j]=float(a[j][i+4]);
    for(size_t i=0;i<size;i+=3){
        bool found=false;
        for(auto &t:*matches[i/3]){
            bool ok=true;
            for(int j=0;j<3;j++){
                const auto &v=p[i+j];
                auto eval=[&](int k){
                    auto r=pose.rows[k];
                    return t[j].x*r[0]+t[j].y*r[1]+t[j].z*r[2]+r[3];
                };
                if(!(std::abs(eval(3)*v.q-1)<.0001f&&
                     std::abs(eval(0)*v.q+cx-v.x)<.08f&&std::abs(cy-eval(1)*v.q-v.y)<.08f&&
                     std::abs(eval(2)*(viewer?1:v.q)-v.z)<.0001f)){ok=false;break;}
            }
            if(ok){found=true;break;}
        }
        if(!found)return false;
    }
    pose.center[0]=cx;pose.center[1]=cy;pose.viewer=viewer;
    for(int j=0;j<3;j++)pose.tint[j]=float((p[0].color>>(16-8*j))&255)/255;
    return true;
}
}
