#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <initializer_list>

// All distances are metres, except in the traced photograph.  Negative is rock.
namespace archform {
namespace geology {
using std::min;
using std::max;
using Emit = void (*)(const std::vector<float>&, const std::vector<unsigned>&, int);
inline float sat(float a) {return min(1.f,max(0.f,a));}
inline float mix(float a,float b,float s) {return a+(b-a)*s;}
inline float ease(float a){return a*a*(3.f-2.f*a);}
inline float fade(float a,float b,float x){return ease(sat((x-a)/(b-a)));}
inline float sq(float x){return x*x;}
inline float trough(float x,float width){float q=sat(1.f-std::abs(x)/width);return q*q;}
inline float join(float a,float b,float radius){
    float t=max(0.f,radius-std::abs(a-b));
    return min(a,b)-.25f*t*t/radius;
}
inline float trim(float a,float b,float radius){return -join(-a,-b,radius);}
inline float hash(std::uint32_t x){
    x^=x>>16; x*=0x7feb352dU; x^=x>>15; x*=0x846ca68bU; x^=x>>16;
    return (float)(int32_t)x*4.65661287e-10f;
}
inline float n(float x,float y,float z){
    const int i=(int)floorf(x),j=(int)floorf(y),k=(int)floorf(z);
    float a=ease(x-i),b=ease(y-j),c=ease(z-k);
    constexpr std::uint32_t p=0x89c132f1U,q=0xc125b123U,r=0xfcc235adU;
    std::uint32_t h=i*p+j*q+k*r;
    return mix(mix(mix(hash(h),hash(h+p),a),mix(hash(h+q),hash(h+q+p),a),b),
               mix(mix(hash(h+r),hash(h+r+p),a),mix(hash(h+r+q),hash(h+r+q+p),a),b),c);
}
struct Point{float x,y;};
using Loop=std::vector<Point>;
struct Shape {
    std::vector<Loop> edges;
    Shape(std::initializer_list<Loop> e):edges(e){}
    float distance(float x,float y) const {
        bool inside=false;
        float d=1e10f;
        for(auto &ring:edges) {
            auto a=ring.back();
            for(auto b:ring){
                float dx=b.x-a.x,dy=b.y-a.y,u=x-a.x,v=y-a.y;
                if((a.y>y)!=(b.y>y) && u<dx*v/dy) inside=!inside;
                float t=sat((dx*u+dy*v)/max(1e-9f,dx*dx+dy*dy));
                d=min(d,sq(dx*t-u)+sq(dy*t-v));
                a=b;
            }
        }
        return inside?-sqrtf(d):sqrtf(d);
    }
};
// Cache the horizontal and vertical profile independently of the depth warp.
struct Outline {
    float left,bottom,scale;
    int w,h;
    std::vector<float> data;
    Outline(const Shape &shape,float x0,float y0,float x1,float y1,float spacing):
        left(x0),bottom(y0),scale(1/spacing),
        w(int((x1-x0)/spacing)+2),h(int((y1-y0)/spacing)+2),data(w*h){
        for(int j=0;j<h;++j)
            for(int i=0;i<w;++i)data[j*w+i]=shape.distance(x0+i*spacing,y0+j*spacing);
    }
    float operator()(float x,float y) const {
        x=(x-left)*scale; y=(y-bottom)*scale;
        int i=std::clamp((int)x,0,w-2),j=std::clamp((int)y,0,h-2);
        float a=sat(x-i),b=sat(y-j);
        const float* p=&data[j*w+i];
        return mix(mix(p[0],p[1],a),mix(p[w],p[w+1],a),b);
    }
};
struct V {float x,y,z;};
// Surface nets.  The local centroid of all zero crossings gives a slightly
// worn edge even where the source profile has an abrupt change of slope.
template<class Field> inline void extract(Emit emit,int tag,V base,V lo,V hi,float step,Field field){
    int w=int((hi.x-lo.x)/step)+2,h=int((hi.y-lo.y)/step)+2,d=int((hi.z-lo.z)/step)+2,wh=w*h;
    std::vector<float> values(wh*d);
    for(int k=0;k<d;++k)for(int j=0;j<h;++j)for(int i=0;i<w;++i)
        values[k*wh+j*w+i]=field(lo.x+step*i,lo.y+step*j,lo.z+step*k);
    std::vector<unsigned> active(wh*2),tri;
    std::vector<float> points;
    int off[8]={0,1,w,w+1,wh,wh+1,wh+w,wh+w+1};
    for(int k=0;k<d-1;++k)for(int j=0;j<h-1;++j)for(int i=0;i<w-1;++i){
        const auto *f=&values[k*wh+j*w+i];
        bool inside=f[0]<0;
        if((f[1]<0)==inside && (f[w]<0)==inside && (f[w+1]<0)==inside &&
           (f[wh]<0)==inside && (f[wh+1]<0)==inside && (f[wh+w]<0)==inside &&
           (f[wh+w+1]<0)==inside) continue;
        float x=0,y=0,z=0,count=0;
        for(int q=0;q<8;++q){
            for(int r=1;r<=4;r*=2){
                if(q&r) continue;
                float a=f[off[q]],b=f[off[q+r]];
                if((a<0)==(b<0))continue;
                float t=a/(a-b);
                x+=(q&1)+(r==1?t:0); y+=((q>>1)&1)+(r==2?t:0); z+=(q>>2)+(r==4?t:0);
                count+=1;
            }
        }
        int id=(k%2)*wh+j*w+i;
        active[id]=(unsigned)(points.size()/3);
        points.push_back(base.x+lo.x+step*(i+x/count));
        points.push_back(base.y+lo.y+step*(j+y/count));
        points.push_back(base.z+lo.z+step*(k+z/count));
        int dz=k%2?wh:-wh;
        auto stitch=[&](int u,int v){
            unsigned a=active[id],b=active[id-u],c=active[id-u-v],e=active[id-v];
            if(!inside)std::swap(b,e);
            bool alt=(i+j+k)&1;
            if(alt)tri.insert(tri.end(),{a,b,e,e,b,c});
            else tri.insert(tri.end(),{a,b,c,a,c,e});
        };
        if(j&&k&&(f[1]<0)!=inside)stitch(w,dz);
        if(k&&i&&(f[w]<0)!=inside)stitch(dz,1);
        if(i&&j&&(f[wh]<0)!=inside)stitch(1,w);
    }
    emit(points,tri,tag);
}
// The tracing uses the arch layer, origin at upper left,
// u = (1188 + 37 * (world.x+291))/2560
// v = (1160 - 38.5 * (world.y-41))/1920
inline void delicate(Emit emit){
    Shape shape{{
        {695,1340},{708,1124},{730,1083},{759,1064},{791,1047},{785,1031},
        {814,1024},{821,1013},{859,1014},{861,961},{868,917},{878,864},{890,840},
        {916,830},{927,825},{922,821},{902,817},{904,780},{911,769},{914,727},
        {908,713},{908,682},{925,635},{928,609},{944,574},{963,546},{963,539},
        {981,523},{981,511},{994,501},{1008,495},{1013,476},{1025,468},
        {1045,437},{1039,431},{1048,414},{1081,406},{1118,399},{1165,395},
        {1196,398},{1238,401},{1244,407},{1292,412},{1333,420},{1343,427},
        {1373,430},{1410,441},{1427,454},{1432,488},{1431,516},{1417,520},
        {1438,549},{1454,562},{1466,581},{1480,597},{1478,610},{1493,625},
        {1496,666},{1518,674},{1525,682},{1550,690},{1555,700},{1576,718},
        {1590,748},{1600,761},{1603,775},{1627,810},{1635,834},{1631,843},
        {1647,867},{1668,930},{1689,966},{1692,981},{1711,1013},{1717,1030},
        {1733,1078},{1739,1140},{1733,1159},{1712,1166},{1717,1176},{1736,1190},
        {1760,1261},{1791,1321},{1825,1444},{1293,1444},{1317,1166},{1324,1131},
        {1335,1120},{1325,1106},{1339,1054},{1355,974},{1366,909},{1378,869},
        {1356,842},{1355,773},{1350,751},{1319,716},{1287,674},{1256,667},
        {1234,654},{1229,624},{1219,617},{1204,617},{1201,611},{1196,611},
        {1189,617},{1154,621},{1121,649},{1108,654},{1105,675},{1091,712},
        {1071,736},{1060,743},{1047,778},{1020,809},{1009,824},{991,829},
        {1003,844},{1015,891},{1051,947},{1063,962},{1064,1013},{1059,1030},
        {1061,1060},{1053,1071},{1033,1078},{1042,1093},{1053,1132},
        {1066,1263},{1094,1340}
    }};
    for(auto &p:shape.edges[0]){p.x=(p.x-1188)/37;p.y=(1160-p.y)/38.5f;}
    Outline profile(shape,-17,-10,21,23,.041f);
    extract(emit,2,{-291,41,228},{-15,-8.5f,-5.3f},{19,22,5.3f},.112f,[&](float x,float y,float z){
        float dist=profile(x,y);
        if(dist>1.2f)return dist;
        float u=1188+37*x,v=1160-38.5f*y;
        float bevel=fade(.5f,3.1f,std::abs(z)),back=fade(0.f,2.4f,z);
        float rough=n(.55f*x,.72f*y,.58f*z);
        float wide=n(.19f*x+10,.28f*y,.35f*z);
        float broken=n(.88f*x,2.7f*y,.95f*z);
        float layer=y+.12f*x+.07f*wide+.02f*rough;
        float high=fade(7.f,17.f,y);
        float crown=fade(15.6f,19.f,layer);
        // The rear contour leans and winds away from the photographed face.
        float t=bevel+.38f*back;
        float contour=profile(x+t*(.28f*wide+.19f*rough+.09f*z),
                              y+t*(.22f*rough+.095f*broken))+
                      t*(.26f-.18f*wide)+.022f*rough+.016f*broken;
        float left=fade(1.f,-4.f,x);
        float throat=left*trough(layer-7.9f,2.9f);
        if (x < -3.f) contour=max(contour,std::abs(x+6.18f+.067f*z)-.76f-1.49f*std::abs(y-8.66f));
        float w=2.85f-.35f*left-.13f*high-.31f*crown-.88f*throat;
        w-=.97f*fade(-8.f,-9.5f,x)*fade(5.f,2.f,y);
        float center=.22f*wide+.22f*sinf(.42f*y+.15f*x)+.25f*left;
        float strata=n(.34f*x,layer*3.95f,.26f*z);
        float skin=.23f*wide+.14f*rough+.067f*broken+.045f*strata;
        float depth=std::abs(z-center)-w+skin*(1+.62f*back);
        // Bedding at the plinth, interlocking capstones, and exposed joints.
        float seam=layer-2.03f;
        float cap=layer-18.77f+.045f*rough;
        float brk=layer-16.8f-.075f*x+.055f*rough;
        float cuts=.47f*trough(seam,.26f)+.23f*trough(layer-8.08f,.27f)
                  +.39f*trough(cap,.26f)+.18f*trough(brk,.21f);
        float face=fade(-.1f,-1.6f,z);
        float joints=trough(x-4.55f+.038f*(y-14)+.077f*rough,.205f)*fade(10.f,12.f,y)
                    +trough(x+7.2f-.28f*(y-6)+.071f*broken,.16f)*fade(3.f,7.f,y)*fade(9.f,8.f,y)
                    +trough(x-2.22f-.18f*(y-19),.13f)*crown;
        float pocket=fade(5.f,1.f,sq((u-1129)/50)+sq((v-530)/30));
        depth+=cuts+face*(.34f*joints+.37f*pocket);
        float rock=trim(contour,depth,1.9f-.58f*high-.64f*throat);
        return rock + (.12f+.32f*back)*cuts + .018f*n(3*x,5*y,3*z);
    });
}
// The broad fins have a rounded weathering envelope.  Differential erosion is
// stronger across the bedding than along it.  The rock is fluted vertically
// where a narrow joint meets a softer bed.
inline float fin(const Outline& profile,float x,float y,float z,
                 float half,float round,float seed,float erosion=1.f){
    float d=profile(x,y),a=std::abs(z)-half;
    if(d>4.8f || a>5.5f)return max(d,a);
    if(max(d,a)<-6.7f)return max(d,a);
    float s=x+seed;
    float broad=n(s*.071f,y*.083f,z*.091f);
    float block=n(s*.197f,y*.15f+13,z*.164f);
    float ledge=y+.044f*x+.05f*z+.27f*broad+.13f*block;
    float strata=n(s*.088f,ledge*.68f,z*.14f);
    float chip=n(s*.55f,ledge*1.25f,z*.65f);
    float vein=n(s*.27f,.042f*ledge,z*.36f);
    float joint=trough(vein+.11f*block,.19f)*fade(-.43f,.52f,block);
    float band=trough(n(s*.044f,ledge*.215f,z*.06f),.18f);
    float apron=fade(.08f,.89f,std::abs(z)/(half+.1f));
    float distort=erosion*(.28f+.72f*apron);
    float dx=distort*(1.77f*broad+.73f*block+.45f*vein+.27f*strata);
    float dy=distort*(1.39f*block+.84f*broad+.25f*strata);
    float edge=profile(x+dx,y+dy);
    float side=a+erosion*(2.f*broad+1.34f*block+.92f*vein+.51f*strata
                           +.88f*joint+.64f*band);
    return trim(edge,side,round)+erosion*(.19f*chip+.14f*strata+.24f*joint+.105f*band);
}
inline void windows(Emit emit){
    Shape shape{{
        {-89,-13},{-86,4},{-85,13},{-82,22},{-79,25},{-77,31},{-72,33},
        {-67,35},{-59,35.8f},{-56,36.3f},{-52,35.5f},{-48,34.7f},{-44,34.8f},
        {-39,33.6f},{-33,33.7f},{-30,34.3f},{-24,33.4f},{-22,31.5f},
        {-20,34},{-17,35},{-15,38},{-12,41.4f},{-8,43.1f},{-3,43.4f},
        {1,42},{4,39},{5,35.8f},{8,34.5f},{10,35.4f},{15,35},{20,34},
        {26,34.7f},{31,34.4f},{34,33.7f},{38,32.3f},{40,32.4f},{42,36.2f},
        {46,40.4f},{50,42.2f},{56,41.5f},{59,40},{62,40.5f},{65,38.5f},
        {68,32},{70,23},{69,20},{72,13},{71,6},{74,-13}
    },{
        {-55,11},{-54,15.3f},{-52,17.7f},{-51,19},{-47,21},{-45,22.5f},
        {-41,23.5f},{-38,23.4f},{-34,21.8f},{-30,20.6f},{-27,17.3f},
        {-25,14},{-25.5f,12},{-29,10},{-30,8},{-36,7.3f},{-44,5.7f},
        {-49,6.1f},{-53,7.2f}
    },{
        {3.6f,10},{5.2f,13.7f},{9,16.6f},{12,20.1f},{18,23.3f},
        {22,24.3f},{26,25.4f},{30,25.6f},{34,24.2f},{37,22.1f},
        {38.7f,19},{38.4f,16},{37,12.8f},{34,11.7f},{32,9.3f},
        {27,7.2f},{22,6.2f},{17,6},{10,4.7f},{6,5.2f}
    }};
    Outline profile(shape,-99,-18,84,51,.25f);
    extract(emit,1,{0,0,0},{-98,-17,-21},{82,50,21},.47f,[&](float x,float y,float z){
        float pier=fade(17.f,3.f,std::abs(x+7))+.84f*fade(35.f,50.f,x);
        float crown=fade(25,40,y);
        float half=8.7f+2.75f*pier+1.4f*fade(7,-5,y)-2.6f*crown+.67f*sinf(x*.21f);
        float axis=1.16f*sinf(.116f*x)-.052f*y+.94f-.98f*pier;
        return fin(profile,x,y,z-axis,half,10.f-3.f*crown,13.5f);
    });
}
inline void doubleArch(Emit emit){
    // Local x=0 on the main opening.  The second span runs along local -z.
    Shape front{{
        {-47,-12},{-45,9},{-42,15},{-43,24},{-41,31},{-38,33},
        {-37,38},{-32,42},{-28,43.6f},{-22,43.2f},{-18,41},{-15,39.7f},
        {-10,39.2f},{-5,39.1f},{1,39.7f},{6,41},{9,42},{14,45.7f},
        {18,47.1f},{23,46.3f},{25,45.4f},{29,47.1f},{33,47.3f},{38,45},
        {43,44.8f},{49,41},{51,37},{55,32},{54,23},{56,16},{59,-12},
        {18,-12},{17,3},{20,9},{21,14.2f},{22.3f,19.1f},{21.5f,23.1f},
        {18,26.6f},{16,29.1f},{12,31.9f},{9,32.8f},{4,34},{-1,34.8f},
        {-5,34.6f},{-10,33},{-12,30.4f},{-15,29.1f},{-18,25},
        {-21.5f,21.4f},{-22.6f,16},{-22,10},{-19,4},{-16,-12}
    }};
    Shape second{{
        {-22,-12},{-22,10},{-18,28},{-12,35},{-6,39},{-2,40.4f},{3,39.7f},
        {7,37.3f},{13,38.6f},{18,37.2f},{23,35.6f},{31,35},{36,36.3f},
        {39,39},{44,42.1f},{50,43.2f},{53,42.7f},{56,40},{58,41},{62,39.2f},
        {65,35},{66,29},{69,24},{71,14},{73,-12},{39,-12},{38,2},
        {40,7},{41.5f,11},{41.2f,15},{39,18.8f},{38,22},{34,25},
        {31,26.6f},{27,27.6f},{22,27.3f},{18,25.6f},{15,22.5f},
        {13.6f,20.6f},{12.4f,15},{13,8},{14,-12}
    }};
    Outline main(front,-55,-20,67,55,.29f),side(second,-30,-20,80,55,.29f);
    extract(emit,1,{-128,0,-116},{-54,-16,-79},{66,54,28},.466f,[&](float x,float y,float z){
        float head=fade(26,44,y),pier=fade(11.f,32.f,std::abs(x));
        float width=6.4f+6.75f*pier+2.3f*fade(9,-6,y)-2.f*head;
        float axis=1.8f*sinf(.135f*x)+.065f*y-1.7f;
        float a=fin(main,x,y,z-axis,width,8.f+4.2f*pier,108.f);
        float extent=8.7f+4.f*fade(32.f,53.f,-z)-1.5f*head;
        float b=fin(side,-z,y,x+28+1.65f*sinf(z*.14f),extent,9.2f,211.f);
        return join(a,b,4.8f);
    });
}
inline void landscape(Emit emit){
    Shape shape{{
        {-58,-11},{-56,6},{-55,12},{-51,14.5f},{-43,15.4f},{-40,16.9f},
        {-35,18.7f},{-30,21.5f},{-27,23.7f},{-22,25.1f},{-17,26.3f},
        {-12,27.1f},{-4,27.6f},{1,27.4f},{6,27.5f},{12,28},
        {16,28.7f},{22,29.3f},{25,30.2f},{30,31.6f},{34,33},{39,33.4f},
        {43,34.6f},{46,34.3f},{50,32.4f},{52,28},{54,25},{55,17},{57,-11},
        {30,-11},{30,5},{32.5f,12},{33.3f,17},{31.6f,19.3f},{30.5f,21},
        {26,22.9f},{22,23.6f},{18,24.9f},{15,25.4f},{9,24.9f},{5,24.8f},
        {1,24.2f},{-6,23.3f},{-12,22},{-17,20.3f},{-21,18.7f},{-26,16.5f},
        {-29,15.1f},{-33,11.8f},{-34,8.5f},{-33,4},{-28,-11}
    }};
    Outline profile(shape,-65,-19,67,43,.19f);
    extract(emit,1,{-239,0,-29},{-64,-15,-19},{64,40,19},.36f,[&](float x,float y,float z){
        float flank=fade(17.f,47.f,std::abs(x));
        float axis=1.8f*sinf(.081f*x+.3f)+.04f*(y-18.f);
        float width=3.5f+5.f*flank+2.8f*fade(12.f,0.f,y)+.52f*sinf(.37f*x);
        return fin(profile,x,y,z-axis,width,3.1f+5.2f*flank,351.6f,.44f+.46f*flank);
    });
}
} // namespace geology
inline void build(void (*emit)(const std::vector<float>&,const std::vector<unsigned>&,int)){
    geology::delicate(emit);
    geology::windows(emit);
    geology::doubleArch(emit);
    geology::landscape(emit);
}
} // namespace archform
