#include "../physics.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using sim::Drone;
using sim::Input;
constexpr flight::Cam level{{0,80,0},{0,0,1},{1,0,0},{0,1,0}};
static void fly(Drone &d,Input in,int ticks=240) {
    for(int i=0;i<ticks;++i) d.step(in);
}
static Input transmitter() {
    Input in;
    in.radio=true;
    in.lift=2.f*Drone::hover-1.f;
    return in;
}

static void throttleRange(bool acro) {
    Drone d;
    d.reset(level,{},acro);
    auto in=transmitter();
    in.angle=!acro;
    fly(d,in);
    assert(std::abs(d.vel.y)<.001);
    for(float x:{-1.f,-.5f,-.025f,0.f,.025f,.5f,1.f}){
        in.lift=x;
        fly(d,in);
        assert(std::abs(d.throttle-(x+1)*.5f)<1e-5);
    }
    in.analog=true; // RC mapping still takes precedence over gamepad mapping
    in.lift=0;
    fly(d,in);
    assert(std::abs(d.throttle-.5f)<1e-5 && d.vel.y>0);
    in.lift=-1;
    fly(d,in,1200);
    assert(d.throttle==0 && d.vel.y<-10);
}

static void angleFlight() {
    Drone d;
    d.reset(level);
    auto in=transmitter();
    in.angle=true;
    in.forward=1;
    fly(d,in,480);
    auto c=d.camera();
    assert(c.f.y<-.6 && c.u.y>.65 && c.u.y<.8);
    assert(d.vel.z>7 && d.vel.y<-2);
    in.forward=0;
    fly(d,in,360);
    // Level the frame without cancelling momentum or correcting altitude.
    assert(d.camera().u.y>.9999 && d.vel.z>3 && d.vel.y<-1);
    in.right=1;
    fly(d,in,480);
    assert(d.camera().r.y<-.6 && d.vel.x>4);
    in.forward=1;
    fly(d,in,480);
    assert(d.camera().u.y>.65); // diagonal deflection also respects tilt limit
    assert(std::abs(d.camera().f.x)<.001); // no yaw commanded
    in.forward=in.right=0;
    fly(d,in);
    in.yaw=1;
    fly(d,in,100);
    assert(d.camera().u.y>.999 && d.camera().f.x>.75);
    in.yaw=0;
    fly(d,in,120);
    auto f=d.camera().f;
    fly(d,in);
    assert(std::abs(d.camera().f.z-f.z)<.001);
}

static void transitions(){
    Drone d;
    d.reset(level,{},true);
    auto in=transmitter();
    in.angle=true; // Acro wins until switched off
    in.right=1;
    fly(d,in,108);
    in.right=0;
    fly(d,in,240);
    assert(d.camera().u.y<-.8 && d.vel.y<-8);
    d.setAcro(false);
    d.step(in);
    assert(d.camera().u.y<-.75);
    fly(d,in,480);
    assert(d.camera().u.y>.999 && d.vel.y<-4);
    in.lift=1;
    in.forward=1;
    in.brake=true;
    fly(d,in,720);
    assert(d.camera().u.y>.999 && std::abs(d.vel.y)<.01 && std::abs(d.vel.z)<.01);
    assert(std::abs(d.throttle-Drone::hover)<.001);
    in.brake=false;
    fly(d,in);
    assert(d.throttle==1 && d.vel.y>0);
    in={};
    in.angle=true;
    fly(d,in);
    assert(std::abs(d.throttle-Drone::hover)<.001); // no stuck RC throttle
    in.angle=false;
    fly(d,in,720);
    assert(std::abs(d.vel.y)<.01 && std::abs(d.vel.z)<.01);
}

static void keyboardAndGamepad(){
    Drone d;
    d.reset(level);
    Input in;
    in.angle=true;
    in.lift=1;
    fly(d,in,48);
    in.lift=0;
    fly(d,in);
    assert(d.throttle>.5 && d.vel.y>3);
    float held=d.throttle;
    d.setAcro(true);
    fly(d,in);
    d.setAcro(false);
    fly(d,in);
    assert(std::abs(held-d.throttle)<.001);
    in.analog=true;
    fly(d,in);
    assert(std::abs(d.throttle-Drone::hover)<.001);
    in.lift=-1;
    fly(d,in);
    assert(d.throttle==0);
}

int main(){
    throttleRange(false);
    throttleRange(true);
    angleFlight();
    transitions();
    keyboardAndGamepad();
    std::puts("RC, Angle and Acro physics tests passed");
}
