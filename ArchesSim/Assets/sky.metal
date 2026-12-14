// Baked, world-space sunset.  All sky radiances returned to the caller are
// display-referred sRGB with headroom left in the solar aureole.
static inline float sky_sqr(float v) { return v*v; }
static inline float sky_ramp(float lo, float hi, float v) {
    float f=saturate((v-lo)/(hi-lo));
    return f*f*(3.f-2.f*f);
}
static inline float2 sky_rot(float2 p) {
    return float2(.8*p.x+.6*p.y,.8*p.y-.6*p.x);
}
static inline float4 sky_hash(uint4 n) {
    n^=n>>16; n*=0x7feb352du; n^=n>>15; n*=0x846ca68bu; n^=n>>16;
    return float4(n)*(2.0/4294967296.)-1.;
}
static inline float sky_grid(uint n,float2 f) {
    float4 h=sky_hash(n+uint4(0u,0x9e3779b9u,0x26a9b57bu,0xc4e12f34u));
    float2 t=mix(h.xy,h.zw,f.y);
    return mix(t.x,t.y,f.x);
}
static inline float sky_n(float2 p) {
    uint2 i=as_type<uint2>(int2(floor(p)));
    float2 f=fract(p); f=f*f*(3.-2.*f);
    return sky_grid(i.x*0x9e3779b9u+i.y*0x26a9b57bu,f);
}
static inline float sky_vol(float3 p) {
    uint3 i=as_type<uint3>(int3(floor(p)));
    float3 f=fract(p); f=f*f*(3.-2.*f);
    uint n=i.x*0x9e3779b9u+i.z*0x26a9b57bu+i.y*0x3779b9a1u;
    return mix(sky_grid(n,f.xz),sky_grid(n+0x3779b9a1u,f.xz),f.y);
}
static inline float sky_fbm(float2 p, int octaves) {
    float s=0., w=.53;
    for(int i=0;i<octaves;i++) {
        s+=w*sky_n(p);
        p=sky_rot(p)*2.076+15.676;
        w*=.52;
    }
    return s;
}

// A compact fit to the angular colour gradient of a clear, dry sky.
// Keep the cool, polarised zone opposite the sun and the pinkish dust band
// low in the east. Light around the sun falls off on several angular scales.
static inline float3 sky_clear(float3 rd,float3 sun,float d) {
    float y=max(rd.y,0.);
    float w=sky_ramp(-.4,1.,dot(sun.xz,rd.xz));
    float3 horizon=mix(float3(.954,.812,.759),float3(1.021,.601,.334),w);
    float3 zenith=float3(.112,.286,.478);
    float3 sky=zenith+(float3(.751,.842,.921)-zenith)*exp(-float3(3.23,2.62,1.94)*y);
    sky=mix(sky,horizon,exp(-8.7*y));
    sky+=float3(.05,.022,.012)*exp(-5.1*y)*w;
    // Directional scattering through long paths of warm dust.
    float m=exp(-2.04*d*d-.722*y);
    sky=mix(sky,float3(1.082,.791,.466),float3(.757,.717,.716)*m);
    sky+=float3(.138,.084,.044)*exp(-12.8*d*d);
    sky+=float3(.142,.131,.112)*(.046/(d+.046));
    sky+=float3(.043,.024,.015)*exp(-35.*d);
    float thin=sky_fbm(rd.xz*(2.13/(y+.085)),5);
    float thick=sky_fbm(rd.xz*(.92/(y+.05))+float2(1.68,-5.61),4);
    float dust=(.067*thin+.129*thick)*exp(-4.*y)*sky_ramp(.031,.114,y);
    sky+=float3(1.,.63,.24)*dust;
    return sky;
}

