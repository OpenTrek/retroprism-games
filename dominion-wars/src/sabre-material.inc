R"sabre(
#ifdef BLENDER_HULL
uniform vec3 origin;
uniform vec4 rows[4];

// Each Blender hull uses one sheet. Its specular channel controls both roughness
// and metal coverage in Blender. Constant UVs identify flat swatches.
vec3 blenderShade(vec3 v, float visibility, out vec3 emission, out vec3 halo) {
    vec2 st=uv.xy*.25;
    vec4 paint=texture(maps,st);
    vec3 bump=texture(maps,st+vec2(.5,0.)).rgb*2.-1.;
    float polish=texture(maps,st+vec2(0.,.5)).r;
    vec3 glow=texture(maps,st+.5).rgb;
    vec3 base=pow(paint.rgb,vec3(2.22));
    float rough=mix(.59,.252,polish);
    float metal=.68*polish;
    vec3 f0=mix(vec3(.04),base,metal);
    vec3 n=normalize(norm);
    vec2 dx=dFdx(st), dy=dFdy(st);
    vec3 p=dFdx(pos), q=dFdy(pos);
    float det=dx.x*dy.y-dx.y*dy.x;
    vec3 t=p*dy.y-q*dx.y;
    t-=n*dot(n,t);
    if(abs(det)>1e-14 && dot(t,t)>1e-24){
        t=normalize(t)*sign(det);
        vec3 b=cross(n,t);
        b*=sign(dot(b,q*dx.x-p*dy.x)*det);
        n=normalize(n+.72*(t*bump.x+b*bump.y));
    }

    // Keep the mission colour on the key light. The camera fill and the
    // reflected sky are cooler, including when the primary light is behind us.
    float nv=clamp(dot(n,v),0.,1.);
    vec3 r=reflect(-v,n);
    vec3 sky=mix(vec3(.09,.12,.18),vec3(.47,.54,.67),.5+.5*n.y);
    vec3 color=base*sky*(1.-.5*metal);
    vec3 fresnel=f0+(1.-f0)*pow(1.-nv,5.);
    // Broad back light and a narrow reflection of the mission horizon.
    // The reflected band spreads out on brushed panels and follows the bevels.
    float rim=pow(max(dot(r,normalize(vec3(-.34,.53,-.78))),0.),mix(22.,5.,rough));
    float horizon=dot(r,normalize(vec3(.32,1.,.14)))-.23;
    float band=exp(-horizon*horizon/(.12*rough*rough+.002));
    color+=fresnel*(sky*.35+vec3(.69,.83,1.)*rim*2.4+
                    mix(vec3(1.),tint,.55)*band*polish*2.1)*(1.-.55*rough);
    color+=base*vec3(.31,.36,.44)*max(dot(n,normalize(vec3(-.64,.46,.61))),0.);

    // GGX highlights for the sun, fill and nearby weapon flashes.
    float a2=rough*rough*rough*rough;
    float k=(rough+1.)*(rough+1.)*.125;
    for(int i=0;i<lights.count;++i){
        vec4 source=lights.at[i], lamp=lights.radiance[i];
        vec3 delta=source.xyz-(source.w>0.?pos:vec3(0.));
        float distanceToLight=length(delta);
        vec3 l=delta/max(distanceToLight,1e-6);
        float nl=max(dot(n,l),0.);
        if(nl<=0.)continue;
        vec3 light=lamp.rgb;
        if(i==0)light*=visibility*mix(vec3(1.),tint,.62);
        if(source.w>0.)light*=clamp(1.-(distanceToLight-lamp.w)/source.w,0.,1.);
        vec3 h=normalize(l+v);
        float nh=clamp(dot(n,h),0.,1.);
        float d=1.+nh*nh*(a2-1.);
        vec3 f=f0+(1.-f0)*pow(1.-clamp(dot(h,v),0.,1.),5.);
        vec3 spec=f*a2/(4.*d*d*mix(nv,1.,k)*mix(nl,1.,k));
        color+=light*nl*(base*(1.-metal)+spec);
    }

    // Closest glowing grille in normalized BOLT hull space.
    // The Cardassian emitters cast amber light. The other hulls use blue warp light.
    vec3 local=(localPoint-origin)/hullRadius;
#if defined(JEMHADAR_FIGHTER) || defined(JEMHADAR_WARSHIP) || defined(JEMHADAR_STRIKE)
    const vec3 spillColor=vec3(.69,.21,1.);
#elif defined(GALOR) || defined(HIDEKI)
    const vec3 spillColor=vec3(1.,.37,.045);
#else
    const vec3 spillColor=vec3(.12,.48,1.);
#endif
#ifdef FREIGHTER
    vec3 grille=vec3(sign(local.x)*.193,.088,clamp(local.z,-.93,-.55));
#elif defined(JEMHADAR_STRIKE)
    vec3 wing=vec3(sign(local.x)*.82,-.18,clamp(local.z,-.48,.49));
    vec3 drive=vec3(clamp(local.x,-.2,.2),.14,-.86);
    vec3 grille=distance(local,drive)<distance(local,wing)?drive:wing;
#elif defined(JEMHADAR_WARSHIP)
    vec3 wing=vec3(sign(local.x)*.77,-.20,clamp(local.z,-.23,.55));
    vec3 pod=vec3(sign(local.x)*.32,.17,clamp(local.z,-.82,-.34));
    vec3 grille=distance(local,pod)<distance(local,wing)?pod:wing;
#elif defined(JEMHADAR_FIGHTER)
    vec3 core=vec3(0.,-.09,clamp(local.z,-.45,.08));
    vec3 wing=vec3(sign(local.x)*.88,-.13,clamp(local.z,-.29,.28));
    vec3 grille=distance(local,core)<distance(local,wing)?core:wing;
#elif defined(HIDEKI)
    // Hideki faces -Y. Its lateral arrays run aft of the reactor.
    vec3 bow=vec3(0.,-.999,-.085);
    vec3 side=vec3(sign(local.x)*.269,clamp(local.y,.10,.35),-.02);
    vec3 grille=distance(local,bow)<distance(local,side)?bow:side;
#elif defined(GALOR)
    vec3 bow=vec3(clamp(local.x,-.06,.06),-.022,.84);
    vec3 wing=vec3(sign(local.x)*clamp(abs(local.x),.29,.44),-.021,.21);
    vec3 grille=distance(local,bow)<distance(local,wing)?bow:wing;
#elif defined(STEAMRUNNER)
    vec3 grille=vec3(sign(local.x)*.46,clamp(local.y,.21,.73),.11);
#elif defined(ACHILLES)
    vec3 grille=vec3(sign(local.x)*.30,-.047,clamp(local.z,-.86,-.56));
#else
    vec3 grille=vec3(sign(local.x)*.645,clamp(local.y,-.63,.025),-.036);
#endif
    vec3 offset=grille-local;
    float dist=length(offset);
    vec3 ray=vec3(dot(normalize(rows[0].xyz),offset),dot(normalize(rows[1].xyz),offset),
                  -dot(normalize(rows[3].xyz),offset))/max(dist,1e-5);
    float spill=1.-smoothstep(.02,.22,dist);
    float glint=pow(max(dot(r,ray),0.),mix(20.,4.,rough));
    color+=spillColor*spill*(base*max(dot(n,ray),0.)+1.5*fresnel*glint);

    // Separate the luminous glass from the reflected light so damage can
    // extinguish windows without brightening the surrounding hull.
    // Low-alpha pools illuminate the registry. Preserve the painted letters
    // under them, reserving high emission for the glass itself.
    float glass=smoothstep(.62,.92,paint.a);
    vec3 lit=mix(glow,base,.45)*paint.a*mix(.42,4.25,glass);
    // Blue-hot coils have a pale core and a saturated halo. Use the glow
    // texture rather than screen coordinates so this also works from aft.
    float blue=max(0.,glow.b-glow.r)*glass;
    halo=glow*mix(.16,.75,glass);
    emission=sqrt(lit/(1.+lit))+vec3(.36,.18,.24)*blue;
    color*=1.-paint.a*glass;
    return sqrt(color/(1.+color));
}
#endif
)sabre"
