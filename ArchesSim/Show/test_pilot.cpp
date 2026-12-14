// clang++ -std=c++17 -O3 test_pilot.cpp -o /tmp/check_pilot && /tmp/check_pilot
#include "pilot.h"
#include <cassert>
#include <cstdio>

int main(){
    world::build();
    collision::build();
    game::Game g;
    pilot::Pilot ai;
    double distance=0, vmax=0, agl=1e6;
    double roll=0, last=0, peak=0;
    const int expected[]={5,0,1,2,3};
    int passed=0;
    for(int i=0;i<4800;i++) {
        sim::Input u=ai.step(g,i);
        assert(!g.crashes && g.mode==game::Free && g.drone.acro);
        assert(u.analog&&u.radio&&u.angle&&!u.boost&&!u.brake);
        for(float axis:{u.forward,u.right,u.lift,u.yaw}) assert(std::abs(axis)<=1);
        auto p=g.drone.pos;
        int n=g.punches;
        g.tick(u);
        auto cam=g.drone.camera();
        if(g.crashes) std::fprintf(stderr,"Impact at %.4fs\n",(i+1)*game::Step);
        assert(!g.crashes);
        if(n!=g.punches){
            assert(passed<5 && g.passed==expected[passed]);
            passed++;
            double offset=world::len(world::operator-(cam.o,game::gates[g.passed].center));
            std::printf("%.4fs  %s  %.2fm from centre  %.1fkm/h\n",(i+1)*game::Step,
                game::gates[g.passed].name,offset,3.6*world::len(g.drone.vel));
            if(g.passed==5)assert(cam.u.y<-.99);
        }
        assert(!collision::hit(p,cam.o,.8f));
        agl=std::min(agl,double(collision::heightAGL(cam.o)));
        distance+=world::len(world::operator-(cam.o,p));
        vmax=std::max(vmax,3.6*world::len(g.drone.vel));
        double bank=-std::atan2(cam.r.y,cam.u.y)/sim::dynamics::rad;
        if(i>=240*.85 && i<240*2.7) {
            roll+=std::remainder(bank-last,360.);
            peak=std::max(peak,roll);
        }
        last=bank;
    }
    assert(passed==5 && peak>=359 && peak<378);
    std::printf("%.1fm distance, %.1fkm/h peak, %.2fm minimum AGL, %.1f degrees roll\n",distance,vmax,agl,peak);
}
