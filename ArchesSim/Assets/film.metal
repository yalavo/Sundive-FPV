#include <metal_stdlib>
using namespace metal;
// SKY_SOURCE
struct Cam {packed_float3 o,f,r,u;};
struct U { Cam c,past,next,light;float time,k;int w,h;float lx,ly,ld,passes;};
struct Vertex {packed_float3 p,n;uint col;float ao;};
struct Interp {
 float4 pos [[position]];
 float3 p;float3 n;float ao; float3 color;
 uint tag [[flat]];
};
float ramp(float a,float b,float x){float v=saturate((x-a)/(b-a));return v*v*(3.-2.*v);}
float sq(float x){return x*x;}
float rnd(uint n){n ^= n >> 16; n*=0x7feb352du; n^=n>>15; n*=0x846ca68bu;n^=n>>16;return float(n)*2.32830643654e-10;}
float noise(float3 p){return sky_vol(p);}
float noise2(float2 p){return sky_n(p);}
float fb(float3 p){
 return noise(p)*.55+noise(p*2.079+59.3)*.262+noise(p*4.13+77.2)*.135+noise(p*8.463+31.)*.065;
}
float3 skyRay(float2 uv,constant U& u){
 float2 p=(uv-.5)*float2(1.,-float(u.h)/u.w)*u.k;
 float r2=dot(p,p);
 return ((1.-r2)*float3(u.c.f)+2.*(p.x*float3(u.c.r)+p.y*float3(u.c.u)))/(1.+r2);
}
float2 projection(float3 ray,constant Cam &c,float k){
 return float2(dot(ray,float3(c.r)),-dot(ray,float3(c.u)))*float2(1.,1.77777778)/(k*max(.001,length(ray)+dot(ray,float3(c.f))));
}
kernel void atmosphere(texture2d_array<float> photos [[texture(0)]],texture2d<half,access::write> out [[texture(1)]],constant U&u [[buffer(0)]],uint2 gid [[thread_position_in_grid]]){
 float2 ang=((float2(gid)+.5)/float2(out.get_width(),out.get_height())-.5)*float2(6.28318531,-3.14159265);
 float3 dir=float3(sin(ang.x)*cos(ang.y),sin(ang.y),cos(ang.x)*cos(ang.y));
 out.write(half4(half3(sunsetSky(dir,float3(u.light.f),photos)),1.h),gid);
}
float3 toLight(float3 v,constant U&u) {
 return float3(dot(v,float3(u.light.r)),dot(v,float3(u.light.u)),dot(v,float3(u.light.f)));
}
vertex float4 sunview(device const Vertex *vt [[buffer(0)]],constant U&u [[buffer(1)]],uint id [[vertex_id]]){
 float3 v=toLight(float3(vt[id].p)-float3(u.light.o),u);
 return float4(v.x/u.lx,v.y/u.ly,.5+.5*v.z/u.ld,1.);
}
constexpr sampler shadeSam(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
kernel void visibility(constant U&u [[buffer(0)]],device Vertex *vt [[buffer(1)]],depth2d<float> shadow [[texture(0)]],uint id [[thread_position_in_grid]]){
 float3 n=vt[id].n;
 float3 p=float3(vt[id].p)+n*.205;
 float3 v=toLight(p-float3(u.light.o),u);
 float2 uv=.5+float2(.5*v.x/u.lx,-.5*v.y/u.ly);
 float f=shadow.sample_compare(shadeSam,uv,.5+.5*(v.z+.045)/u.ld,level(0.));
 float a=max(0.,dot(n,float3(u.light.f)));
 if(any(abs(uv-.5)>.49))f=.86;
 vt[id].ao+=4.*a*f/u.passes;
}
vertex Interp lens(device const Vertex *vt [[buffer(0)]],constant U&u [[buffer(1)]],uint id [[vertex_id]]){
 Vertex v=vt[id];Interp o;
 float3 d=float3(v.p)-float3(u.c.o);
 float z=dot(d,float3(u.c.f));float w=min(z*6.4,length(d)+z);
 float2 q=float2(dot(d,float3(u.c.r)),dot(d,float3(u.c.u)));
 o.pos=float4(q*float2(2.,3.55555556)/u.k,.1,w);
 o.p=v.p;o.n=v.n;o.tag=v.col>>24;
 o.color=float3(v.col&255u,(v.col>>8)&255u,(v.col>>16)&255u)/255.;
 o.ao=v.ao;return o;
}
float pcf(depth2d<float> tex,float3 proj,float2 box,float dz){
 float2 uv=.5+float2(.5,-.5)*proj.xy/box;
 float2 px=1./float2(tex.get_width(),tex.get_height());
 float depth=.5+.5*(proj.z+dz)/4100.;
 float a=tex.sample_compare(shadeSam,uv+px*float2(.61,.31),depth,level(0.));
 float b=tex.sample_compare(shadeSam,uv+px*float2(-.31,.61),depth,level(0.));
 float c=tex.sample_compare(shadeSam,uv+px*float2(-.61,-.31),depth,level(0.));
 float d=tex.sample_compare(shadeSam,uv+px*float2(.31,-.61),depth,level(0.));
 return .25*(a+b+c+d);
}
constexpr sampler matSam(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
float2 repeatTile(float2 p){return 1.-abs(fract(p*.5)*2.-1.);}
float3 stone(texture2d_array<float> photos,float2 u,float2 v0,float2 v1,uint id,float lod) {
 return photos.sample(matSam,mix(v0,v1,repeatTile(u)),id,level(lod)).rgb;
}
float4 sampleRock(texture2d_array<float> photos,float2 q,float lod) {
 // Use different spatial scales to keep joints and grains independent.
 float3 a=stone(photos,q/float2(21.,16.)+.08,float2(.681,.419),float2(.996,.764),3u,lod+.58);
 float3 b=stone(photos,q/float2(7.47,4.58)+.29,float2(.706,.474),float2(.953,.682),3u,lod+.34);b.r=.4+clamp(b.g-.565,-.104,.19);
 float3 c=stone(photos,q/float2(2.38,1.77)+.76,float2(.416,.804),float2(.588,.978),2u,lod+2.);
 float striation=(max(a.g,.383)-.563)*.51+(b.r-.40)*.41+(c.g-.68)*.81;
 float diffuse=(max(a.g,.389)-.56)*.42+(b.r-.4)*.66+(c.g-.68)*.5;
 return float4(diffuse,striation,a.r-a.g-.245,c.g-.68);
}
// Scale changes across the joint keep the weathering from following one grid.
float fissures(float3 p,float softness){
 float3 s=floor(p), f=fract(p); float a=8.,b=10.;
 for(int k=-1;k<=1;++k)for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){
  float3 g=float3(i,k,j);uint3 id=as_type<uint3>(int3(s+g));
  uint key=id.x*0x84ad2b21u+id.y*0x58b64b67u+id.z*0x27a14b27u;
  float3 v=g+.5+.38*sky_hash(key+uint4(1u,9u,523u,44u)).xyz-f;
  float q=dot(v,v);
  b=min(b,max(q,a));a=min(q,a);
 }
 float t=sqrt(b)-sqrt(a);
 return ramp(softness,.0,t);
}
float3 sandstonePatina(float3 p,float3 n,float scale,float bed,float blotch,float level1,float level2,uint tag,thread float& bump){
 float exposure=ramp(.09,.012,scale);
 float3 s=float3(p.x,bed,p.z);
 float fleck=noise(s*4.12);
 float pat=fb(s*float3(1.75,3.62,1.75));
 float mottling=fb(p*17.26)+.4*noise(p*43.2)*exposure;
 float joint=fissures(s*float3(.265,.231,.276)+.042*pat+.03*fleck+.01*mottling+blotch*.24,.023);
 float fracture=ramp(.08,.65,fb(s*.332+31.5)+.7*blotch)*joint;
 float seam=bed+.056*pat+.016*mottling;
 float bedding=noise(float3(.57*s.x,seam*5.7,.53*s.z));
 float fold=noise(float3(.17*s.x,seam*1.26+23.9,.17*s.z))+.045*pat;
 float lens=noise(float3(.11*p.x,bed*.317,.11*p.z)+12.63);
 float split=ramp(.048,.004,abs(fold)) *ramp(.013,.355,lens+.20*pat);
 float veins=exposure*ramp(.102,.002,abs(fold-.058))*ramp(.1,.28,lens);
 float pock=ramp(.371,.63,-pat-.31*mottling)*ramp(-.25,.46,level1+blotch);
 float grit=exposure*(noise(p*73.4)*.54+noise(p*142.)*.34);
 float cuts=ramp(.24,.048,scale)*(.34*fracture+.25*split+.219*pock);
 float crust=veins*.064+pat*.085+.082*mottling+.037*grit-.012-.92*cuts;
 crust+=.054*bedding+.028*noise(float3(.56*s.x,seam*25.,.51*s.z))*exposure;
 float wash=noise(float3(.07*p.x,bed*.18,.064*p.z));
 float light=ramp(.14,.53,wash+.51*level1+.21*pat+.15*blotch);
 if(tag==0){
   float top=saturate(n.y);
   float line=fb(float3(p.x*.44,p.y*1.2,p.z*.52));
   float gravel=.32*noise(p*11.45)+.51*noise(p*26.51)+.28*noise(p*64.1);
   crust+=(.147*gravel-.17*ramp(-.44,-.85,gravel))*(.95-.56*ramp(82.,31.,distance(p.xz,float2(-291.,228.))))*top;
   crust+=.067*line;
   light+=.25*ramp(-.12,.54,level1)*top;
 }
 bump+=.029*crust-.068*cuts+.0042*mottling+.004*bedding;
 return float3(crust)+(.48+level2*.24)*float3(-.035,.061,.084)*light;
}

float3 dryRock(texture2d_array<float> photos,float3 p,float3 n,uint tag,float d,float scale,float3 tint,thread float &bump,thread float &bleach){
 float3 an=pow(abs(n),float3(5));an/=max(.00001,an.x+an.y+an.z);
 float x=p.x,z=p.z,y=p.y;
 float broad=fb(p*.075+20.);
 float var=fb(p*float3(.38,.24,.38)+.18*broad);
 float bed=y+.077*x-.035*z+.41*broad+.145*var;
 float level1=noise(float3(.073*x,.49*bed,.067*z));
 float level2=noise(float3(.27*x,2.66*bed,.27*z));
 float split=noise(float3(.079*x,1.17*bed,.079*z)+22.);
 float rough=noise(p*4.11);
 float vein=ramp(.084,.004,abs(split+.045*rough)) * ramp(-.31,.37,level1);
 float varnish=ramp(.14,.62,fb(float3(x*.39,bed*.068,z*.39)+.25*var)+.33*var+.15*level1);
 float2 warping=float2(1.77*broad+.127*var+.008*rough,.29*var+.009*rough);
 float lod=log2(max(.001,scale*19.));
 float4 grain=sampleRock(photos,float2(z,-bed)+warping,lod)*an.x
       +sampleRock(photos,float2(x,-bed)+warping+113.7,lod)*an.z
       +sampleRock(photos,float2(x,z)+warping+38.43,lod)*an.y;
 grain.xy=clamp(grain.xy,-.43,.33);
 float wear=grain.x;
 float joint=(.033*level1+.018*level2-.087*vein)*(.28+.72*abs(n.y-1.));
 float stain=.069*var+.135*broad+joint-.154*varnish+.022*rough*ramp(.3,.03,scale);
 float3 base=float3(.761,.393,.272);
 float caliche=ramp(.043,.49,level1*.25+.51*broad-.28*var+.33*noise(p*.021))*.66;
 if(tag==0){
   float desert=ramp(.69,.94,n.y)*ramp(-.33,.34,.084+.48*noise(p*.13)+.6*var+.19*level1);
   float grit=stone(photos,p.xz/float2(11.4,6.8)+.34+warping*.21,float2(.145,.79),float2(.342,.966),4u,lod+.53).g;
   float slick=ramp(72.,38.,distance(p.xz,float2(-291.,222.)));
   desert*=1.-slick;
   wear=mix(wear,clamp(grit-.46,-.36,.3),desert*.82);
   base=mix(base,float3(.791,.55,.384),desert);
   base+=float3(.008,.056,.039)*slick;
   caliche+=.27*desert;
   stain+=.031*noise2(p.xz*1.2)-.04*desert;
 }
 if(tag==2){
   float2 uvp=float2(1188.+37.*(x+291.),1160.-38.5*(y-41.));
   float2 uv=uvp/float2(2560.,1920.);
   float3 ref=photos.sample(matSam,uv,2u,level(max(0.,lod))).rgb;
   float use=ramp(.49,.76,-n.z)*ramp(.06,.19,ref.r-ref.b);
   use*=ramp(1110.,1010.,uvp.y)+ramp(940.,1010.,uvp.x);
   use=saturate(use)*ramp(.841,.706,ref.g);
   float ex=clamp((ref.g-.436)*1.22,-.3,.26);
   wear=mix(wear,.39*wear+ex,.90*use);
   grain.y=mix(grain.y,ex*.83+.36*grain.y,use);
   caliche=mix(caliche,ramp(.45,.66,ref.g),use*.8);
   base=float3(.817,.393,.239);
   stain*=.76;
 }
 bleach=caliche;
 base=mix(base,float3(.87,.601,.438),caliche);
 base*=1.+stain+1.02*wear;
 base+=float3(.034,-.024,-.016)*(.54*level1-varnish+1.8*grain.z);
 if(tag==4)base*=tint*.95;
 bump=grain.y*.044+joint*.104+var*.037+rough*.009;
 float3 dust=sandstonePatina(p,n,scale,bed,var,level1,level2,tag,bump);
 base*=1.+dust;
 if(tag==0){
    float f=fb(p*float3(.21,.07,.21));
    float detritus=ramp(47.,126.,distance(p.xz,float2(-291.,227.)))*ramp(.755,.96,n.y);
    float detail=stone(photos,p.xz/float2(48.,24.)+.345+warping*.039,float2(.68,.743),float2(.906,.953),4u,lod-.75).g;
    base*=1.+detritus*(.101*f+.54*(detail-.46));
    base+=detritus*float3(.002,.044,.026);
 }
 return clamp(base,float3(.129,.07,.064),float3(1.1,.875,.743));
}
fragment half4 surface(Interp i [[stage_in]],constant U&u [[buffer(0)]],
 texture2d_array<float> photos [[texture(0)]],depth2d<float> shadow [[texture(1)]],
 depth2d<float> fine [[texture(2)]],depth2d<float> outer [[texture(3)]]){
 float3 p=i.p, ray=p-float3(u.c.o);float d=length(ray);ray/=d;
 float3 n=normalize(i.n+float3(0.,.000001,0.));
 float3 sun=u.light.f;
 float3 v=toLight(p-float3(u.light.o),u);
 float3 N=toLight(n,u);
 float3 r=toLight(p-float3(-291.,50.,228.),u);
 float3 pos=v+N*.102;
 float sh=pcf(shadow,pos,float2(u.lx,u.ly),.022);
 float edge=max(abs(pos.x)/u.lx,abs(pos.y)/u.ly);
 if(edge>.967){
  float wide=pcf(outer,v+N*.76,float2(1820.,1520.),.164);
  sh=mix(sh,wide,ramp(.967,.999,edge));
 }
 if(abs(r.x)<33.&&abs(r.y)<34.&&abs(r.z)<52.){
  float detail=pcf(fine,r+N*.024,float2(33.,34.),.005);
  sh=mix(sh,detail,ramp(1.,.85,max(abs(r.x)/33.,abs(r.y)/34.))*ramp(52.,33.,abs(r.z)));
 }
 float3 albedo;float height=0.,pale=0.;
 float3 dx=dfdx(p),dy=dfdy(p);float footprint=min(d*.008,max(length(dx),length(dy)));
 bool plant=i.tag==3;
 if(plant)albedo=i.color*float3(1.14,1.16,1.07)+float3(.035,.024,.016);
 else albedo=dryRock(photos,p,n,i.tag,d,footprint,i.color,height,pale);
 float3 a=cross(dy,n),b=cross(n,dx);
 float det=dot(dx,a);
 float3 slope=(a*dfdx(height)+b*dfdy(height))*sign(det)/max(.0000001,abs(det));
 float3 Np=normalize(n-slope*(.85/(1.+1.41*length(slope))));
 float sky=saturate(i.ao*.64+.13);
 float dif=dot(Np,sun);
 float soft=max(0.,(dif+.044)/1.044);
 float direct=pow(soft,.85)*sh;
 if(plant){direct=(.27+.73*max(0.,dif))*sh;sky=.78;}
 float3 bounced=mix(float3(.411,.312,.331),float3(.548,.554,.644),sky);
 bounced*=.76+.27*sky+.08*max(0.,n.y);
 float3 fill=albedo*bounced;
 fill+=float3(.039,.038,.062)*(.28+.84*sky);
 float3 lit=albedo*float3(1.124,.906,.704);
 float3 col=sqrt(fill*fill+direct*lit*lit);
 // A broad bounce from the red-rock floor warms the arch intrados.
 col+=float3(.067,.017,.005)*max(0.,-n.y)*ramp(130.,17.,d);
 
 float moisture=fb(p*.022+13.);
 float clouds=ramp(.17,.52,moisture)*ramp(85.,280.,d);
 col*=1.-.22*clouds;
 if(i.tag==2)col*=.939+.062*ramp(41.,42.4,p.y+.102*(p.x+291.));
 
 float rim=pow(saturate(dot(ray,sun)),12.);
 float3 fog=mix(float3(.535,.557,.667),float3(.889,.672,.529),pow(saturate(.5+.5*dot(ray,sun)),3.5));
 float haze=1.-exp(-d*(.00116+.00097*rim));
 col=mix(col,fog,haze*.94);
 float aerial=0.;
 float len=min(d,200.);
 for(int h=0;h<12;h++){
    float f=(float(h)+.5)/12.;
    float3 j=toLight(p-ray*(d-len*f)-float3(u.light.o),u);
    float2 uv=.5+float2(.5,-.5)*j.xy/float2(u.lx,u.ly);
    aerial+=shadow.sample_compare(shadeSam,uv,.5+.5*j.z/4100.,level(0.));
 }
 aerial*=.0833333;
 col+=float3(.072,.039,.019)*rim;
 col+=float3(1.,.68,.38)*(aerial-.47)*(.065+.22*rim)*ramp(0.,140.,len);
 
 return half4(half3(col),half(d));
}
float viewDepth(texture2d<half,access::read> t,int2 p,int2 sz){
 float d=float(t.read(uint2(clamp(p,int2(0),sz-1))).w);
 return d<.001?10000.:d;
}
float3 ssPoint(texture2d<half,access::read> t,int2 p,constant U&u){
 int2 sz=int2(u.w,u.h);
 return skyRay((float2(p)+.5)/float2(sz),u)*viewDepth(t,p,sz);
}
float screenOcclusion(texture2d<half,access::read> t,int2 p,float3 ray,float dist,constant U&u){
 float3 c=ray*dist;
 float3 ax=ssPoint(t,p+int2(2,0),u)-c,bx=c-ssPoint(t,p-int2(2,0),u);
 float3 ay=ssPoint(t,p+int2(0,2),u)-c,by=c-ssPoint(t,p-int2(0,2),u);
 float3 nor=cross(dot(ax,ax)<dot(bx,bx)?ax:bx,dot(ay,ay)<dot(by,by)?ay:by);
 float3 n=nor*rsqrt(max(1.e-16,dot(nor,nor)));
 float px=dist*(2.47/float(u.w)); float radius=clamp(.79/px,5.,76.);
 float2 v=float2(.53,.848);
 float phi=fract(52.982*fract(.06711*p.x+.00584*p.y))*6.28318;
 v=float2(cos(phi),sin(phi));
 float occ=0.;
 for(int i=0;i<20;i++){
    float f=(float(i)+.4)/20.;
    int2 q=p+int2(round(v*(2.2+f*f*radius)));
    float3 diff=ssPoint(t,q,u)-c;
    float l2=dot(diff,diff)+1.e-7;
    float vdot=max(0.,(dot(diff,n)-.38*px)*rsqrt(l2)-.08);
    occ+=vdot*ramp(1.84+12.*px,.028,l2);
    v=float2(-.73737*v.x-.67549*v.y,.67549*v.x-.73737*v.y);
 }
 return max(.49,1.-occ*.064*ramp(225.,70.,dist));
}

kernel void expose(texture2d<half,access::read> frame [[texture(0)]],texture2d<half> sky [[texture(1)]],texture2d<half,access::write> out [[texture(2)]],constant U&u [[buffer(0)]],uint2 xy [[thread_position_in_grid]]){
 float2 uv=(float2(xy)+.5)/float2(u.w,u.h);
 half4 value=frame.read(xy);
 float3 beam=skyRay(uv,u);
 if(value.a<.01h || value.a>600.h){
  constexpr sampler sk(coord::normalized,s_address::repeat,t_address::clamp_to_edge,filter::linear,mip_filter::linear);
  float3 ray=skyRay(uv,u);
  float2 q=float2(atan2(ray.x,ray.z)*.159154943,-asin(clamp(ray.y,-1.,1.))*.318309886)+.5;
  half3 bg=sky.sample(sk,q,level(max(0.,log2(3400./u.w)))).rgb;
  if(value.a<.01h)value=half4(bg,10000.h);
  else value.rgb=mix(value.rgb,bg,half(ramp(600.,2130.,float(value.a))));
 }else if(value.a<225.h){
  value.rgb*=half(screenOcclusion(frame,int2(xy),beam,float(value.a),u));
 }
 out.write(value,xy);
}
kernel void grade(texture2d<half> plane [[texture(0)]],constant U&u [[buffer(0)]],device uchar4 *out [[buffer(1)]],uint2 gid [[thread_position_in_grid]],uint2 size [[threads_per_grid]]){
 float2 uv=(float2(gid)+.5)/float2(size);
 float3 ray=skyRay(uv,u);
 float2 px=1./float2(u.w,u.h);
 float lod=log2(float(u.w)/float(size.x));
 float4 center=float4(plane.sample(matSam,uv,level(lod)));
 float3 pos=ray*center.w+float3(u.c.o);
 float2 delta=projection(pos-float3(u.next.o),u.next,u.k)-projection(pos-float3(u.past.o),u.past,u.k);
 float vel=length(delta*float2(size));delta*=min(1.,max(27.,.014*float(size.x))/max(.001,vel));
 int samples=clamp(int(vel*1.3+.33),1,42);
 float3 rgb=center.rgb;
 if(samples>=2){
  float w=1.;
  for(int i=0;i<samples;i++){
    float l=(float(i)+.5)/float(samples)-.5;
    float4 c=float4(plane.sample(matSam,uv+l*delta,level(lod)));
    float wt=(1.-.35*abs(l))*mix(.12,1.,ramp(.23,.91,c.w/center.w));
    rgb+=wt*c.rgb;w+=wt;
  }
  rgb/=w;
 }
 float3 mid=float3(plane.sample(matSam,uv,level(lod+1.4)).rgb);
 float3 glow=float3(plane.sample(matSam,uv,level(lod+4.34)).rgb);
 float3 veiling=float3(plane.sample(matSam,uv,level(lod+6.67)).rgb);
 float3 hl=max(float3(0.),glow-.69)*.091+max(float3(0.),veiling-.69)*.085;
 rgb+=hl+clamp((center.rgb-mid)*.172,-.038,.038)*ramp(7.,1.,vel);
 float3 sunlight=float3(u.light.f);
 float sun=dot(ray,sunlight);
 float2 sc=projection(sunlight,u.c,u.k);
 float2 offs=uv-.5;
 float sunedge=ramp(.515,.455,max(abs(sc.x),abs(sc.y)));
 float solar=ramp(.94,1.34,float(plane.sample(matSam,sc+.5,level(3.)).g))*sunedge;
 float hot=length(ray-sunlight);
 float2 ratio=float2(1.,.5625);
 float g0=length((offs+.42*sc)*ratio);
 float g1=length((offs+.88*sc)*ratio);
 float g2=length((offs+1.49*sc)*ratio);
 float star=pow(saturate(cos(7.*atan2(offs.y-sc.y,offs.x-sc.x))),21.);
 rgb+=solar*(float3(.053,.035,.017)*exp(-8.*hot*hot)+
      float3(.36,.261,.135)*exp(-hot*19.)*(1.+.43*star)+
      float3(.015,.027,.028)*exp(-g0*23.)+
      float3(.019,.014,.007)*ramp(.087,.054,g1)+
      float3(.011,.017,.023)*ramp(.035,.009,g2));
 
 float vign=dot(uv-.5,uv-.5);
 rgb+=float3(.006,.004,.004)+.013*veiling;
 rgb*=1.014-.18*vign;
 float lum=dot(rgb,float3(.265,.65,.085));rgb=mix(float3(lum),rgb,.954);
 rgb=rgb*1.089-.045;
 float3 knee=max(float3(0.),rgb-.836);rgb=min(rgb,.836)+knee/(1.+4.89*knee);
 float noise=(rnd(gid.x+gid.y*85011u+uint(u.time*60.)*426713u)-.5)*.006;
 rgb+=noise;
 out[gid.x+gid.y*size.x]=uchar4(uchar3(saturate(rgb.bgr)*255.+.5),255);
}
