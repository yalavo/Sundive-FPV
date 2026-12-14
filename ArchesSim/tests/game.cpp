// CPU-only run of the same course, physics and collision mesh as the app.
#include "../../Arches/world.h"
#include "../game.h"
#include <cstdlib>
#include <cstdio>

using game::Game;
using game::Step;
using game::gates;
using sim::Input;
using world::operator-;
using world::operator+;
using world::operator*;

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr,"game.cpp:%d failed: %s\n",__LINE__,#condition); \
    std::exit(1); } } while (0)

static bool near(flight::V a,flight::V b) {return world::len(a-b)<1e-5f;}
static bool sameView(flight::Cam a,flight::Cam b) {
    return near(a.o,b.o) && near(a.f,b.f) && near(a.r,b.r) && near(a.u,b.u);
}
static void ticks(Game &g,int n,Input in={}) { while(n-- > 0) g.tick(in); }

static void launches(){
    Input w;
    w.forward=1;
    for(int i=0;i<6;++i) {
        Game g;
        g.start(game::Free,i);
        const auto &gate=gates[i];
        ticks(g,240);
        CHECK(!g.started && g.elapsed==0);
        for(int n=0;n<240*4 && g.punches==0;++n) g.tick(w);
        CHECK(g.passed==i && g.punches==1 && g.cue==game::GatePass);
        ticks(g,90,w);
        CHECK(g.crashes==0 && g.punches==1);
        CHECK(world::dot(g.drone.pos-gate.center,gate.normal)>7);
        CHECK(!gate.crossed(gate.center+gate.normal,gate.center-gate.normal,true));
        CHECK(gate.crossed(gate.center+gate.normal,gate.center-gate.normal,false));
        auto miss=gate.center+gate.side()*(gate.halfWidth+1);
        CHECK(!gate.crossed(miss-gate.normal,miss+gate.normal,false));
    }
}

static void movieCourse(){
    Game race,movie;
    race.start(game::Race);
    movie.start(game::Film);
    CHECK(!race.checkGates(gates[1].center-gates[1].normal,gates[1].center+gates[1].normal));
    for(int n=1;n<=84*240 && movie.mode==game::Film;++n) {
        auto from=movie.sample().cam.o;
        movie.tick({});
        auto to=movie.sample().cam.o;
        if(!race.finished){
            race.elapsed=n*Step;
            race.debounce-=Step;
            int index=race.next;
            if(race.checkGates(from,to)){
                CHECK(race.passed==index && race.next==index+1 && race.punches==index+1);
                CHECK(std::abs(race.elapsed-gates[index].time)<2*Step);
            }
        }
    }
    CHECK(race.finished && race.next==6 && race.cue==game::Finish);
    CHECK(race.personalBest && race.record==race.elapsed);
    auto best=race.record;
    race.respawn();
    CHECK(!race.finished && !race.started && race.next==0 && race.punches==0);
    CHECK(race.record==best && race.elapsed==0);
    if(movie.mode==game::Film) movie.tick({});
    CHECK(movie.mode==game::Free && sameView(movie.sample().cam,flight::camera(84)));
}

// Fly the complete race using only discrete control values. A test pilot
// reads the same route points as the HUD and changes keys at 12 Hz.
static void fullRace(){
    Game g;
    g.start(game::Race);
    for(int n=0;n<180*12 && !g.finished && !g.crashes;++n){
        const auto &guide=g.guide;
        CHECK(!guide.points.empty());
        int target=guide.closest(g.drone.pos)+3;
        auto aim=target<int(guide.points.size()) ? guide.points[target]
            : gates[g.next].center+gates[g.next].normal*3.f;
        auto error=(aim-g.drone.pos)*1.8f-g.drone.vel;
        auto key=[](float x){return x>.5f?1.f:(x<-.5f?-1.f:0.f);};
        Input keys;
        keys.right=key(error.x);
        keys.forward=key(error.z);
        keys.lift=key(error.y);
        ticks(g,20,keys);
    }
    std::printf("Race: %d/6 gates, %d crashes, %.2fs, %.1fm\n",
                g.punches,g.crashes,g.elapsed,g.distance);
    CHECK(g.finished && g.punches==6 && g.crashes==0);
    CHECK(g.cue==game::Finish && g.record==g.elapsed);
}

