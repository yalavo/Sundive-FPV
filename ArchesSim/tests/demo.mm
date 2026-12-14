// Offline capture of three gameplay excerpts. Both passes run the same controls
// at 240 Hz against the simulator's collision mesh, with one output frame per 4 ticks.
#include "../renderer.h"
#include "../interface.h"
#include "../sound.h"

namespace {
constexpr int width=1920, height=1080, fps=60, samples=48000/fps;
constexpr int race=294, film=race+210, frames=film+336;
using ui::Session;

bool advance(Session &s, int frame) {
    auto &g=s.g;
    sim::Input keys;
    if(frame==0) g.start(game::Free);
    if(frame==race) {
        g.start(game::Race);
        keys.forward=1;
        for(int i=0; i<42*4; ++i) g.tick(keys);
    }
    if(frame==film) {
        g.start(game::Film);
        for(int i=0; i<1119*4; ++i) g.tick({});
    }
    if(frame<race) {
        // W, climb after the arch, then yaw right to bring it back into view.
        keys.forward=frame<147 || frame>=239;
        keys.lift=frame>=131 && frame<167;
        keys.yaw=frame>=135 && frame<238;
    } else if(frame<film) {
        // Hold W and lead the left turn towards the second gate.
        int t=frame-race+42;
        keys.forward=1;
        keys.yaw=t>=158 && t<206 ? -1 : 0;
    }
    auto before=g.punches;
    for(int i=0; i<4; ++i) g.tick(keys);
    if(g.crashes || (frame==race-1 && g.passed!=5) || (frame==film-1 && g.next!=1))
        throw std::runtime_error("Flight missed a gate or hit the scenery");
    if(g.punches!=before) {
        fprintf(stderr,"Frame %d: %s at %.3fs\n",frame,game::gates[g.passed].name,g.elapsed);
        return true;
    }
    return false;
}

void soundtrack(const char *path) {
    world::build();
    collision::build();
    sound::detail::Synth synth;
    Session s;
    std::vector<int16_t> pcm;
    pcm.reserve(frames*samples*2);
    for(int frame=0; frame<frames; ++frame) {
        if(advance(s,frame)) sound::gate();
        auto p=s.g.sample();
        sound::update(p.throttle,world::len(p.speed),-p.cam.r.y,true);
        float l[samples],r[samples];
        synth.render(l,r,samples);
        for(int i=0; i<samples; ++i) {
            int index=frame*samples+i;
            float ramp=std::min({1.f,index/2400.f,(frames*samples-1-index)/9600.f});
            pcm.push_back(int16_t(std::lround(l[i]*32767*ramp)));
            pcm.push_back(int16_t(std::lround(r[i]*32767*ramp)));
        }
    }
    // Standard little-endian stereo PCM on Apple silicon.
    const uint32_t bytes=uint32_t(pcm.size()*2);
    const uint32_t wav[]={0x46464952,36+bytes,0x45564157,0x20746d66,16,
                          0x00020001,48000,48000*4,0x00100004,0x61746164,bytes};
    FILE *fp=fopen(path,"wbx");
    if(!fp || fwrite(wav,sizeof(wav),1,fp)!=1 ||
       fwrite(pcm.data(),bytes,1,fp)!=1 || fclose(fp))
        throw std::runtime_error("Could not write WAV");
}

void video() {
    [NSApplication sharedApplication];
    gpu::d=MTLCreateSystemDefaultDevice();
    if(!gpu::d) throw std::runtime_error("Metal device unavailable");
    gpu::load(@"Assets",collision::build,^(int){});
    Session s;
    s.loading=12;
    s.fps=fps;
    s.page=ui::Flight;
    s.prefs.quality=1;
    s.prefs.lens=1;
    gpu::targets.resize(width);
    auto pixels=gpu::targets.pixels.contents;
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(pixels,width,height,8,width*4,cs,
        kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
    if(!ctx) throw std::runtime_error("HUD context unavailable");
    CGContextTranslateCTM(ctx,0,height);
    CGContextScaleCTM(ctx,1,-1);
    auto overlay=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    flight::Cam prev{};
    for(int frame=0; frame<frames; ++frame) @autoreleasepool {
        advance(s,frame);
        auto cam=s.g.sample().cam;
        if(frame==0 || frame==race || frame==film) prev=cam;
        gpu::check(gpu::encode(cam,prev,frame/double(fps),1.f/fps,width,s.prefs.degrees(),s.prefs.blur));
        prev=cam;
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext=overlay;
        ui::draw(s,nil,NSMakeSize(width,height));
        [NSGraphicsContext restoreGraphicsState];
        CGContextFlush(ctx);
        if(fwrite(pixels,width*height*4,1,stdout)!=1)
            throw std::runtime_error("Encoder stopped reading");
    }
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
}
}

int main(int argc,char **argv) { @autoreleasepool {
    try {
        if(argc==3 && !strcmp(argv[1],"--audio")) soundtrack(argv[2]);
        else if(argc==2 && !strcmp(argv[1],"--video")) video();
        else return 2;
    } catch(const std::exception &e) {
        fprintf(stderr,"%s\n",e.what()); return 1;
    }
} }
