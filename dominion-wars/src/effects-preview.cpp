#include "effects-preview.hpp"
#include "badlands-shader.hpp"
#include "plasma.h"
#include "visual/mods.hpp"
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>

namespace preview {
using namespace retro::gl;
namespace {
constexpr auto vertex=R"GLSL(
uniform mat4 shell;
out vec2 uv;
uniform int stage;
uniform float depth;
void main(){
    if(stage==2){
        // Four subdivisions per original edge, without a tessellation stage.
        const ivec2 corners[6]=ivec2[6](ivec2(0,0),ivec2(0,1),ivec2(1,0),
                                        ivec2(1,0),ivec2(0,1),ivec2(1,1));
        int cell=gl_VertexID/6;
        vec2 grid=vec2(ivec2(cell%64,cell/64)+corners[gl_VertexID%6])/vec2(64.,32.);
        float a=(.5-grid.x)*6.2831853,b=grid.y*3.14159265;
        uv=vec2(1.-grid.x,.5-.5*cos(b));
        float radius=grid.y==0.||grid.y==1.?0.:sin(b);
        if(grid.x==1.)a=3.14159265;
        gl_Position=shell*vec4(sin(a)*radius,cos(b),cos(a)*radius,1.);
        return;
    }
    vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    uv=p;
    gl_Position=vec4(2.*p-1.,2.*depth-1.,1.);
}
)GLSL";
constexpr auto common=R"GLSL(
in vec2 uv;
layout(location=0) out vec4 pixel;
layout(location=1) out vec4 glow;
layout(location=2) out vec4 selected;
uniform bool mission;
uniform sampler2DArray atlas;
uniform float t,divider;
uniform vec2 hit;
uniform int stage;
uniform bool dominion;

vec3 layer(vec2 st,float k){return texture(atlas,vec3(st,k)).rgb;}
float hash(vec2 p){
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
float fbm(vec2 p){
    float v=0.,w=.54;
    for(int i=0;i<5;++i){
        v+=w*noise(p);
        p=mat2(1.68,1.27,-1.27,1.68)*p+vec2(3.7,8.3);
        w*=.49;
    }
    return v;
}
)GLSL";
constexpr auto fragment=R"GLSL(
vec3 impact(bool hd){
    vec2 scale=mission?vec2(.44):vec2(.364,.32);
    vec2 d=(uv-.5)/scale;
    float rr=dot(d,d);
    float age=mod(t,2.4);
    if(age>1.65)return vec3(0.);
    vec3 n=vec3(d,sqrt(max(0.,1.-rr)));
    vec3 normal=vec3(hit,sqrt(max(0.,1.-dot(hit,hit))));
    float arc=acos(clamp(dot(n,normal),-1.,1.));
    float edge=1.-smoothstep(.988,1.006,rr);
    vec2 st=(d-hit)*vec2(.69,.38)+.5;
    float frame=min(10.,floor(age*10.));
    vec3 original=layer(clamp(st,0.,1.),frame+(dominion?11.:0.));
    float local=length((d-hit)*vec2(1.38,.76));
    original*=edge*(1.-smoothstep(.78,1.,local))*(1.-smoothstep(.85,1.1,age));
    if(!hd)return original*2.6;
    if(stage==2){
        // The retail mesh stores longitude and (1 - cos(latitude))/2.
        // Reconstruct the unit sphere so the wave crosses the UV seam.
        float a=(uv.x-.5)*6.2831853,y=1.-2.*uv.y;
        float r=sqrt(max(0.,1.-y*y));
        n=vec3(r*sin(a),y,r*cos(a));
        arc=acos(clamp(dot(n,normal),-1.,1.));
        local=arc;
        edge=1.;
        vec3 view=vec3((gl_FragCoord.xy-vec2(960.,678.6))/vec2(720.,401.4),1.)/gl_FragCoord.w;
        // A degenerate edge must not spread NaNs through the bloom mip chain.
        vec3 face=cross(dFdx(view),dFdy(view));
        face*=inversesqrt(max(dot(face,face),1e-20));
        float facing=clamp(abs(dot(face,normalize(view))),0.,1.);
        rr=1.-facing*facing;
        d=n.xy;
        original=layer(uv,10.-round(age/.15)+(dominion?11.:0.));
    }
    vec3 tint=dominion?vec3(.66,.24,1.):vec3(.075,.58,1.);
    float energy=exp(-age*1.85)*(1.-smoothstep(1.1,1.65,age));
    float dist=arc-2.32*age;
    float wave=exp(-abs(dist)*22.)+.42*exp(-abs(dist+.16)*28.);
    float caustic=fbm(n.xy*10.+n.z*4.+vec2(age*1.5,0.));
    float front=exp(-abs(dist)*3.)*(.32+caustic);
    float facing=stage==2?sqrt(max(0.,1.-rr)):n.z;
    float rim=pow(1.-facing,2.)*.9+.065;
    vec3 field=tint*energy*(rim+front+wave*1.45)*edge;
    field+=tint*energy*exp(-abs(rr-1.)*42.)*.85;
    field+=mix(tint,vec3(1.),.83)*energy*(exp(-local*9.)*3.+wave*.25*edge);
    field+=tint*exp(-abs(d.y-hit.y)*100.-local*2.-age*5.)*1.7;
    if(mission)return .82*(1.-exp(-field*1.27))+original*.46;
    return field+original*(1.1+wave);
}
void main(){
    bool hd=uv.x>=divider;
    pixel=vec4(impact(hd),1.);
    if(mission&&stage!=0){
        if(any(isnan(pixel.rgb))||any(isinf(pixel.rgb)))discard;
        pixel.a=.76*min(1.,max(pixel.r,pixel.b));
    }
    glow=stage!=0?vec4(pixel.rgb*.16,0.):vec4(0.);
    selected=vec4(0.);
}
)GLSL";