// High, sheared ice filaments seen obliquely. Low frequencies bend the
// streaks together but their fine edges dissolve independently in the wind.
static inline float sky_ice(float3 rd) {
    float2 p=sky_rot(rd.xz/max(rd.y,.04));
    float2 a=p*float2(.64,.95)+float2(7.1,39.7);
    float envelope=sky_fbm(a,5);
    float2 b=p*float2(.83,1.82)+float2(5.,63.);
    float drift=sky_fbm(b*.47,6);
    b.y+=.61*drift;
    float tufts=.107*sky_fbm(b*float2(6.9,8.25)+float2(8.72,3.96),6);
    b+=float2(.38,.35)*float2(sky_fbm(b*1.32,6),sky_fbm(b*1.42+42.,6));
    b.y+=tufts;
    float2 q=b*float2(2.0,5.2);
    float veil=sky_fbm(q*float2(.5,1.4),6);
    float fine=sky_fbm(2.13*q*float2(.65,1.43),5);
    float f=.38*envelope+.44*drift+.34*veil+.145*fine;
    float plume=sky_ramp(.035,.44,f)*sky_ramp(-.25,.04,envelope);
    return (.218*plume+.035*sky_ramp(-.07,.31,envelope))*sky_ramp(.06,.28,rd.y);
}

// A shallow cloud deck above a warm boundary layer. p.y spans [0,1]
// between base and cloud top, one horizontal unit is the cloud-base height.
static inline float sky_density(float3 p, float coarse) {
    // Wind stretches the large banks along the plateau. Local convection
    // shapes the smaller lobes in isotropic coordinates.
    float2 q=float2(.54*p.x+.17*p.z,.86*p.z-.24*p.x);
    float boundary=sky_fbm(q*float2(1.12,1.23)+float2(2.83,15.9),4);
    boundary+=.495*sky_n(q*.44+float2(-2.1,5.1));
    float3 a=float3(p.x,p.y*.171,p.z)*5.41+float3(41.7,0.,21.3);
    a.xz+=float2(.24,-.125)*p.y;
    float warp=.33*sky_vol(a*float3(1.03,.53,.94)+float3(3.7,0.,0.))
              +.073*sky_vol(a*float3(3.94,1.94,3.86)+float3(0.,0.,1.43));
    a+=float3(1.,.21,-.7)*warp;
    float shape=.617*boundary+.195*sky_vol(a);
    shape-=.188+.316*sky_sqr((p.y-.35)*1.54);
    if(shape<-.25) return 0.;
    a=float3(sky_rot(a.xz),a.y).xzy*2.12+13.3;
    shape+=.125*sky_vol(a);
    a=float3(sky_rot(a.xz),a.y).xzy*2.09+5.24;
    shape+=.083*sky_vol(a);
    if(coarse<.5) {
        a=float3(sky_rot(a.xz),a.y).xzy*2.13+3.94;
        shape+=.051*sky_vol(a)+.031*sky_vol(a*2.1+9.7);
    }
    return sky_ramp(-.017,.207,shape)*sky_ramp(.0,.225,p.y);
}

