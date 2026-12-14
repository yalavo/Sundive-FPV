#pragma once
#include "arches.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>

namespace fins {
namespace sandstone {
using archform::geology::n;
using archform::geology::fade;
using archform::geology::sat;
using archform::geology::mix;
using archform::geology::trim;
using archform::geology::trough;
using archform::geology::Emit;
using std::max;
using std::min;
using std::abs;

using Ground = float (*)(float,float);
enum Form { Wall, Blade, Hoodoo, Dome, Plinth };
struct Rock {
    // Longitudinal axis measured from +Z towards +X. a,b are half extents.
    float x,z, degrees, a,b, height, spacing;
    Form form;
};

struct Frame {
    float x,y,z,s,c,foot;
    Frame(const Rock& r, Ground ground) :
        x(r.x), y(ground(r.x,r.z)), z(r.z),
        s(sinf(.01745329252f*r.degrees)), c(cosf(.01745329252f*r.degrees)),foot(y) {
        // A shared horizontal datum keeps the bedding level across a buttress.
        // Sink the foot far enough to bridge local gullies below that datum.
        for(int j=-2;j<=2;++j) for(int i=-4;i<=4;++i) {
            float u=.28f*r.a*i, v=.57f*r.b*j;
            foot=min(foot,ground(x+u*s-v*c,z+u*c+v*s));
        }
        foot-=y+max(3.f,.38f*r.b);
    }
};

// Surface nets in the bedding frame. Keep just two slices. A finer vertical
// pitch near eye level resolves lips and cavities in the lower rock bands.
template<class Field>
inline void mesh(Emit send,const Frame& f,float A,float B,float H,float d,Field field) {
    int U=2*(int(ceilf(A/d))+1)+1,V=2*(int(ceilf(B/d))+1)+1;
    int sz=U*V;
    std::vector<float> value(sz*2),xyz;
    std::vector<unsigned> active(sz*2),tri;
    float bottom=-max(1.4f,1.4f*d),y=bottom-d,prev=y;
    for(int k=0;prev<H+d;++k) {
        int slice=k%2*sz, dz=slice?-sz:sz;
        for(int j=0;j<V;++j) for(int i=0;i<U;++i) {
            // u, v, y is left handed. Edge order below reverses this.
            float u=(i-U/2)*d,v=(j-V/2)*d;
            float q=field(u,y,v);
            value[slice+j*U+i]=max(q,bottom-y);
        }
        if(k) for(int j=1;j<V;++j) for(int i=1;i<U;++i) {
            int id=slice+j*U+i;
            float *p=value.data()+id;
            bool neg=p[0]<0;
            if((p[-1]<0)==neg&&(p[-U]<0)==neg&&(p[-U-1]<0)==neg&&
               (p[dz]<0)==neg&&(p[dz-1]<0)==neg&&(p[dz-U]<0)==neg&&(p[dz-U-1]<0)==neg)
                continue;
            int idx[8]={0,-1,-U,-U-1,dz,dz-1,dz-U,dz-U-1};
            float a=0,b=0,h=0,total=0;
            for(int e=0;e<8;++e) for(int bit=1;bit<=4;bit*=2) {
                if(e&bit) continue;
                float s=p[idx[e]],t=p[idx[e|bit]];
                if((s<0)==(t<0))continue;
                float r=s/(s-t);
                a+=(e&1)+(bit==1?r:0);
                b+=((e>>1)&1)+(bit==2?r:0);
                h+=((e>>2)&1)+(bit==4?r:0);
                total++;
            }
            a=(i-U/2-a/total)*d;
            b=(j-V/2-b/total)*d;
            h=mix(y,prev,h/total);
            if(h<0)h*=min(f.foot,bottom)/bottom;
            active[id]=(unsigned)(xyz.size()/3);
            xyz.insert(xyz.end(),{f.x+f.s*a-f.c*b,f.y+h,f.z+f.c*a+f.s*b});
            auto face=[&](int m,int l) {
                unsigned a=active[id],b=active[id+m],c=active[id+m+l],e=active[id+l];
                if(p[dz-U-1]<0) std::swap(b,e);
                if((i+j+k)&1)tri.insert(tri.end(),{a,b,c,a,c,e});
                else tri.insert(tri.end(),{a,b,e,e,b,c});
            };
            if(j>1&&k>1&&(p[dz-U]<0)!=(p[dz-U-1]<0))face(-U,dz);
            if(i>1&&k>1&&(p[dz-1]<0)!=(p[dz-U-1]<0))face(dz,-1);
            if(i>1&&j>1&&(p[-1-U]<0)!=(p[dz-U-1]<0))face(-1,-U);
        }
        prev=y;
        y+=d*(.79f+.74f*fade(8.f,25.f,y));
    }
    // Discard isolated chips where a joint completely cuts the crest.
    // Only the component connected to the buried foot can support itself.
    std::vector<unsigned> parent(xyz.size()/3);
    for(unsigned i=0;i<parent.size();++i)parent[i]=i;
    auto root=[&](unsigned i) {
        while(parent[i]!=i) {parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    };
    for(unsigned i=0;i<tri.size();i+=3) {
        unsigned a=root(tri[i]);
        parent[root(tri[i+1])]=a;
        parent[root(tri[i+2])]=a;
    }
    if(xyz.empty())return;
    unsigned foot=root(0),count=0;
    for(unsigned i=0;i<tri.size();i+=3)
        if(root(tri[i])==foot)
            for(int j=0;j<3;++j)tri[count++]=tri[i+j];
    if(count<tri.size()) {
        tri.resize(count);
        for(unsigned i=0;i<parent.size();++i)parent[i]=root(i);
        unsigned vertices=0;
        for(unsigned i=0;i<parent.size();++i)if(parent[i]==foot){
            parent[i]=vertices;
            for(int j=0;j<3;++j)xyz[vertices*3+j]=xyz[i*3+j];
            vertices++;
        }
        xyz.resize(vertices*3);
        for(auto& index:tri)index=parent[index];
    }
    if(!tri.empty())send(xyz,tri,1);
}

inline void mass(Emit send,Ground ground,const Rock& r) {
    const Frame frame(r,ground);
    const float a=r.a, b=r.b, h=r.height, d=r.spacing;
    const float seed=.271f*r.x+.151f*r.z+.91f*h;
    const bool pillar=r.form==Hoodoo, blade=r.form==Blade;
    const bool dome=r.form==Dome,base=r.form==Plinth;
    const float lean=.137f*b*sinf(42.f*seed);
    const float dip=.035f+.051f*cosf(18.f*seed);
    const float slope=.138f*sinf(7.f*seed);
    const float scale=min(b,16.f),unit=1.f/max(3.6f,b);
    const float shoulder=pillar?.65f:dome?.35f:.76f;
    // A freshly exposed joint has two distinct faces joined by a chipped
    // arris. Keep a little of that planar structure even in the older domes.
    const float wear=.5f+.5f*sinf(2.92f*seed);
    const float round=(pillar?.85f:dome?1.25f:blade?.7f:base?.44f:.53f)*b*(.67f+.55f*wear);
    const float weather=base?.25f:pillar?.42f:dome?.65f:1.f;
    const float end=sinf(5.318f*seed)<0.f?-1.f:1.f;
    const float rake=.5f+.5f*cosf(9.47f*seed);
    const float plain=(.42f+.21f*rake)*b;
    const float fault=.043f+.095f*cosf(seed*11.74f);
    const float scarp=.57f+.21f*sinf(seed*.641f);
    const float neck=.37f+.27f*rake;
    const float crown=min((dome?1.12f:pillar?.81f:blade?.68f:base?.33f:.52f)*b,
                          (dome?.68f:.37f)*h)*(.73f+.57f*wear);
    const float jointSpacing=b*(1.67f+.56f*cosf(seed));
    const float bevel=min(1.f,b*.22f);
    const float notch=(.38f+.068f*sinf(3.4f*seed))*h;
    mesh(send,frame,a+.83f*b,b*1.9f,h+.63f*b,d,[&](float u,float y,float v) {
        if(abs(u)>a+.76f*b||abs(v)>1.8f*b||y>h+.56f*b) return b;
        float k=sat(y/h);
        float U=u*unit,V=v*unit;
        float wide=n(U*.93f+seed,y*unit*.68f,V*.81f);
        float fluted=n(U*2.15f+seed+.09f*V,.61f*k,V*1.86f+13.f);
        float breakage=n(U*2.37f+5.f,y*unit*1.81f+seed,V*2.15f);
        float bed=y+.19f*wide+.09f*breakage+dip*u+.032f*v;
        float foot=fade(.36f*h,-.04f*h,bed);
        float high=fade(shoulder,1.1f,k);
        float throat=pillar?fade(neck-.25f,neck,k)*fade(neck+.21f,neck+.04f,k):0;
        // Each member has its own lean and erosion pattern. The harder stone
        // left atop the softer bed forms overhangs on the hoodoos.
        float taper=(dome?.29f:blade?.17f:pillar?.08f:.12f)*k;
        float skirt=(base?.11f:pillar?.33f:.18f)*foot+.065f*fade(.12f*h,.01f*h,bed);
        float radius=1.f-taper+skirt-.09f*high-.23f*throat;
        float du=u-lean*k+.108f*b*wide;
        float dv=v-.15f*b*wide+lean*k;
        float sa=abs(du)-a-b*(radius-1);
        float sb=abs(dv)-b*radius;
        if(max(sa,sb)>.63f*b)return max(sa,sb);
        // Adjacent blocks recede by different amounts along the strike.
        // The same weathered fracture separates them high on the skyline
        // and continues down the wall as a narrow fluted shadow.
        float q=(u+.142f*v+fault*y+.22f*breakage+.12f*b*wide)/jointSpacing+seed;
        float j=floorf(q+.5f);
        float z=q-j-.203f*n(j,seed,2.f);
        float crack=abs(z)*jointSpacing;
        float width=max(.46f*d,.052f*b);
        float ratio=width/jointSpacing;
        float l=.5f+.5f*n(j-1,seed,5.f);
        float r=.5f+.5f*n(j,seed,5.f);
        float slab=mix(l,r,fade(-1.4f*ratio,1.4f*ratio,z));
        float gap=trough(crack,width*3.4f);
        float fissure=(.34f+.66f*fade(.04f,.64f,k))*(.54f+.46f*fade(-.45f,.35f,fluted+.48f*wide));
        float exposure=fade(.07f,.48f,k)*weather;
        float face=dv>0?.73f:1.f;
        sb+=exposure*face*b*(.27f*slab-.093f);
        float bevelPlane=sa*(.71f+.09f*end)+sb*(.73f-.09f*end)+.44f*round;
        float side=trim(trim(sa,sb,.33f*round),bevelPlane,.34f*round);

        // Across one or two wider faults the caprock has already fallen.
        // This leaves a tilted shoulder on one end and a low bench below.
        float tail=end*du/a+.14f*V+.09f*fluted;
        float retreat=fade(scarp-.10f,scarp+.22f,tail);
        float drop=weather*(.28f*slab*slab+(.08f+.19f*rake)*retreat);
        float top=h-h*drop+.138f*b*wide+.083f*b*breakage+slope*u*min(1.f,b*2/a);
        float lid=y-top;
        float solid=trim(side,lid,crown);
        float spall=.76f*side+.65f*lid+plain*(.46f+.26f*wide+.2f*fluted);
        solid=trim(solid,spall,.28f*plain);
        if(solid>.63f*b||solid<-.68f*b)return solid;

        float shelf=fade(.4f,.9f,slab+.32f*wide+.17f*breakage);
        float relief=b*(.07f+.14f*shelf)*(.72f+.28f*weather);
        float course=bed/h+.018f*wide+.013f*breakage;
        float cove=fade(scarp-.15f,scarp-.03f,course)*fade(scarp+.041f,scarp,course);
        float seam=trough(course-scarp+.037f,.033f+.33f*d/h);
        float edge=fade(.69f,.75f,course)*fade(.91f,.84f,course);
        float steps=relief*(.73f*cove+.65f*seam+.34f*edge);
        float panel=n(U*3.12f-.55f*V+seed,.93f*k+.14f*wide,V*2.49f);
        float runnel=trough(panel+.14f*wide,.21f)*fade(.61f,-.17f,fluted);
        float scales=n(U*2.6f+seed,bed*unit*5.f,V*3.2f);
        float lip=n(.095f*u+seed,.84f*bed,.097f*v);
        float ledge=n(.078f*u,.29f*bed+seed,.084f*v);
        float rough=b*(.084f*fluted+.095f*breakage+.031f*panel+.18f*gap*fissure
                       +.074f*runnel+.043f*scales)+steps;
        float channel=trough(bed-notch-.18f*wide,.54f+.038f*b);
        float shear=trough(bed-.17f*h-.35f*wide,.40f);
        float flakes=.163f*lip+.24f*ledge+.48f*channel+.28f*shear;
        if(d<.96f&&abs(solid)<.47f*b) {
            float chip=n(.55f*u+seed,1.38f*bed,.67f*v);
            float wash=n(.48f*u,.34f*y+seed,.53f*v);
            float pits=fade(.52f,.94f,wash+.21f*ledge-.15f*chip);
            float scab=trough(wash+.37f*chip,.27f)*fade(-.18f,.61f,lip);
            flakes+=.15f*chip+.26f*wash+.47f*pits+.24f*scab;
        }
        solid+=rough+bevel*flakes*(pillar?1.31f:dome?.65f:1.f);
        if(!(pillar||dome||base)) {
            float split=(.2f+.17f*n(j,seed,8.f))*h;
            float opening=width*1.53f-crack+.048f*(bed-h)+.09f*breakage;
            solid=trim(solid,min(opening,bed-h+split),.11f*scale);
        }
        return solid;
    });
}

// Asymmetrical, jointed block on a much softer pedestal. The profile follows
// the crown, small contact patch and sloping talus line in the reference view.
inline void balanced(Emit send,Ground ground) {
    using archform::geology::Shape;
    using archform::geology::Outline;
    Rock r{-82,-74,-65,21,8,38,.29f,Hoodoo};
    Frame f(r,ground);
    Shape contour{{
        {-11,-4},{-8,2},{-6,4.5f},{-4.4f,7},{-3.6f,11.6f},{-2.6f,14},
        {-2.3f,17.1f},{-1.3f,20.4f},{-1.9f,21.5f},{-1.3f,22.5f},
        {-.7f,23.3f},{-1.1f,24.2f},{-3.7f,24.9f},{-4.8f,25.7f},
        {-5,27.2f},{-4.6f,30.1f},{-3.8f,33.6f},{-2.2f,36.4f},
        {-1.1f,37.9f},{-.5f,38.2f},{.7f,37.4f},{2.2f,35.4f},
        {3.6f,32.9f},{4.3f,30.4f},{4.6f,27.4f},{4.4f,25.8f},
        {3.5f,25.2f},{2.2f,24.9f},{1.7f,24.2f},{1.4f,23.4f},
        {2.4f,22.8f},{2.8f,21.8f},{4.1f,21.2f},{4.3f,20.5f},
        {5.7f,20.2f},{6.1f,19.2f},{7.9f,15.4f},{9.3f,14.9f},
        {9.7f,13.7f},{11.5f,11},{11.7f,10.2f},{14.9f,7.2f},
        {16.7f,6.2f},{18.2f,5},{21.6f,2.9f},{23,-4}
    }};
    Outline profile(contour,-14,-6,26,41,.082f);
    mesh(send,f,26.f,12.f,41.f,r.spacing,[&](float u,float y,float v) {
        float a=profile(u,y);
        if(a>1.5f)return a;
        float pedestal=fade(25,23,y);
        float throat=fade(19,23.5f,y)*fade(26.f,24.3f,y);
        float swale=n(.24f*u,.26f*y,.29f*v);
        float crack=n(.57f*u,.8f*y,.75f*v);
        float bed=y+.19f*u+.1f*v+.17f*swale;
        float soft=n(.23f*u,1.37f*bed,.32f*v);
        float flank=fade(16.f,0.f,y);
        float depth=4.94f+pedestal*(3.85f*flank-1.f)-2.1f*throat-2.52f*fade(31,39,y);
        float edge=abs(v-.047f*u+.39f*swale)-depth;
        float joints=trough(bed-16.2f,.48f)+.82f*trough(bed-10.4f,.49f)
                       +.75f*trough(bed-14.1f,.4f)+.85f*trough(bed-6.2f,.37f);
        float stone=trim(a,edge,6.6f-2.2f*pedestal-3.1f*throat);
        float strata=.21f*swale+.13f*crack+.12f*soft+pedestal*(.27f*soft+.53f*joints);
        return stone + (1-.85f*throat)*strata;
    });
}

inline void foreground(Emit send, Ground ground) {
    const Rock near[]={
        // Loose parallel fins above the plunge. The sunward wall breaks
        // before the dogleg, leaving a band of light across the slot.
        {-61,-223,-12, 36,17,55,.97f,Wall},
        {-37,-202,-10, 14,8,43,.72f,Blade},
        { 23,-206,-17, 35,13,45,.93f,Blade},
        {  9,-181,-15, 21,9,27,0.884f,Dome},
        {-35,-156, -8, 24,10,35,0.667f,Wall},
        {-39,-140,-10, 17,8,19,0.966f,Dome},
        { -2,-148,-16, 16,7,23,0.643f,Blade},
        {-24,-109, 29, 22,9,44,0.538f,Wall},
        {-16,-104, 28, 12,5,22,0.407f,Blade},
        {  3,-125, 34, 17,7,34,0.503f,Dome},
        { 24,-137, 24, 19,9,21,1.034f,Blade},
        { -4, -83,  5, 15,7,38,0.417f,Blade},
        { 24, -82, -6, 20,8,40,0.449f,Wall},
        { 35, -71, -8, 13,6,18,0.925f,Hoodoo},
        { 18, -59,-20, 10,5,16,0.503f,Dome},
        { -9, -59,-19, 13,6,24,0.562f,Dome},
        {-18, -74,-10, 22,8,20,1.020f,Blade},

        // Shoulder behind the Windows. The tall remnant stands apart
        // from the little cluster of breaking-up spires to its west.
        {-114,-29,-28, 10,6,5,0.515f,Plinth},
        {-128,-28,-29, 10,7,27,0.562f,Hoodoo},
        {-122,-33,-36,  5,4,24,0.538f,Blade},
        {-140,-26,-38, 14,7,14,0.830f,Dome},
        { -76,-27,-18,  7,4,7,0.364f,Dome},
        { -54,-53,-31, 10,5,12,0.503f,Blade},
        { -55,-61,-29,  6,4,18,0.515f,Hoodoo},
        { -73,-53,-42,  8,5,9,0.417f,Dome},
        { -97,-28,-24, 11,7,25,0.632f,Blade},
        {-147,-68,-11,  9,6,12,0.620f,Dome},

        // Exiting the second arch. Lower shoulders lead the eye up the
        // eroded ribs and leave the long span unobscured during the loop.
        {-188,-167,-18, 17,8,28,0.690f,Blade},
        {-182,-118,-21, 13,7,18,0.655f,Dome},
        {-202,-118,-23,  8,5,21,0.449f,Hoodoo},
        {-218,-155,-29, 16,8,35,0.643f,Wall},
        {-236,-122,-28, 18,7,27,0.655f,Dome},
        {-219, -90,-16, 13,5,18,0.550f,Blade},
        {-203, -94,-18, 19,5,28,1.006f,Blade},
        {-254, -94,-17, 24,9,32,0.911f,Wall},
        {-246, -82,-18, 12,5,13,0.562f,Dome},

        // Last canyon. The close side alternates between the inside
        // and outside of each turn. Low saddles break up the skyline.
        {-239, 16, 27, 17,8,30,0.439f,Blade},
        {-215,  5, 31, 11,7,13,0.439f,Dome},
        {-203, 33,  4, 15,8,36,0.396f,Wall},
        {-228, 32, -2, 13,5.55f,40,0.364f,Blade},
        {-232, 43,-35, 11,6,20,0.364f,Dome},
        {-210, 56,-37, 14,6,30,0.417f,Hoodoo},
        {-244, 52,-56, 15,6,37,0.396f,Wall},
        {-232, 73,-55, 16,7,24,0.374f,Dome},
        {-244, 82,-50, 11,6,34,0.417f,Blade},
        {-274, 76,-32, 16,9,27,0.407f,Blade},
        {-253, 98, -8, 18,7,30,0.396f,Wall},
        {-282,104, -8, 23,10,35,0.503f,Dome},
        {-277,108, -7, 10,6,21,0.396f,Blade},
        {-256,125,-21, 13,6,40,0.550f,Blade},
        {-242,116,-14, 18,8,23,0.667f,Dome},
        {-298,123,-21, 22,10,19,1.020f,Blade}
    };
    for(const auto &r:near)mass(send,ground,r);
}

// A fractured shelf often survives below a train of fins. The neighbouring
// fins share a bedding direction, but recess independently along the strike.
inline void backdrop(Emit send, Ground ground) {
    struct Band {float x,z,axis,length,width,height,pitch; int count;};
    const Band bands[]={
        // Low flanks bordering the chase and the rear of the Windows.
        {-62,-174, -8,  37, 8,29,1.65f, 3},
        { 69,-101, 14,  27, 8,28,1.72f, 5},
        {106, -26, -7,  28, 9,42,1.88f, 3},
        { 36,  84,-18,  12, 5,20,1.04f, 5},
        {-62,  89,-26,  20, 9,26,1.32f, 5},
        {-122, 42,-23,  16, 6,21,1.31f, 5},
        {-159,  5,-12,  14, 6,23,1.21f, 3},
        {-144,-46,-14,   9, 4,18, .94f, 3},
        {-127,-223,-9,  20, 7,39,1.67f, 4},
        {-246,-176,-26, 15, 6,29,1.46f, 3},
        {-294,-118,-21, 28,10,41,1.72f, 5},
        {-334,-26,-13,  29, 9,41,1.95f, 4},
        {-312, 63,-19,  34,11,29,1.81f, 3},
        {-277, 35,-31,  18, 7,17,1.28f, 3},
        {-160, 97,-17,  28, 9,31,1.60f, 5},
        {-208,146,-33,  16, 5,24,1.26f, 4},
        // Discontinuous, stepped outcrops around the central basin.
        {-118,174,-19,  41,13,45,2.85f, 6},
        {  10,199,-15,  33,10,38,2.63f, 5},
        {  87,155,-12,  58,17,62,3.73f, 4},
        { 150, 58, -8,  44,14,56,3.56f, 5},
        { 164,-134,19,  48,10,59,3.12f, 6},
        {  87,-244,25,  52,16,45,3.47f, 4},
        { -28,-352,-9,  56,21,73,4.10f, 6},
        {-187,-287,-22, 45,16,51,3.85f, 5},
        {-315,-239,-28, 52,15,68,3.74f, 7},
        {-422,-157,-18, 58,20,86,4.12f, 4},
        {-443, -33,-16, 41,15,52,3.97f, 6},
        {-414,  86,-25, 56,17,49,2.64f, 5},
        {-467, 222,-22, 41,12,53,3.16f, 4},
        {-449, 349,-29, 49,15,47,3.81f, 6},
        {-334, 437,-22, 61,17,38,4.07f, 4},
        {-198, 372,-23, 42,12,46,3.14f, 6},
        {-125, 291,-22, 30,11,37,2.65f, 4},
        {  11, 365,-17, 64,23,71,4.10f, 5}
    };
    std::uint32_t state=97492;
    auto next=[&](float a,float b) {
        return mix(a,b,.5f+.5f*archform::geology::hash(state+=0x9e3779b9u));
    };
    for(auto m:bands) {
        m.pitch*=1.39f;
        float s=sinf(.01745329252f*m.axis),c=cosf(.01745329252f*m.axis);
        if(m.count>=4) {
            float span=.89f*m.count*m.width;
            mass(send,ground,{m.x,m.z,m.axis+90,span,.83f*m.length,m.height*next(.13f,.38f),
                              1.16f*m.pitch,Plinth});
        }
        for(int i=0;i<m.count;++i) {
            float u=next(-.77f,.77f)*m.length;
            float offset=(i-.5f*(m.count-1))*1.72f+next(-.45f,.45f);
            float v=offset*m.width;
            float x=m.x+s*u+c*v,z=m.z+c*u-s*v;
            float height=m.height*next(.39f,1.1f);
            float width=m.width*next(.67f,1.36f);
            float length=m.length*next(.53f,1.17f);
            Form form=next(0,1)<.29f?Wall:(next(0,1)<.63f?Blade:Dome);
            float yaw=m.axis+next(-7.f,7.f);
            mass(send,ground,{x,z,yaw,length,width,height,m.pitch,form});
            if(next(0,1)<.46f) {
                float off=length*next(.88f,1.24f)*(u<0?-1:1);
                float radius=width*next(.45f,.77f);
                mass(send,ground,{x+off*s,z+off*c,yaw+next(-10,10),
                                  radius*1.49f,radius,min(radius*5.4f,height*next(.35f,1.08f)),
                                  m.pitch*.79f,i%3==1?Hoodoo:Blade});
            }
        }
    }
}
} // sandstone
inline void build(void (*emit)(const std::vector<float>&,const std::vector<unsigned>&,int),
                  float (*ground)(float,float)) {
    sandstone::balanced(emit,ground);
    sandstone::foreground(emit,ground);
    sandstone::backdrop(emit,ground);
}
} // fins
