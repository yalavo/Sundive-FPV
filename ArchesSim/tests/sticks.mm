// Exercise the real transmitter reader, mapping, game tick and dynamics.
// In-memory HID snapshots only. No hardware, defaults or GUI are used.
#include "../renderer.h"
#include "../transmitter.h"
#include <cassert>
#include <cmath>
#include <cstdio>

struct Rig {
    rx::Control rc;
    game::Game g;
    Rig() {
        rc.list.push_back({"Synthetic RC","synthetic",{
            {0,-2048,2048,"X"},{0,-2048,2048,"Y"},
            {1000,-2048,2048,"Z"},{0,-2048,2048,"Rx"},{0,0,1,"B7"}
        }});
        rc.assigned=rc.list.front().id;
        // Only half the advertised range is usable. Throttle and pitch
        // decrease as their sticks are pushed up.
        rc.active.map.defaults(rc.list.front());
        for(int i=0;i<4;++i) {
            auto &a=rc.active.map.axis[i];
            a.lo=-1000;a.mid=0;a.hi=1000;
            a.reverse=(i==0||i==2);
        }
        rc.active.map.assign(rc.list.front(),4,4);
        assert(rc.connected() && rc.switched());
        g.start(game::Race);
    }
    int &axis(int i){return rc.list.front().channels[i].raw;}
    sim::Input advance(int steps=1){
        sim::Input in;
        for(int i=0;i<steps;++i) {
            in=rc.poll();
            if(in.radio) g.drone.setAcro(rc.activeAcro);
            g.tick(in);
        }
        return in;
    }
};

static void takeoffAndThrottle(bool acro) {
    Rig r;
    r.axis(4)=acro;
    r.axis(2)=-1000; // starts high: must not take off
    r.axis(0)=900;
    assert(!r.advance(240).radio && !r.rc.lowSeen && !r.g.started);
    r.axis(2)=1000;
    assert(!r.advance(240).radio && r.rc.lowSeen && !r.rc.engaged);
    r.axis(2)=900;
    assert(!r.advance(240).radio && r.g.elapsed==0);
    r.axis(0)=0;
    r.axis(2)=200; // 40% level hover
    auto in=r.advance(240);
    assert(in.radio && in.angle && r.rc.engaged && r.g.drone.acro==acro);
    assert(r.g.started && r.g.elapsed>.99 && std::abs(r.g.drone.vel.y)<.001);
    r.axis(2)=-500;
    r.advance(240);
    assert(std::abs(r.g.drone.throttle-.75)<.001 && r.g.drone.vel.y>10);
    r.axis(2)=1000;
    assert(r.advance(240).radio && r.g.drone.throttle==0);
}

static void switchInFlight(){
    Rig r;
    r.advance();
    r.axis(2)=200;
    r.axis(0)=500;r.axis(1)=-500;r.axis(3)=100;
    auto in=r.advance(240);
    assert(in.right==.5f && in.forward==.5f && std::abs(in.yaw-.1f)<.001);
    assert(!r.g.drone.acro && r.g.drone.camera().r.y<-.1 && r.g.drone.camera().f.y<-.1);
    r.axis(0)=r.axis(1)=r.axis(3)=0;
    r.advance(240);
    assert(r.g.drone.camera().u.y>.999 && r.g.drone.vel.y<0);
    r.axis(4)=1;r.axis(0)=1000;
    r.advance(108);
    r.axis(0)=0;
    r.advance(240);
    assert(r.g.drone.acro && r.g.drone.camera().u.y<-.85 && r.g.drone.vel.y<-8);
    r.axis(4)=0;
    r.advance(480);
    assert(!r.g.drone.acro && r.g.drone.camera().u.y>.999);
    assert(std::abs(r.g.drone.throttle-.4)<.001);
}