static inline float3 sky_deck(float3 rd,float3 sun,float d,float3 bg) {
    float y=rd.y;
    if(y<.072||d<.022) return bg;
    // Sample along the sightline through the slab. Scale the sample count
    // down at high elevation, where the cloud path is short.
    float thick=.123;
    int count=int(clamp(12.+5.1/y,17.,64.));
    float dh=1./float(count);
    float3 dp=float3(rd.x/y*thick,1.,rd.z/y*thick);
    float3 dl=float3(sun.x,sun.y/thick,sun.z);
    float depth=dh*4.47/y, trans=1.;
    float3 radiance=0.;
    float3 base=float3(.502,.531,.611);
    float3 beam=float3(.529,.404,.241);
    float forward=exp(-3.75*d*d);
    float halo=.25*exp(-26.*d*d)+.206*exp(-5.8*d);
    for(int i=0;i<count;i++) {
        float height=(float(i)+.5)*dh;
        float3 p=float3(rd.x/y,0.,rd.z/y)+dp*height;
        float density=sky_density(p,0.);
        if(density<=.0001) continue;
        // Direct sun transmittance plus soft multiple scattering under
        // neighbouring lobes. Sample the penumbra with a widening interval.
        float shadow=.57*density;
        shadow+=1.13*sky_density(p+.022*dl,1.);
        shadow+=2.13*sky_density(p+.064*dl,1.);
        shadow+=3.28*sky_density(p+.134*dl,1.);
        shadow+=4.17*sky_density(p+.231*dl,1.);
        float light=.58*exp(-shadow)+.42*exp(-shadow*.14);
        float3 c=base+beam*(.87*light+.34*height);
        c+=forward*float3(.128,.014,-.086);
        c+=halo*light*float3(1.,.731,.408);
        float absorb=1.-exp(-density*depth);
        radiance+=trans*absorb*c*c;
        trans*=1.-absorb;
        if(trans<.004) break;
    }
    float haze=sky_ramp(.072,.208,y)*exp(-.065/y)*sky_ramp(.022,.095,d);
    return mix(bg,sqrt(bg*bg*trans+radiance),haze);
}

// La Sal skyline in layer 0, traced in source pixels at 5 px intervals.
// A true silhouette retains both the shaded blue slopes and white snow,
// which are not separable from the original midday sky by luminance alone.
constant uchar sky_laSal[]={
   149,149,150,150,150,150,150,151,151,151,151,151,142,140,140,140,140,140,140,140,
   139,135,133,132,133,134,133,133,133,133,133,133,125,126,126,126,126,126,125,126,
   126,126,126,126,127,127,127,127,128,128,128,129,130,130,129,127,127,128,128,129,
   133,133,133,133,128,125,124,124,123,122,122,122,120,121,118,117,116,116,115,113,
   113,113,114,114,114,114,115,116,115,115,115,115,115,115,115,114,115,115,116,116,
   115,114,116,116,116,115,116,116,116,116,116,115,115,116,116,116,115,115,114,114,
   114,115,116,116,116,116,115,115,115,114,116,115,115,115,114,115,115,116,115,114,
   114,114,114,113,112,112,111,110,109,109,109,109,110,106,101,101,100, 99, 98, 98,
    98, 98, 97, 95, 94, 93, 94, 94, 93, 93, 94, 94, 94, 93, 93, 93, 93, 92, 94, 93,
    91, 89, 86, 82, 82, 77, 77, 75, 72, 70, 67, 64, 62, 61, 60, 59, 58, 58, 57, 55,
    52, 51, 49, 47, 44, 42, 40, 38, 35, 33, 32, 32, 35, 36, 39, 42, 44, 44, 44, 43,
    41, 41, 38, 36, 33, 33, 35, 35, 34, 32, 30, 29, 30, 34, 36, 39, 42, 45, 47, 48,
    48, 48, 46, 45, 43, 42, 41, 39, 38, 35, 34, 35, 37, 39, 41, 41, 41, 41, 40, 40,
    39, 39, 40, 43, 45, 46, 49, 49, 47, 47, 49, 51, 53, 55, 58, 59, 60, 61, 63, 62,
    60, 59, 60, 63, 64, 61, 61, 64, 65, 66, 67, 68, 68, 68, 68, 68, 68, 69, 70, 70,
    70, 73, 73, 71, 70, 69, 69, 69, 69, 71, 73, 74, 76, 79, 79, 79, 80, 81, 80, 78,
    75, 74, 73, 72, 70, 69, 70, 70, 71, 70, 70, 72, 75, 77, 81, 83, 83, 81, 81, 81,
    82, 83, 86, 85, 86, 86, 87, 87, 87, 87, 87, 93, 92, 91, 88, 86, 83, 82, 81, 76,
    74, 70, 68, 66, 64, 63, 60, 60, 61, 60, 61, 63, 65, 68, 71, 74, 78, 80, 81, 79,
    79, 79, 76, 75, 75, 75, 73, 73, 74, 74, 74, 74, 74, 74, 72, 71, 71, 72, 74, 75,
    75, 75, 76, 78, 81, 82, 82, 85, 87, 93, 94, 94, 94, 94, 93, 93, 92, 90, 91, 94,
    94, 91, 91, 91, 90, 90, 90, 89, 87, 85, 83, 82, 78, 76, 73, 71, 70, 70, 68, 68,
    68, 71, 71, 71, 71, 70, 72, 77, 80, 84, 87, 87, 87, 82, 76, 77, 79, 80, 82, 87,
    90, 94, 98, 98, 99,100,103,107,106,106,106,104,102,101, 96, 96, 96, 91, 91, 89,
    91, 92, 92, 92, 92,
};

