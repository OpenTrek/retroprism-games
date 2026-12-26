#pragma once
#include "protocol.h"
#include <cmath>

namespace badlands {
// A ray is forward + ndc.x * right + ndc.y * up. Its parameter is
// view-space Z, so the depth read from the world pass clips it directly.
struct Camera {
    float eye[3]{},rays[9]{},depth[2]{};
    bool valid=false;
    void set(const WorldCamera &source){
        valid=false;
        const auto &v=source.view;
        const auto &p=source.projection;
        if(!(p[0][0]>0&&p[1][1]>0&&p[2][3]==1&&p[2][2]>=1&&p[3][2]<0))return;
        for(int i=0;i<3;i++){
            double position=0;
            for(int j=0;j<3;j++)position-=double(v[i][j])*v[3][j];
            // Rebase before sending floats to the shader. The flight plane
            // is Y=500000 and the two cloud decks are about 20000 apart.
            eye[i]=float(position-500000.);
            rays[i]=v[i][0]/(.75f*p[0][0]);
            rays[3+i]=v[i][1]/p[1][1];
            rays[6+i]=v[i][2];
            if(!std::isfinite(eye[i])||!std::isfinite(rays[i])||!std::isfinite(rays[3+i]))return;
        }
        depth[0]=p[2][2];depth[1]=p[3][2];
        valid=std::isfinite(depth[0])&&std::isfinite(depth[1]);
    }
};

// Preview both sides with the same lens and freely movable camera.
struct Flight {
    float x=-3878,z=-114228,yaw=0;
    void advance(float amount){
        x+=std::sin(yaw)*amount;
        z+=std::cos(yaw)*amount;
    }
    Camera camera()const{
        float c=std::cos(yaw),s=std::sin(yaw),w=(1144.f/700)/3.5f;
        return {{x,350,z},{w*c,0,-w*s,0,1/3.5f,0,s,0,c},{},true};
    }
};
}
