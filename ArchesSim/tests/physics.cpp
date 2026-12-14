#include "../physics.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using flight::Cam;
using flight::V;
using sim::Drone;
using sim::Input;
static constexpr Cam start{{-30, 25, 200}, {0,0,1}, {1,0,0}, {0,1,0}};
double dot(V a, V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
double speed(V a) { return std::sqrt(dot(a,a)); }
double distance(V a, V b) { return speed({a.x-b.x,a.y-b.y,a.z-b.z}); }
void sameView(Cam a, Cam b) {
    assert(distance(a.o,b.o)<1e-5);
    assert(distance(a.f,b.f)<1e-5);
    assert(distance(a.r,b.r)<1e-5);
    assert(distance(a.u,b.u)<1e-5);
}
void fly(Drone &d, Input input, int ticks) {
    for (int k=0; k<ticks; ++k) d.step(input);
}

void takeOverMovie() {
    Drone d;
    for (int frame=0; frame<=84*60; ++frame) {
        double t=frame/60.;
        auto c=flight::camera(t);
        auto v=sim::routeVelocity(t);
        d.reset(c,v);
        assert(distance(v,d.vel)<1e-5);
        sameView(c,d.camera());
        d.setAcro(true);
        sameView(c,d.camera());
        d.step({});
        assert(distance(c.f,d.camera().f)<0.03);
        auto after=d.camera();
        d.setAcro(false);
        sameView(after,d.camera());
        assert(distance(after.o,flight::camera(t+1./240.).o)<0.002);
    }
}

void assist() {
    Drone d;
    d.reset(start);
    fly(d,{},2400);
    sameView(d.camera(),start);
    Input keys;
    keys.forward=1;
    fly(d,keys,720);
    assert(d.vel.z>18 && d.vel.z<29 && d.camera().f.y<0);
    assert(std::abs(d.pos.y-start.o.y)<.01);
    keys.boost=true;
    fly(d,keys,720);
    assert(d.vel.z>34);
    keys.brake=true;
    fly(d,keys,480);
    assert(speed(d.vel)<.01 && d.camera().u.y>.999);
    keys={};
    keys.right=1;
    fly(d,keys,360);
    assert(d.vel.x>10 && d.camera().r.y<-.1);
    keys={};
    keys.forward=-1;
    keys.lift=1;
    fly(d,keys,480);
    assert(d.vel.z<-8 && d.vel.y>6);
    fly(d,{},720);
    assert(speed(d.vel)<.01 && d.pos.y>start.o.y+10);
    keys={};
    keys.forward=keys.yaw=1;
    fly(d,keys,220);
    assert(d.vel.x>5 && d.camera().f.x>.75 && d.camera().r.y<-.2);
}

void acro() {
    Drone d;
    d.reset(start,{},true);
    fly(d,{},720);
    assert(speed(d.vel)<.001 && d.camera().f.y>.15);
    float hover=d.throttle;
    Input keys;
    keys.lift=1;
    fly(d,keys,90);
    fly(d,{},240);
    assert(d.vel.y>7 && d.throttle>hover+.1);
    keys.analog=true;
    keys.lift=-1;
    fly(d,keys,720);
    assert(d.vel.y<-8 && d.throttle<.001);
    keys.lift=0;
    fly(d,keys,240);
    assert(std::abs(d.throttle-hover)<.001);

    d.reset(start,{},true);
    keys={};
    keys.right=1;
    bool inverted=false;
    for (int k=0; k<240; ++k) {
        d.step(keys);
        if (d.camera().u.y<-.9) { inverted=true; break; }
    }
    assert(inverted && d.vel.x>0);
    fly(d,{},240);
    assert(d.camera().u.y<-.65 && d.vel.y<-8);
    keys.brake=true;
    fly(d,keys,480);
    assert(d.acro && d.camera().u.y>.85 && speed(d.vel)<.01);
    fly(d,{},240);
    assert(speed(d.vel)<.01 && std::abs(d.throttle-hover)<.001);
}

void controls() {
    Drone d;
    d.reset(start);
    Input pad;
    pad.analog=true;
    pad.forward=pad.right=pad.yaw=pad.lift=.05f;
    fly(d,pad,2400);
    sameView(d.camera(),start);
    pad.forward=.5f;
    fly(d,pad,720);
    assert(d.vel.z>5 && d.vel.z<11);
    assert(std::abs(d.pos.x-start.o.x)<.01 && std::abs(d.pos.y-start.o.y)<.01);

    Input keys;
    keys.forward=1;
    d.reset(start,{},true);
    fly(d,{},720);
    double initial=d.camera().f.y;
    fly(d,keys,12); // brief tap changes attitude without a sudden flip
    assert(d.camera().f.y<initial && d.camera().f.y>initial-.08);
    fly(d,{},120);
    double retained=d.camera().f.y;
    assert(retained<initial-.05 && retained>initial-.20 && d.vel.z>0);
    fly(d,{},240);
    assert(std::abs(retained-d.camera().f.y)<.001);
    d.setAcro(false);
    fly(d,{},720);
    assert(speed(d.vel)<.001 && d.camera().u.y>.9999);
}

void stress() {
    Drone d;
    d.reset(start,{},true);
    Input sticks;
    sticks.analog=sticks.boost=true;
    sticks.forward=.77; sticks.right=-.91; sticks.yaw=.42; sticks.lift=.85;
    for (int k=0; k<240*120; ++k) {
        d.step(sticks);
        Cam c=d.camera();
        assert(std::abs(dot(c.f,c.f)-1)<1e-5 && std::abs(dot(c.r,c.r)-1)<1e-5);
        assert(std::abs(dot(c.u,c.u)-1)<1e-5 && std::abs(dot(c.f,c.r))<1e-5);
        assert(std::abs(dot(c.f,c.u))<1e-5 && std::abs(dot(c.r,c.u))<1e-5);
        assert(std::isfinite(speed(c.o)) && speed(d.vel)<90);
        assert(d.throttle>=0 && d.throttle<=1);
    }
}
int main() {
    takeOverMovie();
    assist();
    acro();
    controls();
    stress();
    std::puts("Physics tests passed");
}
