#include "shields.hpp"
#include "material.hpp"
#include "emitters.hpp"
#include "hull-frame.h"
#include "legacy-damage.hpp"
#include <stdexcept>

static void check(bool ok){
    if(!ok)throw std::runtime_error("Combat damage regression");
}
int main(){
    static_assert(sizeof(Packet)==36&&sizeof(ImpactEvent)==16&&sizeof(ShipPose)==48);
    // A mission hull is offset from its simulation origin even at rest.
    unsigned char entity[0x970]{};
    Matrix base{},local{};
    for(int i=0;i<4;++i)base.m[i][i]=local.m[i][i]=1;
    base.m[3][1]=500000;
    local.m[3][1]=.40625f;
    std::memcpy(entity+0xdc,&base,sizeof base);
    std::memcpy(entity+0x15c,&local,sizeof local);
    check(hullWorld(entity).m[3][1]==500000.40625f);
    base.m[0][0]=base.m[1][1]=0;
    base.m[0][1]=-1;
    base.m[1][0]=1;
    std::memcpy(entity+0xdc,&base,sizeof base);
    check(hullWorld(entity).m[3][0]==.40625f&&hullWorld(entity).m[3][1]==500000);
    check(tracksHull(1,true)&&!tracksHull(1,false)&&tracksHull(2,false)&&!tracksHull(3,true));
    using namespace combat;
    check(shieldAge(10)==0&&shieldAge(21)==0&&shieldAge(1)>1.3f);
    Shell matrix{};
    retro::gl::Point shell[768]{};
    check(!fitShell(matrix,shell,768));
    auto axis=[&](int i,float x,float y,float z,float u,float v){
        shell[i]={x,y,z,.5f,0,0,u,v};
    };
    axis(0,600,300,.5f,.75f,.5f);axis(1,200,300,.5f,.25f,.5f);
    axis(2,400,150,.5f,.5f,0);axis(3,400,450,.5f,.5f,1);
    axis(4,400,300,.25f,.5f,.5f);axis(5,400,300,.75f,0,.5f);
    std::fill(shell+6,shell+768,shell[0]);
    check(!fitShell(matrix,shell,6)&&fitShell(matrix,shell,768));
    check(matrix[0]==1&&matrix[5]==1&&matrix[10]==-1&&matrix[15]==2);
    shell[4].q=0;check(!fitShell(matrix,shell,768));
    Battle battle;
    auto &a=battle.get(1,15);
    auto &b=battle.get(2,15);
    ShipPose view{{{10,0,0,0},{0,10,0,0},{0,0,1,10}}};
    a.pose(view);b.pose(view);
    Packet packet{};
    packet.op=DRAW;packet.w=800;packet.h=446;packet.flags=retro::gl::Depth;
    check(!battle.owner(packet));
    packet.depth=1;check(battle.owner(packet)==&a);
    packet.depth=2;check(battle.owner(packet)==&b);
    packet.flags|=retro::gl::Add;check(!battle.owner(packet));
    auto v=a.local({401,221,0,.1f,0,0,0,0});
    check(std::abs(v.x-1)<1e-5&&std::abs(v.y-2)<1e-5);
    a.pose({});check(!a.visible);
    // Damaged sheets retain the tagged world transform even after their
    // vertex count and UVs change. A large station uses very small rows.
    ShipPose station{{{.01f,0,0,-20},{0,.01f,0,11},{0,0,.00002f,1}}};
    a.pose(station);
    check(a.visible);
    retro::gl::Point hull[]={{380,212,.8f,.5f,0xffffffff,0,0,0},
                             {381,211,.6f,1,0xffffffff,0,0,0},
                             {380,213,.7f,.75f,0xffffffff,0,0,0}};
    retro::gl::HullPose fitted;
    check(a.hullPose(hull,3,fitted));
    check(fitted.rows[0][3]==-20 && fitted.rows[1][3]==11 &&
          std::abs(fitted.rows[2][3]-.6f)<1e-5f && fitted.rows[3][2]==.00002f);
    for(auto &v:hull)v.color=0xff804020;
    check(a.hullPose(hull,3,fitted)&&std::abs(fitted.tint[0]-128/255.f)<1e-6f&&std::abs(fitted.tint[2]-32/255.f)<1e-6f);
    hull[1].color=0xff101010;
    check(a.hullPose(hull,3,fitted)&&fitted.tint[0]==a.litHull&&fitted.tint[1]==a.litHull&&fitted.tint[2]==a.litHull);
    hull[2].z=.2f;
    check(!a.hullPose(hull,3,fitted));
    station.rows[2][0]=1;station.rows[2][2]=0;
    a.pose(station);check(!a.visible);
    // A replacement face can be mirrored. The authored normal defines
    // the outside, including inside concave parts of the ship.
    Ship imported;
    std::vector<catalog::Vertex> skin{{-5,-5,1,0,0,-1,0,0},{5,-5,1,0,0,-1,0,0},{0,5,1,0,0,-1,0,0}};
    imported.pending.push_back({{0,0,1},1});
    imported.applySurface(skin,1);
    check(imported.hits.scars.size()==1&&imported.hits.scars.front().normal.z<0);
    imported.pending.push_back({{0,0,1},1});
    imported.applySurface(skin,2);
    check(imported.hits.scars.size()==1&&imported.hits.scars.front().strength==2);
    a.pose(view);
    std::vector<V3> panels{{-5,-5,1},{5,-5,1},{0,5,1},{-5,-5,-1},{5,-5,-1},{0,5,-1}};
    ImpactEvent event{{1,0,1.3f},1};
    a.pending.push_back(event);
    a.apply({},0);check(a.pending.size()==1);
    a.apply(panels,1);
    check(a.hits.scars.size()==1&&b.hits.scars.empty()&&a.pending.empty());
    check(a.hits.scars[0].normal.z>0&&std::abs(a.hits.scars[0].center.z-a.scale)<1e-6f);
    a.pending.push_back(event);a.apply(panels,2);
    check(a.hits.scars.size()==1&&a.hits.scars[0].strength==2);
    a.pending.push_back({{1,0,-1.2f},3});a.apply(panels,3);
    check(a.hits.scars.size()==2&&a.hits.scars.back().normal.z<0);
    for(int i=0;i<40;++i){
        a.pending.push_back({{(i%8-4)*.5f,(i/8-4)*.5f,1},1});
        a.apply(panels,4);
    }
    check(a.hits.scars.size()==damage::Impacts::limit);
    check(battle.get(1,16).hits.scars.empty());
    check(hd::primary(hd::DefiantA)==hd::Defiant&&hd::sheets(hd::Akira)==2);
    check(hd::primary(hd::HidekiPanels)==hd::Hideki&&hd::sheets(hd::Freighter)==1);
    check(hd::slotForGroup(48)==hd::Steamrunner&&hd::sheets(hd::Steamrunner)==1);
    for(int i=0;i<hd::Count;i++)check(hd::match(hd::keys[i])==i);
    std::vector<uint32_t> image(256*256,0xffffffffu);
    check(hd::emitters(34,1,15,150,image.data())==hd::Lamps{});
    // White hull edge, isolated porthole and painted Defiant stripe.
    image[28+60*256]=0xff000000u;
    check(hd::emitters(34,0,30,60,image.data())==hd::Lamps{});
    image[32+60*256]=0xff000000u;
    check(hd::emitters(34,0,30,60,image.data())[2]>0);
    check(hd::emitters(34,1,30,60,image.data())==hd::Lamps{});
    image[181+78*256]=0xff0000ffu;
    check(hd::emitters(32,1,181,78,image.data())==hd::Lamps{});
    image[154+182*256]=0xffffbc00u;
    check(hd::emitters(32,1,154,182,image.data())[1]>0);
    image[200+10*256]=0xff0000ffu;
    check(hd::emitters(34,0,200,10,image.data())[0]==255);
    check(!hd::emitters(34,1,200,10,image.data())[0]);
    // The Galaxy's white bridge and hull edges are not windows. A small
    // porthole in the outer rows should light up on the saucer sheet only.
    std::fill(image.begin(),image.end(),0xff202020u);
    image[103+104*256]=0xffffffffu;
    image[183+104*256]=0xffffffffu;
    image[185+104*256]=0xffffffffu;
    check(hd::emitters(36,0,103,104,image.data())==hd::Lamps{});
    check(hd::emitters(36,0,183,104,image.data())==hd::Lamps{});
    image[185+104*256]=0xff202020u;
    check(hd::emitters(36,0,183,104,image.data())[2]>0);
    check(hd::emitters(36,1,183,104,image.data())==hd::Lamps{});
    check(hd::emitters(64,0,183,104,image.data())==hd::Lamps{});
    // Red nacelle cap, blue grille, registry stripe and pale violet paint.
    image[113+12*256]=0xff0000ffu;
    image[193+190*256]=0xffff4400u;
    check(hd::emitters(48,0,113,12,image.data())[0]==255);
    check(hd::emitters(48,0,193,190,image.data())[1]==255);
    check(!hd::emitters(48,0,200,10,image.data())[0]);
    image[12+88*256]=0xff0000ffu;
    image[90+88*256]=0xffff4400u;
    image[140+54*256]=0xff0000ffu;
    check(hd::emitters(36,1,12,88,image.data())[0]>0);
    check(hd::emitters(36,1,90,88,image.data())[1]>0);
    check(hd::emitters(36,1,140,54,image.data())==hd::Lamps{});
    image[170+112*256]=0xffffa8e0u;
    check(hd::emitters(45,0,170,112,image.data())==hd::Lamps{});
    // A damaged section marks the replacement hull, and only that section.
    {
        catalog::Model clean,broken,surface;
        clean.images={{8,8,std::vector<uint32_t>(64,0xff808080)}};
        clean.names={"vts00"};
        broken.images={{8,8,std::vector<uint32_t>(64,0xff2020e0)}};
        broken.names={"vts20"};
        std::vector<catalog::Vertex> face{{0,0,0,0,0,1,0,0},{1,0,0,0,0,1,1,0},{0,1,0,0,0,1,0,1}};
        broken.parts={{0,face,2}};
        surface.parts={{0,face,0}};
        clean.parts={{0,face,2}};
        legacy::SectionDamage sections;
        sections.match(surface);
        sections.add(clean,clean,0);
        sections.add(clean,broken,2);
        retro::gl::Point drawn[3]{};
        drawn[1].u=drawn[2].v=1;
        auto key=retro::Mods::keyOf(broken.images[0].pixels,8,8);
        legacy::SectionDamage::Stages stages{};
        sections.read("another texture",drawn,3,stages);
        check(stages==legacy::SectionDamage::Stages{});
        sections.read(key,drawn,3,stages);
        check(stages==legacy::SectionDamage::Stages{0,0,2,0});
        auto covered=[&](legacy::SectionDamage::Stages at){
            size_t count=0;
            for(uint32_t voxel:sections.voxels(at))count+=(voxel>>24)>200;
            return count;
        };
        check(!covered({})&&!covered({2,0,0,0}));
        check(covered(stages)>100);
    }
}