static void lossAndReconnect() {
    Rig r;
    r.advance();
    r.axis(2)=-700;
    assert(r.advance().radio && r.rc.engaged);
    auto saved=r.rc.list;
    r.rc.list.clear();
    auto in=r.rc.poll();
    assert(!r.rc.connected() && !r.rc.engaged && !r.rc.lowSeen);
    assert(!in.radio && !game::Game::moving(in));
    r.rc.list=saved;
    assert(r.rc.connected() && !r.rc.poll().radio);
    r.axis(2)=1000;
    assert(!r.rc.poll().radio);
    r.axis(2)=-700;
    assert(r.rc.poll().radio);
    r.rc.list.front().channels.pop_back(); // missing assigned switch
    assert(!r.rc.poll().radio && !r.rc.engaged);
}

static void optionalSwitch() {
    Rig r;
    auto &map=r.rc.active.map;
    auto &d=r.rc.list.front();
    map.assign(d,4,-1);
    r.rc.activeAcro=true;
    assert(!r.rc.switched() && r.rc.connected());
    r.advance();
    r.axis(2)=200;
    r.advance(12);
    assert(r.g.drone.acro);
    d.channels.push_back({-1000,-1000,1000,"Slider"});
    map.assign(d,4,5);
    r.advance();
    assert(!r.g.drone.acro);
    r.axis(5)=1000;
    r.advance();
    assert(r.g.drone.acro);
    r.axis(5)=0; // middle detent retains the previous mode
    r.advance();
    assert(r.g.drone.acro);
    map.axis[4].reverse=true;
    r.axis(5)=1000;
    r.advance();
    assert(!r.g.drone.acro);
}

static void centeredThrottle() {
    Rig r;
    r.advance();
    r.axis(2)=0; // exactly 50% throttle, other axes numerically zero
    auto in=r.advance(240);
    assert(in.radio && in.lift==0 && in.yaw==0 && in.right==0 && in.forward==0);
    assert(r.g.started && r.g.drone.vel.y>0 && r.g.drone.throttle==.5f);
}

// Two open-loop RC inputs for the same approach, starting at the normal
// Free Flight spawn. Angle holds a pitch command. Acro holds the resulting
// attitude after a brief pitch pulse. No position or velocity corrections.
static void delicateArch(bool acro) {
    Rig r;
    r.g.start(game::Free);
    const auto &gate=game::gates[5];
    assert(r.g.place==5 && r.g.drone.pos.z==gate.center.z-35.f);
    r.axis(4)=acro;
    r.advance(60); // demonstrate low throttle before engaging
    assert(r.rc.lowSeen && !r.g.started);
    r.axis(2)=146; // 42.7% throttle, enough to support about 29 degrees of tilt
    r.axis(1)=acro ? -500 : -740;
    double time=0;
    float dy=0,speed=0;
    for(int tick=0;tick<8*240;++tick){
        if(acro && tick==62) r.axis(1)=0;
        auto in=r.advance();
        assert(in.radio && r.g.drone.acro==acro);
        if(r.g.crashes) break;
        if(!time && r.g.punches==1){
            time=r.g.elapsed;
            dy=r.g.drone.pos.y-gate.center.y;
            speed=r.g.drone.vel.z;
        }
        if(r.g.drone.pos.z>=gate.center.z+8.f) break;
    }
    std::printf("RC %s Delicate Arch: %.3f s to gate, vertical offset %+.2f m, "
                "%.1f m/s, %.2f m beyond, %d crashes\n",
                acro?"Acro":"Angle",time,dy,speed,r.g.drone.pos.z-gate.center.z,r.g.crashes);
    assert(time>0 && r.g.passed==5 && r.g.punches==1 && !r.g.crashes);
    assert(std::abs(dy)<1.f && speed>5 && r.g.drone.pos.z>=gate.center.z+8.f);
}

static void learnToggle() {
    Rig r;
    auto &rc=r.rc;
    rc.selected=rc.assigned;
    rc.draft=rc.active;rc.draft.map.axis[4]={};
    rc.learn();
    r.axis(1)=900;rc.monitor();
    assert(rc.learning&&rc.draft.map.axis[4].ch==-1);
    r.axis(4)=1;rc.monitor();
    assert(!rc.learning&&rc.draft.map.axis[4].ch==4);
    assert(rc.draft.map.value(rc.list[0],4)==1);
    rc.learn();r.axis(4)=0;rc.monitor();
    assert(rc.draft.map.axis[4].reverse&&rc.draft.map.value(rc.list[0],4)==1);
}

