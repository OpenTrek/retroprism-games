#include "damage.hpp"
#include "impacts.hpp"
#include <stdexcept>

static void check(bool ok){
    if(!ok)throw std::runtime_error("Damage preview regression");
}

int main(){
    using namespace catalog;
    Model clean;
    clean.names={"vts0_left","vts0_right"};
    clean.images={{1,1,{0xff000000u}},{1,1,{0xff808080u}}};
    auto base=damage::reference(clean,"vts3_right");
    check(base==&clean.images[1]);
    check(!damage::reference(clean,"vts0_right"));
    check(!damage::reference(clean,"vts2_missing"));
    check(!damage::reference(clean,""));
    check(!damage::mask(*base,{2,1,{0,0}}).w);
    check(damage::mask(*base,*base).pixels[0]==0xff000000u);
    auto scar=damage::mask(*base,{1,1,{0xff0000ffu}});
    check((scar.pixels[0]&65535)==65535);
    auto frame=damage::mask(*base,{1,1,{0xffffffffu}});
    check((frame.pixels[0]&0x00ffffff)==0x00ff00ff);
    damage::Vent vent;
    Part part{0,{{0,0,0,0,0,1,0,0},{1,0,0,0,0,1,1,0},{0,1,0,0,0,1,0,1}},0};
    damage::locate(vent,part,damage::mask(*base,*base));
    check(!vent.score);
    damage::locate(vent,part,scar);
    check(vent.score>0&&vent.x>0&&vent.y>0&&vent.x+vent.y<1&&vent.z==0&&vent.nz==1);

    struct Screen {float x,y,z,q;};
    Model target;
    target.parts={part,part};
    target.parts[1].section=2;
    std::vector<Screen> points={{0,0,.8f,1},{100,0,.8f,1},{0,100,.8f,1},
                                {0,0,.2f,1},{100,0,.2f,2},{0,100,.2f,1}};
    auto shot=damage::pick(target,points,{},1,25,25,0);
    check(shot&&shot->section==2);
    check(std::abs(shot->center.x-.4f)<1e-5f&&std::abs(shot->center.y-.2f)<1e-5f);
    check(!damage::pick(target,points,{},1,60,70,0));
    damage::Impacts hits;
    hits.add(*shot);hits.add(*shot);
    check(hits.scars.size()==1&&hits.scars[0].strength==2);
    shot->normal.z=-1;
    hits.add(*shot);
    check(hits.scars.size()==2);
    hits.undo();hits.undo();
    check(hits.scars.size()==1&&hits.scars[0].strength==1);
    for(int i=0;i<32;++i)hits.add(*shot);
    check(hits.history.size()==damage::Impacts::limit&&hits.scars.back().strength==5);
}
