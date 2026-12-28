#include "twin-hull.hpp"
#include <cstdio>
#include <cstdlib>

static void check(bool ok,const char *what){
    if(!ok){std::fprintf(stderr,"%s\n",what);std::exit(1);}
}
int main(){
    auto model=[](std::vector<float> us){
        catalog::Model m;
        catalog::Part part{0,{},0};
        for(float u:us)part.triangles.push_back({0,0,0,0,0,0,u,u/2});
        m.parts.push_back(part);
        return m;
    };
    struct Point {float u,v;};
    auto points=[](std::vector<float> us){
        std::vector<Point> out;
        for(float u:us)out.push_back({u,u/2});
        return out;
    };
    hull::Twins twins;
    check(twins.empty(),"no hulls yet");
    twins.add(model({.1f,.2f,.3f,-1.5f}),false);
    twins.add(model({.3f,.4f,.5f}),true);
    auto vote=[&](std::vector<float> us){auto p=points(us);return twins.vote(p.data(),p.size());};
    check(vote({.1f,.2f,.3f})==2&&vote({-1.5f})==1,"first hull");
    check(vote({.3f,.4f,.5f})==-2,"second hull");
    check(vote({.3f,.3f,.3f})==0,"shared plating decides nothing");
    check(vote({.77f,.3f,.4f})==-1,"clipped corners are ignored");
    // A damaged section adds corners of the same hull.
    twins.add(model({.6f,.3f}),true);
    check(vote({.6f,.6f,.1f})==-1,"damaged section");
}