static void mode2(bool remixed) {
    Rig r;
    auto &rc=r.rc;
    rc.selected=rc.assigned;
    rc.draft=rc.active; // keep the independent switch across stick calibration
    rc.active={};
    // Physical stick coordinates, positive right/up. The same sequence
    // should work regardless of HID channel order, direction or trim.
    auto move=[&](int leftX,int leftY,int rightX,int rightY) {
        if(remixed){
            r.axis(0)=17-leftY; r.axis(1)=-24-leftX;
            r.axis(2)=10+rightX; r.axis(3)=32-rightY;
        } else {
            r.axis(0)=rightX; r.axis(1)=rightY;
            r.axis(2)=leftY; r.axis(3)=leftX;
        }
    };
    int row=1;
    rc.confirm(row); // enter the real calibration wizard
    move(0,-1000,0,0); rc.confirm(row);
    move(0,1000,0,0); rc.confirm(row);   // left up: throttle
    move(0,-1000,1000,0); rc.confirm(row); // right right: roll
    move(0,-1000,0,1000); rc.confirm(row); // right up: forward pitch
    move(1000,-1000,0,0); rc.confirm(row); // left right: yaw
    assert(rc.calibrating && rc.wizard.step==5);
    for(int x:{-1000,1000}) for(int y:{-1000,1000}) {
        move(x,y,x,y);
        rc.monitor();
    }
    move(0,-1000,0,0);
    rc.confirm(row);
    assert(!rc.calibrating && rc.wizard.step==6 && row==8);
    rc.active=rc.draft; // use the result in memory, never save user defaults
    assert(rc.connected() && rc.switched() && !rc.poll().radio && rc.lowSeen);
    move(-350,-200,440,670);
    auto dots=rx::mode2(rc.active.map,rc.list.front());
    assert(dots.lx==-.35f && dots.ly==-.2f && dots.rx==.44f && dots.ry==.67f);
    move(0,1000,0,0);
    auto in=rc.poll();
    assert(in.radio && in.lift==1 && !in.right && !in.forward && !in.yaw);
    move(0,-1000,0,0);
    assert(rc.poll().lift==-1);
    for(bool acro:{false,true}) for(int sign:{-1,1}) {
        r.axis(4)=acro;
        int full=1000*sign;
        r.g.start(game::Free);
        move(full,-200,0,0);
        in=r.advance(24);
        assert(r.g.drone.acro==acro && in.yaw==sign && !in.right && !in.forward && in.lift==-.2f);
        assert(r.g.drone.camera().f.x*sign>.15f);
        r.g.start(game::Free);
        move(0,-200,0,full);
        in=r.advance(24);
        assert(in.forward==sign && !in.right && !in.yaw && in.lift==-.2f);
        assert(r.g.drone.camera().f.y*sign<-.15f);
        r.g.start(game::Free);
        move(0,-200,full,0);
        in=r.advance(24);
        assert(in.right==sign && !in.yaw && !in.forward && in.lift==-.2f);
        assert(r.g.drone.camera().r.y*sign<-.15f);
    }
    std::printf("Mode 2 calibration and flight directions passed (%s)\n",
                remixed ? "remixed and reversed" : "AETR");
}

int main(){
    @autoreleasepool {
        takeoffAndThrottle(false);
        takeoffAndThrottle(true);
        switchInFlight();
        lossAndReconnect();
        optionalSwitch();
        centeredThrottle();
        learnToggle();
        mode2(false);
        mode2(true);
        world::build();
        collision::build();
        auto p=game::gates[5].center;
        assert(collision::hit(p,{p.x,p.y+50,p.z})); // actual arch overhead
        delicateArch(false);
        delicateArch(true);
        std::puts("Transmitter integration tests passed");
    }
}
