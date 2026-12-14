#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace utah {
namespace relief {
using std::abs;
using std::max;
using std::min;
inline float sq(float s) { return s*s; }
inline float mix(float a,float b,float k) { return a+(b-a)*k; }
inline float sat(float v) { return max(0.f,min(v,1.f)); }
inline float ramp(float a,float b,float v) {
    float t=sat((v-a)/(b-a));
    return t*t*(3.f-2.f*t);
}
inline float cap(float a,float b,float r) {
    return min(a,b)-.25f*sq(max(0.f,r-abs(a-b)))/r;
}
inline float crest(float a,float b,float r) { return -cap(-a,-b,r); }

// Compact radial kernels on a triangular lattice. Each corner of each
// triangle has its own stable gradient, regardless of sampling order.
inline float corner(std::uint32_t h,float x,float z) {
    h=(h^(h>>16))*0x7feb352dU;
    h=(h^(h>>15))*0x846ca68bU;
    h^=h>>16;
    float gx=float(h&65535u)-32767.5f;
    float gz=float(h>>16)-32767.5f;
    float w=sq(max(0.f,.5f-x*x-z*z));
    return w*w*(x*gx+z*gz);
}
inline float n(float x,float z) {
    constexpr std::uint32_t p=0x8da6b343u,q=0xd8163841u;
    float s=.366025404f*(x+z);
    int i=int(std::floor(x+s)),j=int(std::floor(z+s));
    float t=.211324865f*(i+j);
    x=x-i+t; z=z-j+t;
    unsigned a=x>z,b=1-a;
    std::uint32_t h=i*p+j*q;
    float v=corner(h,x,z)+corner(h+p*a+q*b,x-a+.211324865f,z-b+.211324865f)
           +corner(h+p+q,x-.577350269f,z-.577350269f);
    return v*(88.f/32768.f);
}

// The low basin drains between the three big fins. Resistant ribs emerge
// from under shallow drifts of sand on either side of the dry washes.
inline float floorBed(float x,float z,float margin) {
    float s=.932f*x+.362f*z, t=.932f*z-.362f*x;
    float fold=n(s*.008f,t*.006f);
    float rib=n(.019f*s+.105f*fold,.011f*t+2.1f);
    float grain=n(x*.055f,z*.048f);
    float flow=n(.027f*s,.019f*t+6.7f)+.13f*grain;
    float drift=.63f*fold+.74f*rib+.29f*grain-.43f*sq(sat(1.f-abs(flow)*4.1f));
    float crust=ramp(.05f,.63f,rib+.29f*fold);
    drift+=.138f*n(.14f*s,.123f*t)+.062f*n(.32f*x,.29f*z);
    drift+=crust*(.42f*ramp(.15f,.49f,flow)+.19f*abs(n(s*.115f,t*.096f)));
    // Outcrops within the basin and talus rising against the perimeter.
    float knoll=crest(1.f-sq((s+123.f)/44.f)-sq((t-16.f)/24.f),
                      1.f-sq((x+78.f)/39.f)-sq((z+109.f)/46.f),.27f);
    knoll=max(knoll,1.f-sq((x+151.f)/70.f)-sq((z-61.f)/91.f));
    knoll=max(knoll,1.f-sq((x-52.f)/22.f)-sq((z+73.f)/80.f));
    float shelf=2.8f*ramp(0.f,1.15f,knoll+.27f*rib)+ramp(-42.f,24.f,margin)*3.4f;
    float outcrop=1.43f+1.51f*fold+.8f*grain+2.f*ramp(.15f,.39f,rib+.25f*grain);
    return drift+shelf*outcrop*.75f;
}

// Independent beds cross the regional erosion surface. Their different
// setbacks form caprock, long ledges and talus aprons. Increase the bed
// transition width in the distance to suit the larger mesh spacing.
inline float desert(float x,float z,float r) {
    float s=.934f*x+.357f*z,t=.934f*z-.357f*x;
    float crumple=n(.0056f*s,.0041f*t+23.f);
    float warp=n(.0028f*x-7.5f,.0032f*z);
    float u=s+34.f*warp+8.f*crumple, v=t+22.f*n(.0038f*s,.0027f*t);
    float broad=n(.00131f*u+5.f,.0016f*v);
    float valley=n(.0024f*v-4.f,.00284f*u);
    float ridge=n(.0061f*u,.0031f*v+11.34f);
    float split=n(.016f*s,.0058f*t);
    float scree=n(.029f*x,.024f*z);
    float fault=abs(n(.0045f*u+32.f,.0024f*v)+.073f*split);
    float cut=1.f-ramp(.008f,.39f,fault);
    float erosion=84.f*broad+52.f*valley+29.f*ridge+18.f*crumple+8.f*split
                 +3.2f*scree-22.f*cut;
    // An irregular, meandering main canyon with a flat, sandy bottom.
    float wash=abs(z-349.f+.024f*x+69.f*warp+31.f*crumple+9.f*split);
    float rim=ramp(95.f,245.f,wash);
    float far=ramp(280.f,1550.f,r);
    erosion+=-32.f+29.f*rim+far*(22.f+39.f*broad);
    float w=1.f+.005f*r;
    float beds=39.f*ramp(-72.f-w,-57.f+w,erosion)
             +12.f*ramp(-42.f-w,-37.f+w,erosion+2.7f*ridge)
             +26.f*ramp(-8.f-w,4.f+w,erosion+3.f*split)
             +11.f*ramp(19.f-w,26.f+w,erosion)
             +31.f*ramp(43.f-w,56.f+w,erosion+3.f*crumple)
             +18.f*ramp(78.f-w,84.f+w,erosion);
    float dip=9.f*warp+7.f*n(.0019f*v,.0022f*u)+3.f*ridge;
    float h=-95.f+.31f*erosion+beds+dip;
    float wall=wash+8.f*ridge+2.f*scree;
    h-=13.f*ramp(112.f,61.f,wall)+23.f*ramp(58.f,45.f,wall)
       +6.f*ramp(41.f,36.f,wall);
    h=crest(h,-122.f+dip*.5f+.071f*wash+2.1f*crumple,17.f);
    // Keep the fin groups below the snowy horizon seen through the arch.
    float skyline=18.f+.059f*r+5.f*valley+4.f*ridge+2.f*crumple;
    float ravine=.60f*ridge-.51f*crumple+.41f*split-.12f*scree;
    float bench=4.f*split-3.6f*scree-10.f*ramp(.03f,.28f,ravine)
               -15.f*ramp(.27f,.52f,ravine)-18.f*ramp(87.f,27.f,wall);
    skyline-=ramp(115.f,285.f,z)*ramp(535.f,242.f,r)*(65.f+7.f*cut-bench);
    h=cap(h,skyline,19.f);
    float small=.88f*scree+.39f*n(.061f*s,.056f*t)+.15f*n(.121f*x,.11f*z);
    return h+small*ramp(740.f,160.f,r);
}

// Delicate Arch sits across the edge of a tilted slickrock amphitheatre.
// Local u is across the opening, v points towards the distant mountains.
inline float promontory(float u,float v,float base) {
    float a=n(.019f*u+.75f,.015f*v);
    float b=n(.043f*u,.029f*v-2.6f);
    float c=n(.095f*u,.088f*v);
    float d=n(.18f*u+.52f,.13f*v);
    float wide=ramp(17.f,53.f,abs(u));
    float apron=ramp(8.f,47.f,-v);
    float rear=ramp(4.f,24.f,v);
    float rough=wide+rear*(1.f-wide);
    // A shallow dish, open on the right. The lip is thicker where the
    // resistant feet are, cut back a little in the central notch.
    float basin=ramp(3.8f,29.f,-v)*ramp(77.f,34.f,-v);
    float p=(u-20.f+.22f*v+4.2f*a+1.1f*b)/37.f;
    float q=(v+28.f-.13f*u+2.7f*b-.61f*c)/28.f;
    float bowl=ramp(4.f,16.f,-v)*ramp(1.21f,.03f,sq(p)+sq(q));
    float cross=cap(crest(u,-21.f,14.f),42.f,18.f);
    float top=41.f-.10f*cross-.8f*apron-1.02f*basin-6.4f*bowl;
    float level=top+.074f*u+.035f*v+.75f*a-.43f*b+.28f*c+.066f*d;
    float joint=abs(n(.065f*u+.024f*v,.025f*v+2.f)+.11f*c);
    float bedding=.26f*ramp(39.76f,39.98f,level)+.31f*ramp(38.68f,39.1f,level)
                 +.44f*ramp(37.02f,37.33f,level)+.63f*ramp(35.8f,36.1f,level)
                 +.83f*ramp(33.7f,34.f,level);
    float exposure=.23f+.64f*ramp(-.54f,.67f,b+.63f*c+.4f*a);
    top+=(bedding-2.47f)*ramp(4.f,24.f,abs(u)*.26f+abs(v))*exposure;
    // A ragged step below the heavy right pier. A second, partly buried
    // tongue on the left forms the saddle visible through the opening.
    float ledge=-v-7.5f+.016f*sq(u-9.f)+.9f*b+1.32f*c+.36f*d;
    float tongue=-v-10.f+.038f*sq(u+7.f)-.71f*c+.52f*b;
    float ledges=.62f*ramp(-.48f,1.19f,ledge)+.42f*ramp(.83f,1.86f,tongue);
    float down=ramp(4.f,8.f,-v)*ramp(47.f,23.f,-v);
    top-=down*(ledges+.12f*joint+.11f*n(.22f*v,.14f*u));
    top+=(.42f*a+.32f*b+.14f*c)*max(rough,apron);
    float seam=sq(sat(1.f-8.f*joint));
    float fracture=abs(n(.109f*u-.023f*v,.039f*v)+.16f*d);
    float channel=sq(sat(1.f-5.2f*fracture));
    top+=.084f*c+.043f*d-.094f*seam;
    top+=(.13f*d-.17f*seam-.11f*channel+.031f*n(.36f*u,.38f*v))*max(rough,down);
    top+=wide*(4.6f*a+2.1f*b+.33f*d);
    // On the approach an inclined ramp of bleached stone carries the
    // final slot out of the valley. Its edges break into small benches.
    float climb=v+226.72f+(1.f+wide*9.f)*a+1.5f*b+.8f*c;
    float face=ramp(89.f,158.f,climb);
    float rise=36.f*face+1.8f*ramp(126.f,131.f,climb)+1.45f*ramp(143.f,147.f,climb)
              +1.75f*ramp(154.f,158.f,climb);
    top+=rise-41.f;
    top=mix(base,top,ramp(96.f,126.f,climb));

    // Buttresses and re-entrants retreat independently as the softer
    // underlying strata weather. Preserve the full width of both feet.
    float j=n(.054f*u+.011f*v,.012f*v);
    float notch=abs(n(.094f*u-.022f*v,.025f*v+4.f));
    float rib=3.1f*j+1.75f*b+.62f*c+.22f*d+.98f*sq(sat(1.f-5.f*notch));
    float toe=2.54f*ramp(8.f,1.1f,abs(u+.43f*b));
    float back=v-7.9f+.19f*max(0.f,u-16.f)+.22f*min(0.f,u+14.f)
              +(.59f+.39f*wide+.27f*rear)*rib+wide*9.f*a+toe;
    back=cap(back,v-5.35f+wide*30.f+rear*8.f,1.1f);
    back+=(.56f*d+1.1f*channel+.63f*seam)*ramp(4.f,11.f,v);
    float side=abs(u+.11f*v)-64.f+12.f*a+rib-6.f*b;
    float edge=crest(back,side,24.f);
    float lower=edge+2.f*b+1.43f*j+.33f*d+.70f*c;
    float lip=n(.19f*u,.104f*v)+.37f*n(.3f*u,.18f*v-2.1f);
    float foot=edge+8.3f*a-2.f*j+1.1f*c;
    float drop=.47f*max(0.f,edge)
              +3.55f*ramp(-.8f,1.6f,edge+.28f*lip)
              +1.88f*ramp(2.4f,3.53f,edge-.71f*c)
              +11.1f*ramp(5.f,8.6f,edge+.96f*b+.51f*lip)
              +1.66f*ramp(9.3f,10.5f,edge+.87f*b)
              +6.26f*ramp(12.5f,15.8f,lower)
              +12.65f*ramp(18.f,22.6f,lower)
              +4.7f*ramp(28.f,30.6f,lower)
              +18.7f*ramp(35.f,42.f,foot)
              +6.6f*ramp(50.f,55.f,foot)
              +9.6f*ramp(64.f,77.f,foot);
    float rock=crest(top-drop,base,4.2f);
    return mix(base,rock,ramp(95.f,118.f,v+228.f)*ramp(138.f,84.f,edge));
}
} // namespace relief

inline float ground(float x,float z) {
    using namespace relief;
    float u=x+291.f,v=z-228.f;
    float r=std::sqrt(u*u+v*v);
    float margin=crest(abs(x+121.f)-198.f,abs(z+69.f)-152.f,108.f);
    margin+=20.f*n(.0067f*x,.0073f*z)+5.f*n(.021f*x,.017f*z);
    margin-=42.f*ramp(21.f,96.f,z)*ramp(141.f,43.f,abs(u));
    float local=ramp(125.f,5.f,margin);
    float h=local>0.f ? floorBed(x,z,margin) : 0.f;
    if(local<1.f) h=mix(desert(x,z,r),h,local);
    if(z>95.f && v<222.f && abs(u)<272.f) h=promontory(u,v,h);
    return h;
}
} // namespace utah
