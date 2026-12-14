#pragma once
#import <AVFoundation/AVFoundation.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>

namespace sound {
namespace detail {
// The mixer converts this fixed stereo render format to the output device format.
constexpr float rate = 48000.f;
constexpr float tau = 6.28318530718f;
enum Cue : unsigned { pass = 1, win = 2, hit = 4 };
static_assert(std::atomic<float>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free);
inline std::atomic<float> power{0}, speed{0}, pan{0};
inline std::atomic<unsigned> enabled{0}, cues{0};
inline AVAudioEngine *engine = nil;

struct Air {
    float low = 0, mid = 0, high = 0;
    float filter(float noise) noexcept {
        // Split the rush of air from the lower-frequency microphone buffeting.
        low  += .006f * (noise - low);
        mid  += .060f * (noise - mid);
        high += .40f * (noise - high);
        return mid - low + .21f * (high - mid);
    }
};

struct Bell {
    int frame = 0;
    float hz = 0, amp = 0, decay = 0, place = 0;
    void play(float frequency, int delayMs, float volume, float position, float seconds) {
        frame = -48 * delayMs;
        hz = frequency;
        amp = volume;
        place = position;
        decay = std::exp(-1.f / (seconds * rate));
    }
    void add(float &l, float &r) noexcept {
        if (amp < .00002f || ++frame <= 0) return;
        const float phase = tau * hz * frame / rate;
        const float note = std::min(1.f, frame / 192.f) * amp *
            (std::sin(phase) + .19f * std::sin(phase * 2.003f));
        amp *= decay;
        l += note * (1 - place);
        r += note * (1 + place);
    }
};

// All DSP state belongs to one source node. Its render block only reads atomics
// and fills the two supplied channels, with no allocations or Objective-C calls.
struct Synth {
    float spin = 0, wind = 0, bank = 0, gain = 0;
    float phases[4] = {0, 2.7f, 5.3f, 1.1f};
    float drift[4] = {};
    Air air[2];
    uint32_t seed = 0xac45e71bu;
    Bell bells[7];
    float impact = 0, grit = 0, thump = 0;

    float noise() noexcept {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed >> 8) * (1.f / 8388608.f) - 1.f;
    }

    void trigger(unsigned events) {
        if (events & hit) {
            for (auto &b : bells) b.amp = 0;
            impact = grit = 1;
            thump = 0;
            return;
        }
        if (events & pass) {
            bells[0].play(880, 0, .14f, -.17f, .075f);
            bells[1].play(1174.66f, 64, .13f, .17f, .100f);
        }
        if (events & win) {
            bells[2].play(587.33f, 0, .16f, -.20f, .20f);
            bells[3].play(739.99f, 90, .14f, .20f, .22f);
            bells[4].play(880, 180, .14f, -.12f, .24f);
            bells[5].play(1174.66f, 300, .16f, .10f, .27f);
            bells[6].play(293.66f, 300, .12f, 0, .30f);
        }
    }

    float motor(int i, float hz) noexcept {
        // Slight detuning and independent load fluctuations break up steady beats.
        constexpr float ratios[] = {.993f, 1.009f, 1.003f, .997f};
        drift[i] += .0009f * (noise() - drift[i]);
        float &p = phases[i];
        p += tau / rate * hz * (ratios[i] + .24f * drift[i]);
        if (p >= tau) p -= tau;
        // Shaft, three-blade pass frequency and upper motor harmonics.
        return .67f * std::sin(p) + .57f * std::sin(3*p) +
            spin * (.18f * std::sin(6*p) + .12f * std::sin(7*p));
    }

    static float limit(float x) noexcept {
        return x / std::sqrt(1.f + 1.44f * x*x);
    }