void loadArray(unsigned &texture,const catalog::Archive &archive,int group,int size,int count,ShieldFrames *frames=nullptr){
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_RGBA8,size,size,count,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    for(int i=0;i<count;i++){
        int index=group==141?2+i*3:22+i+(i>=11?22:0);
        auto image=archive.sprite(group,index);
        catalog::require(image.w==size&&image.h==size);
        if(frames)frames->emplace(retro::Mods::keyOf(image.pixels,size,size),i);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,i,size,size,1,GL_RGBA,GL_UNSIGNED_BYTE,image.pixels.data());
    }
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
}
}

Effects::Effects(const Context &context,const catalog::Archive &archive,ShieldFrames *mission){
    shader=context.program(vertex,(std::string(common)+fragment).c_str());
    plasma=context.program(vertex,(std::string(common)+badlands::fragment).c_str());
    glGenVertexArrays(1,&vao);
    static_assert(sizeof(PlasmaColumn)==4*sizeof(float));
    std::vector<PlasmaColumn> cells(PlasmaGrid*PlasmaGrid);
    for(int j=0;j<PlasmaGrid;++j)for(int i=0;i<PlasmaGrid;++i)
        cells[j*PlasmaGrid+i]=plasmaColumn(i,j);
    glGenTextures(1,&columns);
    glBindTexture(GL_TEXTURE_2D,columns);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,PlasmaGrid,PlasmaGrid,0,GL_RGBA,GL_FLOAT,cells.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,0);
    loadArray(clouds,archive,141,256,4);
    loadArray(shields,archive,145,64,22,mission);
    if(mission)return;
    // Keep one identical archive ship on both sides for the shield test.
    auto ship=archive.load(catalog::ships[0]);
    textures.resize(ship.images.size());
    glGenTextures(textures.size(),textures.data());
    for(size_t i=0;i<textures.size();++i){
        auto &image=ship.images[i];
        glBindTexture(GL_TEXTURE_2D,textures[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.w,image.h,0,GL_RGBA,GL_UNSIGNED_BYTE,image.pixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    parts=std::move(ship.parts);
    float extent=0;
    for(auto &part:parts)for(auto v:part.triangles){
        float side=-.91f*v.x+.415f*v.y,forward=-.415f*v.x-.91f*v.y;
        float up=.86f*v.z+.51f*forward,depth=.51f*v.z-.86f*forward;
        extent=std::max(extent,std::hypot(side,up*1.86f));
        float diffuse=std::clamp(.55f*v.nx-.32f*v.ny+.76f*v.nz,0.f,1.f);
        unsigned value=unsigned(108+147*diffuse);
        points.push_back({side,-up,-depth,1,0xff000000u|value*0x10101u,0,v.u,v.v});
    }
    catalog::require(extent>0);
    for(auto &v:points){
        v.x=572+v.x*350/extent;v.y=350+v.y*350/extent;
        v.z=.5f+v.z*.3f/extent;
    }
}
Effects::~Effects(){
    glDeleteTextures(textures.size(),textures.data());
    glDeleteTextures(1,&columns);
    glDeleteTextures(1,&clouds);
    glDeleteTextures(1,&shields);
    glDeleteVertexArrays(1,&vao);
    glDeleteProgram(plasma);
    glDeleteProgram(shader);
}
void Effects::draw(Canvas &canvas,bool shield,bool dominion,float seconds,float divider,float hitX,float hitY,
                   const badlands::Flight &flight){
    if(!shield){
        glDisable(GL_BLEND);
        sky(seconds,divider,flight.camera(),false);
        return;
    }
    {
        canvas.begin(points.data(),points.size(),1144,700);
        unsigned offset=0;
        for(auto &part:parts){
            canvas.draw(offset,part.triangles.size(),textures.at(part.image),Depth|WriteDepth|Mipmapped|Linear);
            offset+=part.triangles.size();
        }
    }
    pass(dominion,seconds,divider,hitX,hitY,nullptr);
}
void Effects::storm(const Area &area,float seconds,const badlands::Camera &camera,unsigned depthTexture){
    // Read opaque scene depth without a framebuffer feedback loop. The
    // following world batches and post processing use the same depth again.
    GLint program,array,viewport[4],previousTexture;
    glGetIntegerv(GL_CURRENT_PROGRAM,&program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&array);
    glGetIntegerv(GL_VIEWPORT,viewport);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,0,0);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
    glBindTexture(GL_TEXTURE_2D,depthTexture);
    glActiveTexture(GL_TEXTURE0);
    glViewport(area.x,area.y,area.width,area.height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    sky(seconds,0,camera,true);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,previousTexture);
    glActiveTexture(GL_TEXTURE0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depthTexture,0);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    glBindVertexArray(array);
    glUseProgram(program);
}
void Effects::sky(float seconds,float divider,const badlands::Camera &camera,bool mission){
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,clouds);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(plasma);
    glBindVertexArray(vao);
    glUniform1i(glGetUniformLocation(plasma,"mission"),mission);
    glUniform1f(glGetUniformLocation(plasma,"divider"),divider);
    glUniform1i(glGetUniformLocation(plasma,"sceneDepth"),1);
    glUniform1i(glGetUniformLocation(plasma,"atlas"),0);
    glUniform1i(glGetUniformLocation(plasma,"columns"),2);
    glActiveTexture(GL_TEXTURE2);
    GLint prior;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&prior);
    glBindTexture(GL_TEXTURE_2D,columns);
    glUniform1f(glGetUniformLocation(plasma,"t"),seconds);
    glUniform3fv(glGetUniformLocation(plasma,"eye"),1,camera.eye);
    glUniformMatrix3fv(glGetUniformLocation(plasma,"rays"),1,GL_FALSE,camera.rays);
    glUniform2fv(glGetUniformLocation(plasma,"projectionZ"),1,camera.depth);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindTexture(GL_TEXTURE_2D,prior);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,0);
}
void Effects::wave(const Area &area,bool dominion,float age,float x,float y){
    pass(dominion,age,0,x,y,&area);
}
void Effects::shell(const float *matrix,unsigned flags,bool dominion,float age){
    // The game supplies the shell and its animation frame, but no contact
    // coordinate. Start on the upper forward quadrant in shield UV space.
    pass(dominion,age,0,.36f,.48f,nullptr,matrix,flags);
}
void Effects::pass(bool dominion,float seconds,float divider,float hitX,float hitY,const Area *area,
                   const float *matrix,unsigned flags){
    // The mission draws into the scene MRT between Canvas batches. Keep
    // its depth buffer for occlusion and leave the HUD scissor intact.
    GLint program=0,array=0,viewport[4]{};
    if(area||matrix){
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&array);
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(area)glViewport(area->x,area->y,area->width,area->height);
        glEnable(GL_DEPTH_TEST);
    }else glDisable(GL_DEPTH_TEST);
    if(flags&(CullCW|CullCCW)){
        glEnable(GL_CULL_FACE);
        glCullFace(flags&CullCW?GL_BACK:GL_FRONT);
    }else glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE,area||matrix?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
    glUseProgram(shader);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,shields);
    glUniform1i(glGetUniformLocation(shader,"mission"),area||matrix);
    glUniform1f(glGetUniformLocation(shader,"depth"),area?area->depth:.5f);
    glUniform1i(glGetUniformLocation(shader,"atlas"),0);
    glUniform1f(glGetUniformLocation(shader,"t"),seconds);
    glUniform1f(glGetUniformLocation(shader,"divider"),divider);
    glUniform2f(glGetUniformLocation(shader,"hit"),hitX,hitY);
    glUniform1i(glGetUniformLocation(shader,"stage"),matrix?2:1);
    glUniform1i(glGetUniformLocation(shader,"dominion"),dominion);
    if(matrix)glUniformMatrix4fv(glGetUniformLocation(shader,"shell"),1,GL_FALSE,matrix);
    glDrawArrays(GL_TRIANGLES,0,matrix?shellTriangles*3:3);
    glBindTexture(GL_TEXTURE_2D_ARRAY,0);
    if(area||matrix){
        glUseProgram(program);
        glBindVertexArray(array);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    }
}
}
