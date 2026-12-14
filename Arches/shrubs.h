#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

// Non-indexed, double-sided triangles. Y is up; the root collar sits at y=0.
namespace desert {
struct Leaf { float x,y,z,nx,ny,nz,r,g,b; };
static_assert(sizeof(Leaf)==36, "Use packed_float3 for each of the three attributes");

namespace shrub {
struct V {
    float x,y,z;
    V operator+(V v) const {return {x+v.x,y+v.y,z+v.z};}
    V operator-(V v) const {return {x-v.x,y-v.y,z-v.z};}
    V operator*(float k) const {return {x*k,y*k,z*k};}
    V operator*(V v) const {return {x*v.x,y*v.y,z*v.z};}
};
constexpr V up{0,1,0};
constexpr float tau=6.28318531f;
inline V radial(float a){return {std::cos(a),0,std::sin(a)};}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V unit(V p){
    float l=p.x*p.x+p.y*p.y+p.z*p.z;
    return l<1e-16f?up:p*(1.f/std::sqrt(l));
}
inline V perpendicular(V d){return unit(cross(d,std::abs(d.y)>.85f?V{0,0,1}:up));}
inline V mix(V a,V b,float k){return a+(b-a)*k;}
struct Seed {
    uint32_t s;
    float operator()(float lo=0,float hi=1){
        uint32_t a=(s+=0x9e3779b9u);
        a=(a^(a>>16))*0x7feb352du;
        a=(a^(a>>15))*0x846ca68bu;
        a^=a>>16;
        return lo+(hi-lo)*float(a>>8)*(1.f/16777216.f);
    }
};
struct Plant {
    Seed rng;
    std::vector<Leaf> out;
    explicit Plant(int seed):rng{static_cast<uint32_t>(seed)}{}
    Leaf vertex(V p,V n,V c){
        n=unit(n);
        c=c*std::clamp(.54f+.81f*p.y,.49f,1.f);
        return {p.x,p.y,p.z,n.x,n.y,n.z,c.x,c.y,c.z};
    }
    void tri(Leaf a,Leaf b,Leaf c){out.push_back(a);out.push_back(b);out.push_back(c);}
    // Tapered sprig or twig. Shade by the containing spray instead of the
    // face normal, so thin leaves stay visible from either side.
    void blade(V a,V b,V side,V normal,V color,V tip){
        tri(vertex(a-side,normal-side*2,color*.76f),vertex(a+side,normal+side*2,color),
            vertex(b,normal+up*.38f,tip));
    }
    void twig(V a,V b,float width,V c){
        V d=unit(b-a), side=perpendicular(d);
        side=unit(side+cross(d,side)*rng(-1.3f,1.3f));
        blade(a,b,side*width,unit(b+up*.2f),c,c*1.15f);
    }
    // Consecutive sections share a ring, parallel-transported at each elbow.
    void wood(const V *p,const float *r,int last,int sides,V bark){
        Leaf ring[2][4];
        V ax=perpendicular(unit(p[1]-p[0]));
        for(int i=0;i<=last;++i){
            V tangent=unit(p[std::min(last,i+1)]-p[std::max(0,i-1)]);
            V az=unit(cross(tangent,ax));
            ax=unit(cross(az,tangent));
            auto cur=ring[i%2], prev=ring[1-i%2];
            for(int j=0;j<sides;++j){
                float a=tau*j/sides+.22f*i;
                V n=ax*std::cos(a)+az*std::sin(a);
                cur[j]=vertex(p[i]+n*(r[i]*rng(.86f,1.14f)),n+up*.12f,bark*rng(.8f,1.22f));
            }
            if(i) for(int j=0;j<sides;++j){
                int k=(j+1)%sides;
                tri(prev[j],prev[k],cur[j]);tri(cur[j],prev[k],cur[k]);
            }
        }
    }
    // Ragged, shaded mass under the finer sprays. A low-frequency normal
    // field keeps small crowns from looking like individual flat polygons.
    void mass(V o,V scale,V c,V dir,int sides,int sprays){
        V top=o+(up+dir*.13f)*scale;
        V base=o-(up+dir*.13f)*scale;
        Leaf peak=vertex(top,up+dir*.31f,c*1.09f);
        Leaf low=vertex(base,dir-up*.52f,c*.52f);
        Leaf edge[8];
        float phase=rng(0,tau);
        for(int i=0;i<sides;++i){
            V n=radial(phase+tau*i/sides+rng(-.17f,.17f));
            V p=o+(n*rng(.85f,1.12f)+up*rng(-.24f,.24f))*scale;
            edge[i]=vertex(p,n+dir*.51f+up*.21f,c*rng(.73f,1.02f));
        }
        for(int i=0;i<sides;++i){
            int j=(i+1)%sides;
            tri(peak,edge[j],edge[i]);tri(low,edge[i],edge[j]);
        }
        for(int i=0;i<sprays;++i){
            V n=radial(phase+i*2.399963f+rng(-.28f,.28f));
            V shoot=unit(n+up*rng(-.48f,1.6f)+dir*.36f);
            V side=unit(cross(shoot,unit(up+n*.18f))+up*rng(-.72f,.72f));
            V a=o+shoot*scale*rng(.15f,.61f);
            V b=o+shoot*scale*rng(1.10f,1.58f);
            V fresh=mix(c,V{.60f,.51f,.30f},rng(0,.12f));
            blade(a,b,side*scale*rng(.16f,.47f),shoot+dir*.6f+up*.23f,
                  c*rng(.62f,.91f),fresh*rng(.87f,1.21f));
        }
    }
    void sage(bool far){
        V c=mix(V{.338f,.38f,.28f},V{.497f,.456f,.299f},rng(0,.85f));
        float a=rng(0,tau);
        struct Puff{V o,n,s,col;};
        Puff buds[14];
        for(int i=0;i<14;++i){
            bool outer=i<8;
            V n=radial(a+tau*i/(outer?8:5)+rng(-.21f,.21f));
            V o=n*(outer?rng(.42f,.58f):i==13?.05f:rng(.2f,.345f));
            o.y=outer?rng(.32f,.50f):i==13?.735f:rng(.53f,.70f);
            V s={rng(.205f,.31f),rng(.195f,.266f),rng(.216f,.31f)};
            buds[i]={o,n,s,c*rng(.84f,1.14f)};
        }
        if(far){
            // Offset upper and lower rings preserve a rounded silhouette
            // without spending fine triangles on individual seed heads.
            Leaf rim[5],shoulder[4];
            Leaf base=vertex({0,-.034f,0},up,c*.31f);
            Leaf cap=vertex(buds[13].o+up*.27f,up,buds[13].col*1.06f);
            for(int i=0;i<5;++i){
                V n=radial(a+tau*i/5+rng(-.23f,.23f));
                V v=n*rng(.702f,.913f)+up*rng(.32f,.544f);
                rim[i]=vertex(v,n+up*.12f,buds[i].col*rng(.78f,.98f));
            }
            for(int i=0;i<4;++i){
                V n=radial(a+.13f+tau*i/4+rng(-.21f,.21f));
                V v=n*rng(.297f,.504f)+up*rng(.63f,.835f);
                shoulder[i]=vertex(v,n+up*.77f,buds[i+8].col*rng(.83f,.99f));
            }
            for(int i=0;i<5;++i){
                tri(base,rim[i],rim[(i+1)%5]);
                tri(rim[i],shoulder[i%4],rim[(i+1)%5]);
                if(i<4){
                    tri(shoulder[i],shoulder[(i+1)%4],rim[i+1]);
                    tri(cap,shoulder[(i+1)%4],shoulder[i]);
                }
            }
            return;
        }
        mass({0,.43f,0},{.635f,.44f,.635f},c*.96f,up,8,0);
        for(int i=0;i<14;++i){
            auto &b=buds[i];
            if(i<8) twig({0,-.058f,0},b.o,.032f,{.326f,.277f,.211f});
            mass(b.o,b.s,b.col,b.n*.85f+up*.53f,3,5);
        }
    }
    void juniper(bool far){
        V c=mix(V{.206f,.266f,.164f},V{.343f,.364f,.221f},rng(0,.78f));
        V bark={.373f,.284f,.219f},dry={.425f,.374f,.318f};
        float angle=rng(0,tau);
        V wind=radial(angle), side=cross(up,wind);
        V trunk[]={{0,-.06f,0},wind*.07f+up*.143f,wind*.021f+side*.066f+up*.30f,
                   wind*.109f+side*.035f+up*.45f,wind*.17f+up*.73f};
        const float trunkR[]={.075f,.064f,.052f,.036f,.013f};
        struct Arm {V p[4],n,col;};
        Arm arms[7];
        for(int i=0;i<7;++i){
            V n=radial(angle+i*2.399963f+rng(-.31f,.31f));
            V end=n*(i==6?.075f:rng(.313f,.439f)) +wind*.109f;
            end.y=i==6?.778f:.355f+.057f*i+rng(-.057f,.066f);
            V a=trunk[i<3?1:i<5?2:3];
            V b=mix(a,end,.41f)+cross(up,n)*rng(-.086f,.086f)-up*.034f;
            V d=mix(a,end,.77f)+n*.039f-up*.072f;
            arms[i]={{a,b,d,end},n,c*rng(.88f,1.1f)};
        }
        if(far){
            for(int i=0;i<2;++i){
                V s=i?side:wind;
                blade(trunk[0],trunk[3],s*.071f,s+up*.2f,bark,bark);
                blade(trunk[2],trunk[4],s*.047f,s+up*.2f,bark,bark);
            }
        }else{
            wood(trunk,trunkR,4,4,bark);
            for(int i=0;i<4;++i){
                V n=radial(angle+i*tau*.25f);
                V q=n*rng(.107f,.196f)-up*.017f;
                V s=cross(up,n)*.039f;
                Leaf end=vertex(q,n+up,bark*.76f),root=vertex(trunk[1]+n*.041f,n,bark);
                Leaf a=vertex(s+n*.032f,n+s*11,bark*.63f),b=vertex(n*.053f,n,bark*.93f);
                Leaf d=vertex(n*.032f-s,n-s*11,bark*.66f);
                tri(root,a,b);tri(root,b,d);tri(b,end,d);
            }
        }
        for(auto &arm:arms){
            auto &p=arm.p;
            V n=arm.n;
            if(far){
                twig(p[0],p[3],.039f,bark);
                mass(p[3],{.272f,.229f,.272f},arm.col,n*.7f+up*.51f,3,0);
                continue;
            }
            const float r[]={.036f,.025f,.017f,.007f};
            wood(p,r,3,3,bark);
            V joint=p[1]+n*.137f+up*rng(.008f,.114f)+cross(n,up)*rng(-.17f,.17f);
            V fork=joint+n*.085f+up*.095f;
            twig(p[1],joint,.015f,bark);twig(joint,fork,.009f,dry);
            twig(joint,joint+n*.088f+cross(up,n)*.087f,.005f,dry);
            twig(fork,fork+n*.063f+up*.102f,.004f,dry);
            twig(fork,fork+cross(n,up)*.061f+up*.042f,.004f,dry);
            float phase=rng(0,tau);
            for(int i=0;i<4;++i){
                V direction=radial(phase+i*tau/3+rng(-.37f,.37f));
                V o=p[3]+direction*(i==3?.027f:rng(.077f,.116f));
                o.y+=i==3?.103f:rng(-.076f,.039f);
                V s={rng(.104f,.143f),rng(.086f,.128f),rng(.106f,.149f)};
                twig(p[2],o,.01f,bark);
                mass(o,s,arm.col*rng(.86f,1.16f),direction*.56f+n*.33f+up*.47f,4,14);
            }
        }
    }
    void yucca(bool far){
        V c=mix(V{.31f,.402f,.304f},V{.471f,.485f,.296f},rng());
        float angle=rng(0,tau);
        for(int i=0;i<35;++i){
            float t=(i+.5f)/35.f;
            V n=radial(angle+2.399963f*i+rng(-.145f,.145f));
            V axis=cross(up,n);
            V tip=n*(std::sqrt(1.f-t)*rng(.39f,.62f))+up*((.10f+.91f*t)*rng(.75f,1.13f));
            V mid=tip*.51f+up*(.13f*(1.f-t))+axis*rng(-.062f,.062f);
            V side=axis*rng(.024f,.043f);
            V col=mix(V{.617f,.476f,.301f},c,std::clamp(t*3.f-.38f,0.f,1.f))*rng(.82f,1.1f);
            V root=n*.048f-up*.036f;
            if(far){
                if(i%3==1) blade(root,tip,side*2.34f,n+up*.75f,col*1.08f,col*1.16f);
            }else{
                Leaf left=vertex(mid-side,n-axis*.6f+up*.78f,col*.95f);
                Leaf right=vertex(mid+side,n+axis*.6f+up*.64f,col*.83f);
                tri(vertex(root,n,col*.62f),right,left);
                tri(left,right,vertex(tip,n+up*.89f,col*1.17f));
            }
        }
    }
    void scale(float width){
        float xmin=0,xmax=0,zmin=0,zmax=0,ymax=0;
        for(auto &p:out){
            xmin=std::min(xmin,p.x);xmax=std::max(xmax,p.x);
            zmin=std::min(zmin,p.z);zmax=std::max(zmax,p.z);
            ymax=std::max(ymax,p.y);
        }
        float k=width*2/(xmax-xmin+zmax-zmin);
        for(auto &p:out){
            p.x*=k;p.z*=k;p.y/=ymax;
            V n=unit({p.nx,p.ny*k*ymax,p.nz});
            p.nx=n.x;p.ny=n.y;p.nz=n.z;
        }
    }
};
} // namespace shrub

// 0 sagebrush (178/18), 1 juniper (849/53), 2 yucca (70/12 triangles).
inline std::vector<Leaf> model(int species,int seed,bool far){
    shrub::Plant p(seed);
    if(species==1){p.out.reserve(3*(far?53:849));p.juniper(far);p.scale(1.2f);}
    else if(species==2){p.out.reserve(3*(far?12:70));p.yucca(far);p.scale(1.1f);}
    else {p.out.reserve(3*(far?18:178));p.sage(far);p.scale(1.7f);}
    return std::move(p.out);
}
} // namespace desert