    bool render(float *left, float *right, unsigned frames) noexcept {
        const bool on = enabled.load() != 0;
        const auto events = cues.exchange(0);
        if (!on && gain <= 0) {
            std::memset(left, 0, sizeof(float)*frames);
            std::memset(right, 0, sizeof(float)*frames);
            return false;
        }
        if (on && events) trigger(events);
        const float target = std::sqrt(power.load());
        const float flow = speed.load();
        const float turn = pan.load();
        for (unsigned i = 0; i < frames; ++i) {
            // Smooth independent of video frame rate. Spool down more slowly than up.
            spin += (target > spin ? .00047f : .00022f) * (target - spin);
            wind += .00030f * (flow - wind);
            bank += .00042f * (turn - bank);
            gain = std::clamp(gain + (on ? 1.f : -1.f) / 480.f, 0.f, 1.f);
            const float hz = (62 + 304*spin + 13*wind) * (1 - .56f*impact);
            const float leftPair = motor(0, hz*(1 + .018f*bank)) + motor(1, hz*(1 + .018f*bank));
            const float rightPair = motor(2, hz*(1 - .018f*bank)) + motor(3, hz*(1 - .018f*bank));
            const float volume = (.091f*spin + .009f*wind) * (1 - impact);
            const float rush = (.40f*wind + .11f*spin) * (1 - impact);
            float l = volume * (leftPair + .44f*rightPair) + rush * air[0].filter(noise());
            float r = volume * (rightPair + .44f*leftPair) + rush * air[1].filter(noise());
            l *= 1 - .24f*bank;
            r *= 1 + .24f*bank;
            if (impact > .00001f) {
                // A short burst of grit and a rapidly falling body resonance.
                thump += tau / rate * (48 + 120*grit);
                const float body = .45f * impact * std::sin(thump);
                l += body + 1.30f * grit * air[0].high + .30f * impact * air[0].mid;
                r += body + 1.30f * grit * air[1].high + .30f * impact * air[1].mid;
                impact *= .99978f;
                grit *= .99932f;
            }
            for (auto &b : bells) b.add(l, r);
            left[i] = gain * limit(l);
            right[i] = gain * limit(r);
        }
        if (!on && gain <= 0) *this = Synth{};
        return true;
    }
};

inline bool attach(AVAudioEngine *graph, [[maybe_unused]] NSError **error) {
    auto synth = std::make_shared<Synth>();
    auto format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:2];
    auto source = [[AVAudioSourceNode alloc] initWithFormat:format
        renderBlock:^OSStatus(BOOL *silent, const AudioTimeStamp *, AVAudioFrameCount frames,
                             AudioBufferList *out) {
            if (out->mNumberBuffers != 2) return -50;
            *silent = !synth->render(static_cast<float *>(out->mBuffers[0].mData),
                                     static_cast<float *>(out->mBuffers[1].mData), frames);
            return 0;
        }];
    [graph attachNode:source];
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270000
    if (@available(macOS 27.0, *)) {
        return [graph connect:source to:graph.mainMixerNode format:format error:error];
    }
#endif
#if __MAC_OS_X_VERSION_MIN_REQUIRED < 270000
    [graph connect:source to:graph.mainMixerNode format:format];
#endif
    return true;
}
} // namespace detail

// Start and stop on the main thread. Device failures leave flight controls active.
inline void start() {
    if (detail::engine.running) return;
    detail::engine = nil;
    @try {
        AVAudioEngine *graph = [AVAudioEngine new];
        AVAudioFormat *device = [graph.outputNode outputFormatForBus:0];
        if (!device.channelCount || !device.sampleRate) return;
        NSError *error = nil;
        if (detail::attach(graph, &error) && [graph startAndReturnError:&error]) detail::engine = graph;
        else NSLog(@"Audio disabled: %@", error.localizedDescription);
    } @catch (NSException *exception) {
        NSLog(@"Audio disabled: %@", exception.reason);
    }
}

inline void update(float throttle01, float speedMps, float bankNormalized, bool audible) {
    detail::power = std::clamp(std::isfinite(throttle01) ? throttle01 : 0.f, 0.f, 1.f);
    detail::speed = std::clamp(std::isfinite(speedMps) ? speedMps / 48.f : 0.f, 0.f, 1.f);
    detail::pan = std::clamp(std::isfinite(bankNormalized) ? bankNormalized : 0.f, -1.f, 1.f);
    detail::enabled = audible;
}

inline void crash()  { detail::cues.fetch_or(detail::hit); }
inline void gate()   { detail::cues.fetch_or(detail::pass); }
inline void finish() { detail::cues.fetch_or(detail::win); }
inline void stop() {
    update(0, 0, 0, false);
    detail::cues = 0;
    [detail::engine stop];
    detail::engine = nil;
}
} // namespace sound
