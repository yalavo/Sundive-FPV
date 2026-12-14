#pragma once
#include "physics.h"
#include "collision.h"
#include <deque>

namespace game {
using namespace world;
using flight::Cam;
constexpr double Step=1./240;
constexpr float Range=2400, Ceiling=540;
enum Mode { Free, Race, Film };
enum Cue { Silent, GatePass, Impact, Finish, Rewind, Handoff, Restart, Boundary };

struct Gate {
 const char *name;
 V center, normal;
 float halfWidth, halfHeight;
 double time;
 V side() const {return {normal.z,0,-normal.x};}
 Cam spawn(float distance=35) const {return {center-normal*distance,normal,side(),{0,1,0}};}
 bool crossed(V last,V now,bool ordered) const {
   float a=dot(last-center,normal),b=dot(now-center,normal);
   if(!((a<=0 && b>0) || (!ordered && a>=0 && b<0)))return false;
   V rel=last+(now-last)*(a/(a-b))-center;
   float x=dot(rel,side())/halfWidth,y=rel.y/halfHeight;
   return x*x+y*y<=1;
 }
};
constexpr Gate gates[]={
 {"南窗",       {21,15,0},      {0,0,1}, 15,8,10.25},
 {"北窗",       {-40,14,0},     {0,0,-1},13,7,16},
 {"双拱门 · 主跨",{-128,17,-116},{0,0,-1},19,14,23.5},
 {"双拱门 · 侧跨",{-156,15,-143},{-1,0,0},12,11,26.5},
 {"景观拱门",    {-239,14,-29},  {0,0,1}, 28,9,33},
 {"精致拱门",    {-291,47,228}, {0,0,1},  5.5,6,53.5}
};
inline Cam level(Cam cam) {
 V f=unit({cam.f.x,0,cam.f.z});
 return {cam.o,f,{f.z,0,-f.x},{0,1,0}};
}
inline double after(int passed){return (passed==4?39.25:gates[passed].time);}
inline Cam checkpoint(int next){
 if(next==0)return gates[0].spawn(50);
 return level(flight::camera(after(next-1)+.69));
}
inline float margin(V p){return min(Range-hypotf(p.x+130,p.z), Ceiling-p.y);}
inline int nearest(V p){
 int ix=0;float score=1e10;
 for(int i=0;i<6;i++){float d=len(gates[i].center-p);if(d<score){ix=i;score=d;}}
 return ix;
}
// Re-sample the film centreline by distance. The race goes straight through
// the long span, so omit the optional 6.25 second vertical loop there.
struct Guide {
 vector<V> points;
 int active=-1;
 void set(int index) {
   if(active==index)return;
   points.clear();active=index;
   if(index<0||index>5)return;
   if(index==0){
      for(int z=-50;z<0;z+=2)points.push_back(V{21,15,float(z)});
   }else{
      for(double t=after(index-1);t<gates[index].time;t+=1./120){
        auto p=flight::tracking::path(t).toFloat();
        if(points.empty()||len(points.back()-p)>1.94)points.push_back(p);
      }
   }
   points.push_back(gates[index].center);
 }
 int closest(V p) const {
   float best=1e10;int found=0;
   for(int i=0;i<(int)points.size();i++){
     float d=len(p-points[i]);if(d<best){best=d;found=i;}
   }
   return found;
 }
};
struct Sample {Cam cam;V speed;float throttle;};
struct Game {
 Mode mode=Free;
 sim::Drone drone;
 Guide guide;
 bool paused=false, finished=false, started=false, playing=false, personalBest=false;
 double elapsed=0,film=0,distance=0,top=0,record=0,notice=0,crash=0,debounce=0;
 int next=0,place=5,passed=-1,punches=0,crashes=0;
 Cue cue=Silent;
 Cam origin=gates[5].spawn();
 std::deque<Sample> history;
 double playhead=0;
 int movieCounter=0;
 Sample live() const {
    if(mode==Film) {
      auto v=sim::routeVelocity(film);
      return {flight::camera(film),v,clamp(.32f+.009f*len(v)+v.y*.009f,.12f,.93f)};
    }
    return {drone.camera(),drone.vel,drone.throttle};
 }
 Sample sample() const{
   if(playing&&!history.empty()){
     size_t i=min(size_t(playhead),history.size()-1);return history[i];
   }
   return live();
 }
 void say(Cue event,double duration=1.5){cue=event;notice=duration;}
 void resetHistory(){playing=false;playhead=0;history.clear();movieCounter=0;}
 void start(Mode want,int spawn=5) {
   double best=record;*this=Game{};record=best;mode=want;place=spawn;
   origin=want==Race?checkpoint(0):gates[place].spawn();
   drone.reset(origin);
   guide.set(want==Race?0:-1);
 }
 void respawn(bool penalize=true){
   if(finished){start(mode,place);return;}
   if(mode==Film){film=0;return;}
   if(mode==Race && started && penalize){elapsed+=2.;++crashes;}
   drone.reset(mode==Race?checkpoint(next):origin,{},drone.acro);
   crash=0;debounce=.35;resetHistory();
   say(Restart,1.);
 }
 void takeover() {
   if(mode!=Film)return;
   auto s=live();mode=Free;place=nearest(s.cam.o);
   origin=gates[place].spawn();
   drone.reset(s.cam,s.speed);elapsed=distance=top=0;started=true;
   resetHistory();say(Handoff);
 }
 void acro(){
   if(mode==Film)takeover();
   drone.setAcro(!drone.acro);
 }
 bool replay(){
   if(playing){playing=false;return true;}
   if(mode==Film||history.size()<30||crash>0)return false;
   playing=true;playhead=0;return true;
 }
 bool checkGates(V from,V to){
   for(int i=0;i<6;i++){
     if((mode==Race&&next!=i)||(mode==Free&&passed==i&&debounce>0))continue;
     if(!gates[i].crossed(from,to,mode==Race))continue;
     passed=i;++punches;debounce=1;say(GatePass,1.1);
     if(mode==Race) {
       guide.set(++next);
       if(next==6){
         finished=true;
         personalBest=record==0||elapsed<record;
         if(personalBest)record=elapsed;
         say(Finish,2);
       }
     }
     return true;
   }
   return false;
 }
 static bool moving(sim::Input in){
    return in.radio||in.forward||in.right||in.lift||in.yaw;
 }
 void tick(sim::Input in){
   if(paused)return;
   notice=max(0.,notice-Step);
   if(playing){
      playhead+=Step*60.; // 120 Hz capture, half-speed replay
      if(playhead>=history.size())playing=false;
      return;
   }
   if(finished)return;
   if(mode==Film){
     if(moving(in)||in.brake)takeover();
     else{
        film+=Step;
        if(film>=84.){film=84;takeover();}
        return;
     }
   }
   if(crash>0){
      if(mode==Race)elapsed+=Step;
      crash-=Step;if(crash<=0)respawn(false);
      return;
   }
   if(!started&&!moving(in))return;
   started=true;
   debounce-=Step;
   elapsed+=Step;
   V prev=drone.pos;
   drone.step(in,Step);
   V p=drone.pos;
   bool outside=margin(p)<0;
   if(outside||collision::hit(prev,p,.20f)) {
     drone.pos=prev;
     ++crashes;crash=.72;
     if(mode==Race)elapsed+=2;
     say(outside?Boundary:Impact,.72);
     return;
   }
   top=max(top,double(len(drone.vel)));distance+=len(p-prev);
   if((movieCounter++&1)==0){
     history.push_back(live());if(history.size()>1200)history.pop_front();
   }
   checkGates(prev,p);
 }
};
}
