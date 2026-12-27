// The primary light casts a shadow. A zero range denotes a distant light.
// Point lights use Legacy's linear attenuation after the falloff start.
struct LegacyLights {
    int count;
    vec4 at[8];        // xyz direction or position, w range
    vec4 radiance[8];  // rgb intensity, w falloff start
};

float legacyVisibility(sampler2DShadow depth, vec3 clip, float facing) {
    vec2 st=clip.xy*.5+.5;
    if(any(greaterThan(abs(clip.xy),vec2(.997))) || clip.z<=0. || clip.z>=1.)return 1.;
    float texel=1./float(textureSize(depth,0).x);
    float z=clip.z-texel*(.72+1.5*(1.-max(0.,facing)));
    float visibility=0.;
    for(int y=0;y<2;++y)for(int x=0;x<2;++x)
        visibility+=.25*texture(depth,vec3(st+(vec2(x,y)-.5)*texel*1.32,z));
    return visibility;
}

vec3 legacyShade(sampler2D maps, vec3 tex, vec3 position, vec3 normalDir,
                 LegacyLights lights, vec3 eyeDir, float visibility, out vec3 emission, out vec3 halo) {
    vec2 uv = tex.xy;
    float slot = floor(tex.z+.5);
    vec2 base = vec2(mod(slot,2.), floor(slot*.5))*.25;
    vec2 pixel = .5/vec2(textureSize(maps,0));
    vec2 st = base + clamp(fract(uv)*.25, pixel, vec2(.25)-pixel);
    vec2 dx = dFdx(uv), dy = dFdy(uv);
    vec3 p = dFdx(position), q = dFdy(position);
    vec3 n = normalize(normalDir);
    vec3 t = p*dy.y-q*dx.y;
    vec3 b = q*dx.x-p*dy.x;
    float det = dx.x*dy.y-dx.y*dy.x;
    vec4 paint = textureGrad(maps, st, dx*.25, dy*.25);
    vec3 diffuse=paint.rgb;
    vec3 bump = textureGrad(maps, st+vec2(.5,0), dx*.25, dy*.25).rgb*2.-1.;
    vec3 spec = textureGrad(maps, st+vec2(0,.5), dx*.25, dy*.25).rgb;
    halo = textureGrad(maps, st+.5, dx*.25, dy*.25).rgb;
    t -= n*dot(n,t);
    if(abs(det)>1e-14 && dot(t,t)>1e-24) {
        t = normalize(t)*sign(det);
        vec3 crossDir = cross(n,t);
        b = crossDir*sign(dot(crossDir,b)*det);
        n = normalize(mat3(t,b,n)*bump);
    }
    vec3 ambient=vec3(.14,.155,.19), albedo=vec3(1.);
    float shininess=10.;
    // Old RPL1 atlases have no coefficient table.
    if(textureSize(maps,0).x==4096){
        ivec2 table=ivec2(1024+int(slot)*3,1024);
        ambient+=texelFetch(maps,table,0).rgb;
        albedo=texelFetch(maps,table+ivec2(1,0),0).rgb;
        vec4 material=texelFetch(maps,table+ivec2(2,0),0);
        spec*=material.rgb;
        shininess=max(1.,round(material.a*255.));
    }
    vec3 color=vec3(0);
    for(int i=0;i<lights.count;++i){
        vec4 source=lights.at[i], lamp=lights.radiance[i];
        vec3 delta=source.xyz-(source.w>0.?position:vec3(0));
        float distanceToLight=length(delta);
        vec3 l=delta/max(distanceToLight,1e-6);
        float strength=source.w>0.?clamp(1.-(distanceToLight-lamp.w)/source.w,0.,1.):1.;
        if(i==0)strength*=visibility;
        float nl=max(0.,dot(n,l))*strength;
        vec3 h=l+eyeDir;
        float nh=nl>0.?clamp(dot(n,h)/max(length(h),1e-6),0.,1.)*strength:0.;
        color+=diffuse*min(vec3(1.),albedo*lamp.rgb*nl+(i==0?ambient:vec3(0.)));
        color+=spec*lamp.rgb*pow(nh,shininess);
    }
    // Roll off intense reflections before the LDR target clips individual channels.
    float peak=max(color.r,max(color.g,color.b));
    if(peak>.7)color*=(1.-.3*exp(-((peak-.7)/.3)))/peak;
    // SelfIllumination blends the diffuse map by its authored alpha.
    // The separate low-resolution glow map only feeds the optical pass.
    bool retail=textureSize(maps,0).x==4096;
    emission=retail?diffuse*paint.a:halo;
    return retail?color*(1.-paint.a):color;
}
