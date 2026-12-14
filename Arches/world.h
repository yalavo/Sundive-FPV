#pragma once
#include <cmath>
#include <array>
#include <vector>
#include <random>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <thread>
#include <atomic>
#include <numeric>
#include "camera.h"
#include "shrubs.h"
#include "arches.h"
#include "fins.h"
#include "terrain.h"

namespace world {
using namespace std;
using V=flight::V;
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float b){return {a.x*b,a.y*b,a.z*b};}
inline V cross(V a,V b){return {a.y*b.z-b.y*a.z,a.z*b.x-b.z*a.x,a.x*b.y-b.x*a.y};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float len(V a){return sqrtf(dot(a,a));}
inline V unit(V a){auto l=len(a);return l<1e-15f?V{0,1,0}:a*(1/l);}
struct Vertex {V p,n; unsigned color; float ao;};
struct Group {V p;float r; unsigned first,count;};
vector<Group> groups;
vector<Vertex> vertices;
vector<unsigned> indices;
vector<V> route;
unsigned solidN,solidFaces;
void group(unsigned base,unsigned start) {
 if(start==indices.size())return;
 V lo={1e9f,1e9f,1e9f},hi=lo*-1;
 for(int i=base;i<vertices.size();i++){
  V v=vertices[i].p;
  lo={min(lo.x,v.x),min(lo.y,v.y),min(lo.z,v.z)};
  hi={max(hi.x,v.x),max(hi.y,v.y),max(hi.z,v.z)};
 }
 groups.push_back({(lo+hi)*.5f,.5f*len(hi-lo),start,unsigned(indices.size()-start)});
}
void emit(const vector<float>& p,const vector<unsigned>& t,int mat){
 unsigned base=vertices.size(),start=indices.size();int n=p.size()/3;
 if(n<6||!t.size())return;
 vector<int> parent(n,-1);
 auto find=[&](int i){while(parent[i]>=0){int j=parent[i];if(parent[j]>=0)parent[i]=parent[j];i=j;}return i;};
 auto link=[&](int a,int b){a=find(a);b=find(b);if(a!=b){if(parent[a]>parent[b])swap(a,b);parent[a]+=parent[b];parent[b]=a;}};
 for(int i=0;i<t.size();i+=3){link(t[i],t[i+1]);link(t[i+1],t[i+2]);}
 for(int i=0;i<n;i++)vertices.push_back({{p[3*i],p[3*i+1],p[3*i+2]},{},unsigned(mat)<<24,0});
 for(int i=0;i<t.size();i+=3){
  if(-parent[find(t[i])]<min(50,n/3))continue;
  unsigned a=t[i]+base,b=t[i+1]+base,c=t[i+2]+base;
  auto normal=cross(vertices[b].p-vertices[a].p,vertices[c].p-vertices[a].p);
  for(unsigned k:{a,b,c}){vertices[k].n=vertices[k].n+normal;indices.push_back(k);}
 }
 for(int i=base;i<vertices.size();i++)vertices[i].n=unit(vertices[i].n);
 group(base,start);
}
float distancePath(float x,float z){
 float q=1e10f;
 for(V p:route){float a=x-p.x,b=z-p.z;q=min(q,a*a+b*b);}
 return sqrtf(q);
}
inline float earth(float x,float z){return utah::ground(x,z);}
struct Patch {float x,z,w;int samples;float distance;vector<Vertex> data;};
int step(float dist){
 return dist<43?128:dist<91?64:dist<154?32:dist<275?16:dist<570?8:dist<1100?4:2;
}
void terrain(){
 // Grid edges match the coarser neighbour regardless of LOD.
 vector<Patch> tiles;
 const int R=112,span=2*R;
 for(int j=-R;j<R;j++)for(int i=-R;i<R;i++){
  float x=i*32.f-128,z=j*32.f,dist=distancePath(x+16,z+16);
  tiles.push_back({x,z,32.f,step(dist),dist,{}});
 }
 std::atomic_int next{0};
 auto work=[&]{
  for(;;){
   int k=next++;if(k>=tiles.size())break;
   auto &q=tiles[k];int n=q.samples;
   auto& v=q.data;
   v.resize((n+1)*(n+1));
   float s=q.w/n;
   for(int j=0;j<=n;j++)for(int i=0;i<=n;i++){
    float x=q.x+i*s,z=q.z+j*s;
    v[j*(n+1)+i]={{x,earth(x,z),z},{},0,0};
   }
   auto border=[&](int kk,int beg,int delta){
    if(kk<0||kk>=tiles.size())return;
    int m=n/tiles[kk].samples;
    if(m<=1)return;
    for(int i=0;i<n;i+=m)for(int f=1;f<m;f++){
     float a=v[beg+delta*i].p.y,b=v[beg+delta*(i+m)].p.y;
     v[beg+delta*(i+f)].p.y=a+(b-a)*(f*1.f/m);
    }
   };
   border(k-1,0,n+1);border(k+1,n,n+1);border(k-span,0,1);border(k+span,n*(n+1),1);
   for(int j=0;j<=n;j++)for(int i=0;i<=n;i++){
    auto &a=v[j*(n+1)+i];
    if(i==0||i==n||j==0||j==n){
     float x=a.p.x,z=a.p.z,delta=clamp(q.distance*.004f,.22f,3.f);
     a.n=unit({earth(x-delta,z)-earth(x+delta,z),delta*2,earth(x,z-delta)-earth(x,z+delta)});
    }else{int b=j*(n+1)+i;
     a.n=unit({v[b-1].p.y-v[b+1].p.y,s*2,v[b-n-1].p.y-v[b+n+1].p.y});
    }
   }
  }
 };
 vector<thread> threads;for(int i=0;i<10;i++)threads.emplace_back(work);
 for(auto &t:threads)t.join();
 sort(tiles.begin(),tiles.end(),[](const Patch &a,const Patch &b){return a.distance<b.distance;});
 unsigned base=vertices.size(),start=indices.size();
 for(auto &q:tiles){
  unsigned off=vertices.size(),n=q.samples;
  vertices.insert(vertices.end(),q.data.begin(),q.data.end());
  for(unsigned j=0;j<n;j++)for(unsigned i=0;i<n;i++){
    unsigned a=off+j*(n+1)+i,b=a+n+1;
    if((i+j)&1)indices.insert(indices.end(),{a,b,a+1,a+1,b,b+1});
    else indices.insert(indices.end(),{a,b,b+1,a,b+1,a+1});
  }
  if(q.distance<300||vertices.size()-base>75000){group(base,start);base=vertices.size();start=indices.size();}
 }
 group(base,start);
}
unsigned rgb(float r,float g,float b){auto c=[](float a){return (unsigned)clamp(a*255.f+.5f,0.f,255.f);};return c(r)|(c(g)<<8)|(c(b)<<16);}
void scatter(){
 mt19937 rng(67891);auto rnd=[&](){return (rng()>>8)*(1.f/16777216.f);};
 vector<desert::Leaf> patterns[2][3][7];
 for(int far=0;far<2;far++)for(int s=0;s<3;s++)for(int i=0;i<7;i++)
   patterns[far][s][i]=desert::model(s,6442+i*177,far);
 int plants=0,stones=0;
 for(int j=-12;j<=13;j++)for(int i=-17;i<=6;i++){
   float x0=i*32,z0=j*32,dst=distancePath(x0+16,z0+16);
   if(dst>254)continue;
   int total=dst<38?730:dst<85?365:dst<160?210:118;
   unsigned base=vertices.size(),start=indices.size();
   for(int t=0;t<total;t++){
    float x=x0+rnd()*32,z=z0+rnd()*32;
    float region=hypotf(.93f*(x+291),z-222);
    if(region<59&&z<243)continue;
    float patch=utah::relief::n(.045f*x,.046f*z)+.55f*utah::relief::n(.225f*x,.187f*z);
    bool shrub=(t%3)==0;
    if(shrub?patch<-.46f+rnd()*.81f:patch>.86f-rnd()*.93f)continue;
    float y=earth(x,z);
    if(abs(earth(x+.5f,z)-y)+abs(earth(x,z+.5f)-y)>.46f)continue;
    float a=rnd()*6.283185f,c=cosf(a),s=sinf(a);
    if(shrub){
      int species=rnd()<.102f?1:rnd()<.78f?0:2;
      bool far=dst>(species==1?78:50);
      float h=species==1?.92f+2.4f*powf(rnd(),1.48f):species==0?.22f+.77f*rnd():.25f+.43f*rnd();
      if((species==1||h>1.f)&&distancePath(x,z)<4.f)continue;
      float scale=h*(.74f+.43f*rnd()),value=.72f+.67f*rnd(),dry=rnd()*.34f;
      auto &arr=patterns[far][species][int(rnd()*7)];
      for(auto &l:arr){
        V p={x+(l.x*c-l.z*s)*scale,y+h*(l.y-.084f),z+(l.x*s+l.z*c)*scale};
        V n={l.nx*c-l.nz*s,l.ny,l.nx*s+l.nz*c};
        indices.push_back(vertices.size());
        vertices.push_back({p,n,(3u<<24)|rgb(l.r*value+dry*.39f,l.g*value+dry*.12f,l.b*value+dry*.025f),1});
      }
      ++plants;
    }else{
      float w=.047f+powf(rnd(),4)*.54f;
      if(dst>86&&w<.27f)continue;
      if(rnd()<.038f)w*=3.45f;
      if(w>.85f&&distancePath(x,z)<4.f)continue;
      float depth=w*(.51f+.62f*rnd()),h=w*(.35f+.65f*rnd()),v=.74f+.25f*rnd();
      unsigned pigment=(4u<<24)|rgb(v,v,v),id=vertices.size();
      // Broad, low talus with worn shoulders and uneven bedding.
      int N=w>.47f?11:6;
      float slant=(rnd()-.5f)*.42f;
      vertices.push_back({{x+.04f*w,y+.72f*h,z-.14f*w},unit({slant,1,.12f}),pigment,.93f});
      for(int b=0;b<N;b++){
        float angle=(b+.19f*rnd())*6.28318531f/N;
        float u=cosf(angle),l=sinf(angle);
        float ax=c*u*w-s*l*depth,az=s*u*w+c*l*depth;
        float rad=.68f+.24f*rnd(), lift=.37f+.22f*rnd()-slant*ax/w;
        vertices.push_back({{x+rad*ax*.58f,y+h*(.32f+lift*.63f),z+rad*az*.58f},unit({c*u-s*l+slant,1.54f+rnd(),s*u+c*l}),pigment,.96f});
        vertices.push_back({{x+rad*ax,y+h*lift*.54f,z+rad*az},unit({c*u-s*l,.14f+rnd()*.31f,s*u+c*l}),pigment,.84f});
        vertices.push_back({{x+ax,y-.64f*w,z+az},unit({c*u-s*l,-.09f,s*u+c*l}),pigment,.29f});
      }
      for(unsigned b=0;b<N;b++){
       unsigned m=id+1+b*3,l=id+1+(b+1)%N*3;
       indices.insert(indices.end(),{id,l,m,m,l,l+1,m,l+1,m+1,m+1,l+1,l+2,m+1,l+2,m+2});
      }
      ++stones;
    }
   }
   group(base,start);
 }
 fprintf(stderr,"%d juniper/sage/yucca; %d stones\n",plants,stones);
}
void build(){
 for(int i=0;i<=84*4;i++)route.push_back(flight::camera(i/4.).o);
 vertices.reserve(12000000);indices.reserve(42000000);
 archform::build(emit);fins::build(emit,earth);
 fprintf(stderr,"Arches and fins %zu faces\n",indices.size()/3);
 terrain();
 solidN=vertices.size();solidFaces=indices.size()/3;
 fprintf(stderr,"With terrain %d faces\n",solidFaces);
 scatter();
 fprintf(stderr,"Mesh: %zu batches, %zu verts, %zu faces\n",groups.size(),vertices.size(),indices.size()/3);
}
void inspect(){
 float gap=1000,when=0;
 for(int i=0;i<5040;i++){
  float t=i/60.f;V p=flight::camera(t).o;
  float g=p.y-earth(p.x,p.z);if(g<gap){gap=g;when=t;}
  if(g<1.f){fprintf(stderr,"Terrain overlap t=%.3f\n",t);exit(1);}
 }
 fprintf(stderr,"Min ground clearance %.2fm t=%.3fs\n",gap,when);
 float overall=1000;
 for(int i=0;i<5040;i+=4){
  float t=i/60.f;V p=flight::camera(t).o;
  float nearest=1000;
  for(auto &g:groups) {
   if(g.first>=solidFaces*3||len(g.p-p)>g.r+6)continue;
   for(int k=g.first;k<g.first+g.count;k+=3){
    V off=vertices[indices[k]].p-p;
    nearest=min(nearest,dot(off,off));
   }
  }
  if(nearest<overall){overall=nearest;when=t;}
 }
 fprintf(stderr,"Nearest geometry %.2fm t=%.3fs\n",sqrtf(overall),when);
}
}
