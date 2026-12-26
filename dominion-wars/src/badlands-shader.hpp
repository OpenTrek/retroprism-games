#pragma once
namespace badlands {
constexpr char fragment[]=R"GLSL(
uniform vec3 eye;
uniform mat3 rays;
uniform vec2 projectionZ;
uniform sampler2D sceneDepth,columns;

// Only the flow inside a column evolves. Its center, width and phase are
// functions of the map cell, shared by all views of that part of the map.
vec3 stormSky(vec3 direction,bool hd){
    float h=abs(direction.y);
    float side=direction.y>=0.?1.:-1.;
    float distanceToDeck=clamp((11000.-side*eye.y)/max(h,.001),0.,240000.);
    vec2 plane=(eye.xz+direction.xz*distanceToDeck)/48000.;
    plane+=vec2(t*.004,t*.009)+side*vec2(.32,.18);
    vec3 deck=textureLod(atlas,vec3(plane,2.),0.).rgb;
    vec3 cloud=textureLod(atlas,vec3(plane*.53,0.),0.).rgb;
    if(!hd){
        vec2 st=vec2(atan(direction.x,direction.z)/6.2831853,.5-direction.y);
        vec3 band=textureLod(atlas,vec3(st,1.),0.).rgb;
        vec3 wisp=textureLod(atlas,vec3(st,3.),0.).rgb;
        return vec3(.11,.03,.012)+band*.78+(.54*deck+.67*cloud)*smoothstep(.0,.24,h)+wisp*.32;
    }
    vec2 field=plane*4.3;
    field+=vec2(noise(field*1.6+t*.12),noise(field*1.3-t*.08))*.58;
    float wind=fbm(field);
    float density=fbm(field*1.8+wind*2.4);
    float mass=smoothstep(.3,.87,.53*wind+.47*density+.15*deck.r);
    vec3 sky=mix(vec3(.09,.019,.024),vec3(1.1,.26,.06),mass);
    sky+=deck*density*.49+cloud*.22;
    sky*=mix(.46,1.18,smoothstep(.18,.73,density));
    sky*=1.-.35*smoothstep(.22,.68,h);
    // Distant cloud decks dissolve into haze before the horizon.
    float haze=fbm(direction.xz*7.+direction.y*38.+vec2(0.,.018*t));
    sky=mix(vec3(.83,.23,.052)*(.57+.8*haze),sky,smoothstep(.025,.11,h));
    sky=mix(sky,vec3(1.7,.5,.12),exp(-h*18.));
    sky+=vec3(1.5,1.26,.68)*exp(-h*115.);
    return .83*(1.-exp(-sky*vec3(1.17,.99,.86)));
}

// Intersect a finite vertical cylinder, then integrate its turbulent core
// front-to-back. All distances here are in units of one map cell.
void column(inout vec4 fog,vec3 origin,vec3 dir,vec2 cell,float limit){
    vec4 shape=texelFetch(columns,ivec2(mod(cell,vec2(textureSize(columns,0)))),0);
    float seed=shape.z;
    vec2 center=cell+shape.xy;
    vec2 delta=origin.xz-center;
    float width=.031+.036*seed;
    float radius=width*2.8+.057;
    float a=dot(dir.xz,dir.xz);
    float b=dot(delta,dir.xz);
    float c=dot(delta,delta)-radius*radius;
    float disc=b*b-a*c;
    if(disc<0.)return;
    float lo=0.,hi=limit;
    if(a>.000001){
        float extent=sqrt(disc);
        lo=max(lo,(-b-extent)/a);
        hi=min(hi,(-b+extent)/a);
    }else if(c>0.)return;
    float height=shape.w;
    if(abs(dir.y)>.00001){
        vec2 ends=(vec2(-height,height)-origin.y)/dir.y;
        lo=max(lo,min(ends.x,ends.y));
        hi=min(hi,max(ends.x,ends.y));
    }else if(abs(origin.y)>height)return;
    if(hi<=lo)return;
    float stepSize=(hi-lo)/16.;
    float phase=seed*31.;
    for(int j=0;j<16;j++){
        float distance=lo+(float(j)+.5)*stepSize;
        vec3 p=origin+dir*distance;
        float y=p.y/height;
        float cap=smoothstep(.3+.2*seed,1.,abs(y));
        vec2 drift=vec2(sin(y*4.+phase),cos(y*5.-phase))*.017;
        drift+=y*vec2(cos(phase),sin(phase))*.032;
        vec2 q=(p.xz-center-drift)/(width*(.78+1.24*cap));
        float r=length(q);
        if(r>1.38)continue;
        float angle=y*(4.+seed*3.)-t*(1.2+.9*seed)+phase;
        vec2 f=mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*q*2.6+vec2(phase,y*3.-t*.82);
        float flow=noise(f)*.58+noise(f*2.7)*.29+noise(f*6.7)*.13;
        float wall=r+.78*(flow-.5);
        float density=smoothstep(.15,.86,flow)*(1.-smoothstep(.69,1.12,wall));
        density*=1.-smoothstep(.85,1.,abs(y));
        density*=1.-smoothstep(2.2,3.4,distance);
        float threads=.5+.5*cos((atan(q.y,q.x)+angle)*5.+9.*flow);
        float opacity=1.-exp(-density*stepSize*1.9/width);
        vec3 light=mix(vec3(.92,.23,.04),vec3(1.,.84,.4),flow);
        light*=.94+threads*threads*threads*.62+cap*.24;
        fog.rgb+=(1.-fog.a)*opacity*light;
        fog.a+=(1.-fog.a)*opacity;
    }
}

vec4 worldStorm(){
    vec3 ray=rays*vec3(uv*2.-1.,1.);
    float z=mission?texelFetch(sceneDepth,ivec2(gl_FragCoord.xy),0).r:1.;
    vec3 dir=normalize(ray);
    if(uv.x<divider)return vec4(stormSky(dir,false),1.);
    const float cellSize=32000.;
    vec3 origin=eye/cellSize;
    float limit=3.4;
    if(z<1.)limit=min(limit,length(ray)*projectionZ.y/(z-projectionZ.x)/cellSize);
    vec4 fog=vec4(0.);
    // Traverse only the cells along this ray. A column fits wholly inside
    // its cell, so this also gives stable ordering across camera rotations.
    vec2 cell=floor(origin.xz);
    vec2 stepDir=sign(dir.xz);
    vec2 stride=1./max(abs(dir.xz),vec2(.000001));
    vec2 next=(.5+stepDir*(cell+.5-origin.xz))*stride;
    for(int i=0;i<7;i++){
        column(fog,origin,dir,cell,limit);
        if(min(next.x,next.y)>=limit||fog.a>.99)break;
        if(next.x<next.y){cell.x+=stepDir.x;next.x+=stride.x;}
        else {cell.y+=stepDir.y;next.y+=stride.y;}
    }
    // The retail sky also contains distant, opaque rectangular star
    // sprites. Hide those backdrops while retaining nearer moons and ships.
    float sky=smoothstep(.99945,.9997,z);
    if(sky>0.){
        fog.rgb+=(1.-fog.a)*sky*stormSky(dir,true);
        fog.a+=(1.-fog.a)*sky;
    }
    return fog;
}
void main(){
    pixel=worldStorm();
    glow=vec4(0.);
    selected=vec4(0.);
}
)GLSL";
}