// Long talus slopes, two uneven benches and a gently tilted caprock.
static inline float sky_table(float bearing,float center,float width,float height,float tilt,float stepHeight) {
    float u=(bearing-center)/width;
    float a=abs(u);
    float slope=.45*sky_ramp(1.21,.32,a)+.24*sky_ramp(.88,.41,a);
    float shoulder=.22*sky_ramp(.58,.536,a)+.09*sky_ramp(.47,.436,a);
    return height*(slope+shoulder)*(1.+tilt*u+stepHeight*sky_ramp(-.54,.07,u));
}

static inline float3 sky_mountains(float3 rd,float3 sun,float3 bg,texture2d_array<float> photos) {
    constexpr sampler photoSam(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    float2 dir=rd.xz/max(.000001,length(rd.xz));
    float az=atan2(dir.x,dir.y), y=rd.y;
    float west=sky_ramp(-.31,1.,dot(dir,sun.xz));
    float2 q=dir*3.757+float2(19.39,-7.38);
    float folds=sky_fbm(q*2.5,8);
    float cliffs=sky_fbm(q*6.5,7);
    float mesa=sky_ramp(.02,.145,sky_fbm(q,4)+.18*folds);
    float ridge=.022+.042*folds+.014*cliffs+.022*mesa+.013*sky_fbm(q*.7,4);
    ridge+=.037*sky_ramp(.43,.68,az)*sky_ramp(1.13,.83,az);
    // The western skyline is a series of broad, overlapping mesas. Work
    // relative to the sun so the formations continue across the azimuth seam.
    float bearing=atan2(dir.x*sun.z-dir.y*sun.x,dot(dir,sun.xz));
    float u=bearing+.033*folds+.029*cliffs;
    float cap=sky_table(u,-.418,.699,.040,.172,.042);
    cap=max(cap,sky_table(u,.225,.408,.034,-.384,-.138));
    cap=max(cap,sky_table(u,-1.02,.263,.031,-.393,.113));
    cap=max(cap,sky_table(u,1.217,.586,.048,.407,-.17));
    cap=max(cap,sky_table(u,.708,.139,.011,-.205,.01));
    float distant=.012+.022*folds+.0085*cliffs+.006*sky_fbm(q*9.,5)+.007*sky_fbm(q*.87,3)+cap;
    ridge=mix(ridge*.82,distant,sky_ramp(1.83,1.12,abs(bearing)));
    float nearRidge=.004+.027*sky_fbm(q*1.7+9.77,7)+.015*cliffs+.010*mesa;
    float2 basinUV=float2(.5+.478*sin(az*3.+.37),.417+.066*sky_ramp(.1,-.075,y)+.007*folds);
    // The broad view in layer 1 contains the real distant valley floor.
    // Only a narrow strip between the sky and the near sandstone is used.
    basinUV.y=clamp(basinUV.y,.421,.483);
    float3 basin=photos.sample(photoSam,basinUV,1u,level(.28)).rgb;
    float gravel=.47*sky_vol(float3(dir*32.,y*241.))
                +.33*sky_vol(float3(dir*118.,y*527.))
                +.22*sky_vol(float3(dir*347.,y*965.));
    float3 farColor=mix(float3(.574,.593,.665),float3(.835,.622,.524),west);
    farColor+=.030*folds+.027*cliffs+.042*gravel+.033*mesa;
    farColor+=.17*(basin.g-.65);
    farColor=mix(farColor,bg,.13+.126*west+.112*sky_ramp(.093,0.,y));
    float3 land=mix(bg,farColor,sky_ramp(ridge+.00061,ridge-.00061,y));

    float x=1090.+az*1590.;
    if(x>0.&&x<2400.) {
        float s=x*.2;
        int j=int(s);
        float crest=800.+mix(float(sky_laSal[j]),float(sky_laSal[j+1]),fract(s));
        // Sink the shoulders behind the adjoining plateau. The close fins in
        // the lower right of the photograph stay below the projected foothills.
        float edge=.098*sky_ramp(458.,0.,x)+.112*sky_ramp(1770.,2440.,x);
        float v=1000.-1570.*(y+edge);
        float farRight=sky_ramp(1740.,1966.,x);
        float limit=1006.-85.*farRight;
        float weight=sky_ramp(crest-1.1,crest+1.1,v);
        weight*=1.-sky_ramp(1730.,2080.,x)*sky_ramp(ridge+.00061,ridge-.00061,y);
        if(weight>0.&&v>=limit) {
            land=mix(land,farColor,weight);
        } else if(weight>0.) {
            float2 uv=(float2(x,max(v,crest+1.5))+.5)/float2(2560.,1920.);
            float3 texel=photos.sample(photoSam,uv,0u,level(.04)).rgb;
            // Warm illuminated snow and retain the cool light in the gullies.
            float grey=dot(texel,float3(.40,.47,.13));
            float ice=sky_ramp(.512,.812,grey+.155*(texel.r-texel.b));
            float3 rock=float3(.483,.517,.608)+float3(.76,.64,.58)*(grey-.452);
            float3 snow=float3(.957,.832,.731)+float3(.75,.69,.64)*(grey-.782);
            float3 alpenglow=mix(rock,snow,ice);
            alpenglow+=.19*(texel-grey);
            alpenglow=mix(alpenglow,farColor,.22*sky_ramp(875.,1000.,v));
            land=mix(land,mix(farColor,alpenglow,sky_ramp(limit,limit-26.,v)),weight);
        }
    }
    float3 rim=mix(float3(.479,.479,.542),float3(.668,.482,.427),west);
    rim+=.033*cliffs+.026*folds+.063*gravel;
    rim+=.57*(basin-float3(.651,.641,.658));
    float depth=sky_ramp(.019,-.068,y);
    rim+=depth*float3(.066,.010,-.023);
    return mix(land,rim,sky_ramp(nearRidge+.00076,nearRidge-.00076,y));
}

float3 sunsetSky(float3 rd,float3 sun,texture2d_array<float> photos) {
    float d=length(rd-sun);
    float3 c=sky_clear(rd,sun,d);
    if(rd.y>.038) {
        float ice=sky_ice(rd);
        float3 silk=mix(float3(.989,.914,.856),float3(1.139,.917,.696),exp(-2.3*d*d));
        c=mix(c,silk,ice);
        c=sky_deck(rd,sun,d,c);
        // Resolve the photosphere independently from the atmospheric glow.
        // The edge spans about 1.6 texels at 8192 px around the horizon.
        c+=float3(.259,.178,.162)*exp(-23.*d);
        float disc=sky_ramp(.00662,.00538,d);
        float limb=.871+.129*sqrt(saturate(1.-sky_sqr(d/.006)));
        c=mix(c,float3(3.50,3.38,3.04)*limb,disc);
    }
    if(rd.y<.122) c=sky_mountains(rd,sun,c,photos);
    return c;
}