static void checkpoint(){
    Game g;
    Input w,down;
    w.forward=1;down.lift=-1;
    g.start(game::Race);
    ticks(g,50);
    g.paused=true;ticks(g,30,w);g.paused=false;
    CHECK(!g.started && g.elapsed==0);
    for(int n=0;n<240*4 && !g.punches;++n) g.tick(w);
    CHECK(g.punches==1 && g.next==1 && !g.crashes);
    double before=g.elapsed;
    int frames=0;
    while(frames<240*7 && g.crash<=0){g.tick(down);++frames;}
    CHECK(g.cue==game::Impact && g.crashes==1 && g.crash>0 && !g.replay());
    CHECK(std::abs(g.elapsed-before-frames*Step-2.)<1e-8);
    while(frames<240*8 && g.crash>0){g.tick({});++frames;}
    CHECK(g.crash<=0 && g.crashes==1 && g.next==1 && g.history.empty());
    CHECK(sameView(g.live().cam,game::checkpoint(1)) && near(g.live().speed,{}));
    CHECK(std::abs(g.elapsed-before-frames*Step-2.)<1e-8);
    before=g.elapsed;
    g.respawn();
    CHECK(g.elapsed==before+2 && g.crashes==2 && g.next==1);
    CHECK(sameView(g.live().cam,game::checkpoint(1)));
}

static void replay(){
    Game g;
    Input up;
    up.lift=1;
    g.start(game::Free);
    CHECK(!g.replay());
    ticks(g,240*12,up);
    CHECK(g.history.size()==1200 && !g.crashes);
    auto here=g.live();
    auto elapsed=g.elapsed;
    CHECK(g.replay() && g.playing);
    CHECK(sameView(g.sample().cam,g.history.front().cam));
    CHECK(!sameView(g.sample().cam,here.cam));
    ticks(g,240,up);
    CHECK(g.playing && g.elapsed==elapsed && sameView(g.live().cam,here.cam));
    CHECK(g.replay() && !g.playing && sameView(g.sample().cam,here.cam));
    CHECK(g.replay());
    for(int n=0;n<21*240 && g.playing;++n) g.tick(up);
    CHECK(!g.playing && g.elapsed==elapsed);
    CHECK(sameView(g.sample().cam,here.cam) && near(g.sample().speed,here.speed));
    CHECK(g.sample().throttle==here.throttle);
    g.tick(up);
    CHECK(g.elapsed>elapsed && g.sample().cam.o.y>here.cam.o.y);
}

static void takeover(){
    Game g;
    g.start(game::Film);
    ticks(g,20*240); // mid barrel roll
    auto before=g.sample();
    CHECK(!g.replay() && before.cam.u.y<0);
    g.acro();
    CHECK(g.mode==game::Free && g.drone.acro && g.started && g.cue==game::Handoff);
    CHECK(sameView(g.sample().cam,before.cam) && near(g.sample().speed,before.speed));
    g.start(game::Film);
    ticks(g,34*240); // inverted loop
    before=g.sample();
    Input w;
    w.forward=1;
    g.tick(w);
    CHECK(g.mode==game::Free && !g.drone.acro && !g.crashes);
    CHECK(world::len(g.sample().cam.o-before.cam.o)<.2f);
    CHECK(world::len(g.sample().speed-before.speed)<.2f);
    CHECK(world::dot(g.sample().cam.u,before.cam.u)>.99f);
}

int main(){
    world::build();
    collision::build();
    launches();
    movieCourse();
    fullRace();
    checkpoint();
    replay();
    takeover();
    std::puts("Game tests passed");
}
