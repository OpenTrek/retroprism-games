#include "effects-preview.hpp"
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
constexpr auto fragment=R"GLSL(
in vec2 uv;
layout(location=0) out vec4 pixel;
layout(location=1) out vec4 glow;
layout(location=2) out vec4 selected;
uniform float aspect;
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
// Sample a rotating column through its thickness. The angle of each
// filament follows the winding flow up to the flared cloud deck.
vec3 vortex(vec3 sky,vec2 p,float seed,float width){
    float y=p.y;
    float drift=sin(7.*y+seed+t*.6)*.037+sin(15.*y-t*.75+seed)*.015;
    float cap=smoothstep(.21,.46,abs(y));
    float r=width*(.72+cap*1.7+.16*sin(y*17.+t+seed));
    float x=(p.x-drift)/r;
    if(abs(x)>1.65)return sky;
    vec3 light=vec3(0.);
    float trans=1.;
    for(int i=0;i<12;++i){
        float z=1.3-(float(i)+.5)*.215;
        float radius=length(vec2(x,z));
        float a=atan(z,x)+y*12.-t*1.7+seed;
        vec2 spin=vec2(cos(a),sin(a))*radius;
        vec2 field=spin*2.6+vec2(seed,y*6.-t*.82);
        float turbulence=noise(field)*.58+noise(field*2.7)*.29+noise(field*6.7)*.13;
        float wall=radius+.85*(turbulence-.5);
        float density=smoothstep(.16,.86,turbulence)*(1.-smoothstep(.72,1.21,wall));
        float strands=pow(.5+.5*cos(a*5.+9.*turbulence),3.);
        float glow=density*(.9+1.2*strands+cap);
        light+=trans*glow*mix(vec3(.94,.23,.045),vec3(1.,.86,.43),turbulence)*.45;
        trans*=exp(-density*.39);
    }
    return sky*trans+light;
}
vec3 badlands(bool hd){
    vec2 p=(uv-.5)*vec2(aspect,1.);
    if(mission)p+=hit;
    float h=abs(p.y);
    vec2 q=vec2(p.x*.64,.93)/(h+.17);
    vec2 plane=.39*q+vec2(.014*t,.09*t);
    if(p.y<0.)plane+=vec2(.37,.63);
    plane+=vec2(.5,.08);
    vec3 deck=layer(plane,2.);
    vec3 cloud=layer(.52*plane+vec2(.02*t,0.),0.);
    vec3 band=layer(vec2(.5+.42*p.x+.04*sin(.12*t),.5-p.y*.83),1.);
    vec3 wisp=layer(vec2(.5+(p.x-.32)*1.7,.5-p.y),3.);
    if(!hd)return vec3(.11,.03,.012)+band*.78+(.54*deck+.67*cloud)*smoothstep(.0,.24,h)+wisp*.32;
    vec2 field=plane*4.2+vec2(.08*sin(5.*p.x+t*.19),.03*t);
    // Break up the repeated archive cloud planes with a drifting flow.
    field+=vec2(noise(field*1.6+t*.12),noise(field*1.3-t*.08))*.58;
    float wind=fbm(field+vec2(0.,-.06*t));
    float depth=fbm(field*1.8+wind*2.4);
    float density=smoothstep(.3,.87,.53*wind+.47*depth+.15*deck.r);
    vec3 sky=mix(vec3(.09,.019,.024),vec3(1.10,.26,.06),density);
    sky+=deck*depth*.49+cloud*.17+band*.3+wisp*.14;
    sky*=mix(.46,1.24,smoothstep(.18,.73,depth));
    sky*=1.-.43*smoothstep(.25,.5,h);
    sky=mix(sky,vec3(1.9,.55,.16),exp(-h*13.)*(.82+.18*wind));
    sky+=vec3(1.5,1.26,.68)*exp(-h*83.)*(.66+.34*wind);
    sky=vortex(sky,p-vec2(-.31,.08),1.7,.051);
    sky=vortex(sky,p-vec2(.45,-.04),4.3,.104);
    sky=vortex(sky,p-vec2(-.75,.0),7.9,.12);
    if(mission)return .83*(1.-exp(-sky*vec3(1.17,.99,.86)));
    return 1.-exp(-sky*1.32);
}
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
    pixel=vec4(stage==0?badlands(hd):impact(hd),1.);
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
    shader=context.program(vertex,fragment);
    glGenVertexArrays(1,&vao);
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
    glDeleteTextures(1,&clouds);
    glDeleteTextures(1,&shields);
    glDeleteVertexArrays(1,&vao);
    glDeleteProgram(shader);
}
void Effects::draw(Canvas &canvas,bool shield,bool dominion,float seconds,float divider,float hitX,float hitY){
    if(shield){
        canvas.begin(points.data(),points.size(),1144,700);
        unsigned offset=0;
        for(auto &part:parts){
            canvas.draw(offset,part.triangles.size(),textures.at(part.image),Depth|WriteDepth|Mipmapped|Linear);
            offset+=part.triangles.size();
        }
    }
    pass(shield,dominion,seconds,divider,hitX,hitY,nullptr);
}
void Effects::storm(const Area &area,float seconds,float pan,float tilt){
    pass(false,false,seconds,0,pan,tilt,&area);
}
void Effects::wave(const Area &area,bool dominion,float age,float x,float y){
    pass(true,dominion,age,0,x,y,&area);
}
void Effects::shell(const float *matrix,unsigned flags,bool dominion,float age){
    // The game supplies the shell and its animation frame, but no contact
    // coordinate. Start on the upper forward quadrant in shield UV space.
    pass(true,dominion,age,0,.36f,.48f,nullptr,matrix,flags);
}
void Effects::pass(bool shield,bool dominion,float seconds,float divider,float hitX,float hitY,const Area *area,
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
    if(shield){glEnable(GL_BLEND);glBlendFunc(GL_ONE,area||matrix?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);}
    else glDisable(GL_BLEND);
    glUseProgram(shader);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,shield?shields:clouds);
    glUniform1i(glGetUniformLocation(shader,"mission"),area||matrix);
    glUniform1f(glGetUniformLocation(shader,"depth"),area?area->depth:.5f);
    glUniform1f(glGetUniformLocation(shader,"aspect"),area?float(area->width)/area->height:1144.f/700);
    glUniform1i(glGetUniformLocation(shader,"atlas"),0);
    glUniform1f(glGetUniformLocation(shader,"t"),seconds);
    glUniform1f(glGetUniformLocation(shader,"divider"),divider);
    glUniform2f(glGetUniformLocation(shader,"hit"),hitX,hitY);
    glUniform1i(glGetUniformLocation(shader,"stage"),matrix?2:shield);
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
