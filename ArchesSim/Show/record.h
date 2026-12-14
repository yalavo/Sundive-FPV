#pragma once
#include "pilot.h"
#include "instruments.h"
namespace show {
enum Output {Mix,Stills,Video};
constexpr int width=1920,height=1080,frames=1200,samples=800;
struct Audio {
    sound::detail::Synth synth;
    std::vector<int16_t> pcm;
    double sq=0;float peak=0;
    void load(){
        FILE *input=fopen("Show/score/score.wav","rb");
        pcm.resize(frames*samples*2);uint32_t head[11];
        if(!input||fread(head,44,1,input)!=1||head[6]!=48000||head[5]!=0x20001||head[10]!=pcm.size()*2||
           fread(pcm.data(),2,pcm.size(),input)!=pcm.size())throw std::runtime_error("Invalid or missing stereo score");
        fclose(input);
    }
    void mix(const game::Sample& p,int frame,bool passed){
        if(passed)sound::gate();
        sound::update(p.throttle,world::len(p.speed),-p.cam.r.y,true);
        float l[samples],r[samples];synth.render(l,r,samples);
        for(int i=0;i<samples;++i){
           int n=frame*samples+i;
           float ramp=std::min({1.f,n/2200.f,(frames*samples-1-n)/16500.f});
           for(int channel:{0,1}){
              int j=2*n+channel;
              float v=1.30f*(pcm[j]/32768.f)+.71f*(channel?r[i]:l[i])*ramp;
              float a=std::abs(v);
              if(a>.84f)v=std::copysign(.84f+.115f*std::tanh((a-.84f)/.115f),v);
              peak=std::max(peak,std::abs(v));sq+=v*v;
              pcm[j]=int16_t(std::lround(v*32767));
           }
        }
    }
    void save(const char *dest){
       uint32_t bytes=uint32_t(pcm.size()*2);
       const uint32_t wav[]={0x46464952,36+bytes,0x45564157,0x20746d66,16,
                          0x00020001,48000,48000*4,0x00100004,0x61746164,bytes};
       FILE *fp=fopen(dest,"wbx");
       if(!fp||fwrite(wav,sizeof(wav),1,fp)!=1||fwrite(pcm.data(),bytes,1,fp)!=1||fclose(fp))
          throw std::runtime_error("Cannot write mix");
       fprintf(stderr,"PCM peak %.2f dB, RMS %.2f dB\n",20*log10(peak),10*log10(sq/pcm.size()));
    }
};
// Capture an app-owned Metal frame at a fixed clock before presenting it.
// The same physics tick that sends the four commands to the simulator also
// supplies the RC panel. No window capture, HID access, or defaults writes.
int capture(const char *path,Output output) {
 try{
    Audio audio;
    CGContextRef ctx=nullptr; NSGraphicsContext *overlay=nil;
    unsigned char *pixels=nullptr;
    NSString *root=str(path);
    if(output==Mix){
       world::build();collision::build();audio.load();
    }else{
       [NSApplication sharedApplication];
       gpu::d=MTLCreateSystemDefaultDevice();
       gpu::load(NSBundle.mainBundle.resourcePath,collision::build,^(int){});
       gpu::targets.resize(width);
       pixels=(unsigned char*)gpu::targets.pixels.contents;
       auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
       ctx=CGBitmapContextCreate(pixels,width,height,8,width*4,cs,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
       CGColorSpaceRelease(cs);
       if(!ctx)throw std::runtime_error("No raster context");
       CGContextTranslateCTM(ctx,0,height);CGContextScaleCTM(ctx,1,-1);
       overlay=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    }
    game::Game g;pilot::Pilot ai;FlightData f;
    flight::Cam prev{};
    auto *log=output==Video?fopen([root stringByAppendingPathComponent:@"sticks.csv"].fileSystemRepresentation,"wx"):nullptr;
    if(log)fprintf(log,"tick,time,throttle,yaw,pitch,roll,speed_kmh,passed\n");
    double distance=0,vmax=0;float minAGL=1000;
    for(int frame=0;frame<frames;++frame)@autoreleasepool{
       f.frame=frame;
       bool cut=frame==0||frame*4==pilot::shots[1].start||frame*4==pilot::shots[2].start;
       if(cut){f.trail.clear();f.latest=-1000;}
       sim::Input command;bool passed=false;
       for(int i=0;i<4;++i){
          int tick=4*frame+i;
          command=ai.step(g,tick);
          auto from=g.drone.pos;
          int before=g.punches;
          g.tick(command);
          if(g.crashes||g.mode!=game::Free||!command.radio)throw std::runtime_error("Invalid take");
          distance+=world::len(world::operator-(g.drone.pos,from));
          vmax=std::max(vmax,world::len(g.drone.vel)*3.6);
          if(g.punches>before){
             ++f.passed;passed=true;f.latest=frame;f.gate=g.passed;
             fprintf(stderr,"gate %d (%s) @ %.5f seconds, up.y %.3f\n",f.passed,game::gates[g.passed].name,(tick+1)/240.,g.drone.camera().u.y);
          }
          if(log)fprintf(log,"%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.4f,%d\n",tick,(tick+1)/240.,.5*(1+command.lift),command.yaw,command.forward,command.right,3.6*world::len(g.drone.vel),f.passed);
       }
       f.add(g,command);minAGL=std::min(minAGL,f.trail.back().agl);
       auto p=g.sample();
       if(output==Mix){audio.mix(p,frame,passed);continue;}
       // Rigid FPV camera mount at 38 degrees on the first take (tall arch)
       // and 31 degrees on the lower two takes. Stock tilt is 18 degrees.
       // Keep every simulated translation and rotation, including inversion.
       float a=(g.place==5?20:13)*sim::dynamics::rad;
       auto fwd=p.cam.f,up=p.cam.u;
       p.cam.f=fwd*std::cos(a)+up*std::sin(a);
       p.cam.u=up*std::cos(a)-fwd*std::sin(a);
       if(cut)prev=p.cam;
       if(output==Stills&&frame%60!=0&&frame!=104&&frame!=99&&frame!=565&&frame!=1199&&frame!=82&&frame!=1053&&frame!=779){
           prev=p.cam;continue;
       }
       gpu::check(gpu::encode(p.cam,prev,frame/60.,1.f/60,width,155,true));
       prev=p.cam;
       // Use a centered widescreen aperture; never squash the perspective.
       memmove(pixels,pixels+((height-pane)/2)*width*4,pane*width*4);
       [NSGraphicsContext saveGraphicsState];NSGraphicsContext.currentContext=overlay;
       top(f,g);bottom(f);
       [NSGraphicsContext restoreGraphicsState];CGContextFlush(ctx);
       if(output==Stills)gpu::save(pixels,width,height,[root stringByAppendingPathComponent:fmt(@"shot%04d.jpg",frame)]);
       else if(fwrite(pixels,width*height*4,1,stdout)!=1)throw std::runtime_error("Capture pipe unavailable");
    }
    if(log)fclose(log);
    if(f.passed!=5)throw std::runtime_error("Missed one or more gates");
    fprintf(stderr,"Visible flight %.1fm, peak %.1f km/h, minimum AGL %.2fm. Passed %d / 5.\n",distance,vmax,minAGL,f.passed);
    if(output==Mix)audio.save(path);
    if(ctx)CGContextRelease(ctx);
    return 0;
 }catch(const std::exception &e){fprintf(stderr,"Capture error: %s\n",e.what());return 1;}
}
} // namespace show
