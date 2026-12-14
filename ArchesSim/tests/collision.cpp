#include "../game.h"
#include <chrono>
#include <cstdio>

using world::operator+;
using world::operator*;
using V=flight::V;

// Two solid floors, plus a decorative floor that the aircraft can cross.
bool contactCases() {
    for(float y:{0.f,10.f,5.f}) {
        for(V v : {V{0,y,0}, V{4,y,0}, V{0,y,4}}) {
            world::indices.push_back(unsigned(world::vertices.size()));
            world::vertices.push_back({v,{},0,0});
        }
    }
    world::solidN=6;
    world::solidFaces=2;
    collision::build();
    world::vertices.clear();
    world::indices.clear();
    using collision::hit;
    return hit({1,4,1},{1,-20,1},0) && hit({1,-20,1},{1,4,1}) &&
           hit({1,.2f,1},{1,.2f,1}) && !hit({1,.21f,1},{1,.21f,1}) &&
           hit({-1,.1f,1},{5,.1f,1}) && hit({-.19f,1,1},{-.19f,-1,1}) &&
           !hit({-.15f,1,-.15f},{-.15f,-1,-.15f}) &&
           hit({-.1f,1,-.1f},{-.1f,-1,-.1f}) &&
           !hit({1,1,1},{1,9,1}) && collision::heightAGL({1,7,1})==7 &&
           collision::heightAGL({1,13,1})==3;
}

float clearRadius(V p,V q) {
    float lo=0,hi=32;
    for(int i=0;i<15;++i) {
        float mid=(lo+hi)/2;
        if(collision::hit(p,q,mid)) hi=mid; else lo=mid;
    }
    return lo;
}

int main() {
    using Clock=std::chrono::steady_clock;
    if(!contactCases()) {
        fprintf(stderr,"Synthetic face, edge, corner or vertical ray test failed\n");
        return 1;
    }
    world::build();
    auto start=Clock::now();
    collision::build();
    printf("Indexed %u solid triangles in %.1f ms\n",world::solidFaces,
           std::chrono::duration<double,std::milli>(Clock::now()-start).count());
    std::vector<world::Vertex>().swap(world::vertices);
    std::vector<unsigned>().swap(world::indices);
    bool passed=true;
    game::Guide guide;
    for(int i=0;i<6;++i) {
        guide.set(i);
        for(size_t j=1;j<guide.points.size();++j)
            if(collision::hit(guide.points[j-1],guide.points[j],1.f)) {
                fprintf(stderr,"Race guide blocked on leg %d, segment %zu\n",i+1,j);
                passed=false;
            }
    }
    // At long range the renderer uses much coarser terrain triangles.
    // The AGL reading must agree with the actual collision surface there.
    for(float x:{-2250.f,-850.f,675.f,1750.f}) {
        V p{x,500,381.25f};
        float gap=collision::heightAGL(p);
        if(gap<=1 || collision::hit(p,p+V{0,1-gap,0}) ||
           !collision::hit(p,p+V{0,-1-gap,0})) {
            fprintf(stderr,"Inconsistent distant height reading at x=%.1f m\n",x);
            passed=false;
        }
    }
    for(auto gate:game::gates) {
        V center=flight::camera(gate.time).o;
        V spawn=gate.spawn().o;
        V exit=center+gate.normal*10.f;
        float lo=clearRadius(spawn,exit);
        printf("t=%5.2fs   spawn=(%g,%g,%g)  AGL=%.2fm  clear radius through exit=%.2fm\n",
               gate.time,spawn.x,spawn.y,spawn.z,collision::heightAGL(spawn),lo);
        if(lo<1 || !collision::hit(center,center+V{0,50,0}) ||
           !gate.crossed(spawn,exit,true)) passed=false;
    }
    float initial=clearRadius(game::checkpoint(0).o,{21,15,10});
    printf("Initial approach clear radius=%.2fm\n",initial);
    if(initial<1) passed=false;
    for(int i=1;i<6;++i) {
        auto cam=game::checkpoint(i);
        float point=clearRadius(cam.o,cam.o);
        float forward=clearRadius(cam.o,cam.o+cam.f*10.f);
        printf("Checkpoint %d (%.2f,%.2f,%.2f) AGL=%.2fm, clear radius=%.2fm, next 10m=%.2fm\n",
               i,cam.o.x,cam.o.y,cam.o.z,collision::heightAGL(cam.o),point,forward);
        if(point<1 || forward<.2f) passed=false;
    }
    float lowest=1000;
    V prev=flight::camera(0).o;
    start=Clock::now();
    constexpr int count=84*240;
    for(int i=1;i<=count;++i) {
        V next=flight::camera(i/240.).o;
        float agl=collision::heightAGL(next);
        lowest=std::min(agl,lowest);
        if(collision::hit(prev,next) || agl<.2f) {
            printf("Route blocked t=%.4f s\n",i/240.);
            passed=false;
            break;
        }
        prev=next;
    }
    printf("%d route samples at 240 Hz, minimum AGL=%.2fm, %.2f us/sample\n",count,lowest,
           std::chrono::duration<double,std::micro>(Clock::now()-start).count()/count);
    return passed ? 0 : 1;
}
