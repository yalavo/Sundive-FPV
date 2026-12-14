// clang++ -std=c++17 -fobjc-arc -O2 tests/audio.mm -framework AVFoundation -framework Foundation -o /tmp/sim-audio
// Run with --engine to also exercise the system's offline Audio Unit mixer.
#include "../sound.h"
#include <cassert>
#include <cstdio>

struct Levels {
    double left = 0, right = 0, peak = 0;
    void sample(double l, double r) {
        assert(std::isfinite(l) && std::isfinite(r));
        left += l*l;
        right += r*r;
        peak = std::max({peak, std::abs(l), std::abs(r)});
    }
};

int main(int argc, char **argv) { @autoreleasepool {
    AVAudioEngine *graph = nil;
    AVAudioPCMBuffer *buffer = nil;
    NSError *error = nil;
    if (argc == 2 && !std::strcmp(argv[1], "--engine")) {
        graph = [AVAudioEngine new];
        auto format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2];
        if (![graph enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline
                                     format:format maximumFrameCount:512 error:&error]) {
            NSLog(@"%@", error);
            return 1;
        }
        if (!sound::detail::attach(graph, &error) || ![graph startAndReturnError:&error]) {
            NSLog(@"%@", error);
            return 2;
        }
        buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:512];
    }
    sound::detail::Synth synth;
    auto render = [&](const char *name, unsigned count) {
        float l[512], r[512];
        Levels v;
        for (unsigned done=0; done<count;) {
            unsigned frames = std::min(512u, count-done);
            if (graph) {
                auto status = [graph renderOffline:frames toBuffer:buffer error:&error];
                assert(status == AVAudioEngineManualRenderingStatusSuccess);
                assert(buffer.frameLength == frames);
                for (unsigned i=0; i<frames; ++i)
                    v.sample(buffer.floatChannelData[0][i], buffer.floatChannelData[1][i]);
            } else {
                synth.render(l, r, frames);
                for (unsigned i=0; i<frames; ++i) v.sample(l[i], r[i]);
            }
            done += frames;
        }
        v.left = std::sqrt(v.left/count);
        v.right = std::sqrt(v.right/count);
        std::printf("%-10s RMS %.4f / %.4f  peak %.4f\n", name, v.left, v.right, v.peak);
        assert(v.peak < .85);
        return v;
    };
    auto silent = render("startup", 1024);
    assert(silent.peak == 0);
    sound::update(.4f, 0, 0, true);
    auto hover = render("hover", 48000);
    assert(hover.left > .025 && hover.left < .1);
    sound::update(1, 48, 1, true);
    auto right = render("right", 48000);
    assert(right.right > 1.2*right.left && right.right > hover.right);
    sound::update(1, 48, -1, true);
    auto left = render("left", 48000);
    assert(left.left > 1.2*left.right);
    sound::update(0, 48, 0, true);
    render("spool down", 48000);
    auto wind = render("wind", 48000);
    assert(wind.left > .02);
    sound::update(0, 0, 0, true);
    render("wind down", 48000);
    auto idle = render("idle", 2048);
    assert(idle.peak < .001);
    sound::gate();
    auto gate = render("gate", 48000);
    assert(gate.peak > .12);
    sound::finish();
    auto finish = render("finish", 48000);
    assert(finish.left > gate.left);
    sound::crash();
    auto crash = render("crash", 24000);
    assert(crash.peak > .4);
    sound::update(1, 48, 1, false);
    render("fade", 512);
    sound::gate();
    auto mute = render("mute", 4096);
    assert(mute.peak == 0);
    sound::update(NAN, INFINITY, NAN, true);
    auto resume = render("resume", 2048);
    assert(resume.peak == 0);
    [graph stop];
    sound::stop();
} }
