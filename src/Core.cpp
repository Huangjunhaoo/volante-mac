#include "Core.h"
#include <algorithm>
#include <cmath>
namespace volante {
Heads spacing(std::uint8_t value) noexcept {
    constexpr Heads nodes[] = {{.25f,.5f,.75f,1}, {.166f,.333f,.666f,1},
                               {.236f,.381f,.618f,1}, {.414f,.643f,.801f,1}};
    const int segment = value < 68 ? 0 : value <= 189 ? 1 : 2;
    constexpr int starts[] = {0,68,189}, lengths[] = {67,121,66};
    const float t = float(value - starts[segment]) / lengths[segment];
    Heads result = {0,0,0,1};
    for (int i=0; i<3; ++i)
        result[i] = (1-t)*nodes[segment][i] + t*nodes[segment+1][i];
    return result;
}
float normalTimeSeconds(std::uint8_t value) noexcept {
    constexpr float table[] = {1,1.2f,1.5f,1.8f,2.2f,2.5f,3,4,5.6f,8,10};
    const float pos = (float(value)/255)*10;
    const auto index = std::min(int(pos),9);
    const float frac = pos - float(index);
    return .2f * ((1-frac)*table[index] + frac*table[index+1]);
}
Heads interpolate(const Histories& history, float t) noexcept {
    const float old = (1-1.5f*t) + (.5f*t)*t;
    const float middle = (t+t) - t*t;
    const float newest = (t*t-t)*.5f;
    Heads out{};
    for (int i=0;i<4;++i)
        out[i] = newest*history[i][0] + (middle*history[i][1] + old*history[i][2]);
    return out;
}
float feedbackStage(const Heads& s, const Heads& g, float scale) noexcept {
    const float sum = s[2]*g[2] + (s[1]*g[1] + (s[0]*g[0] + s[3]*g[3]));
    const float x = std::clamp((sum*.3f)*scale, -.999f, .999f);
    return 1.5f*x - ((.5f*x)*x)*x;
}
float filterFeedback(float shaped, float repeats, float pole, float& lowState) noexcept {
    const float driven=(shaped*1.1f)*repeats;
    lowState=driven*(1.f-pole) + pole*lowState;
    return driven-lowState;
}
float smoothHeadGain(float current, float target) noexcept {
    return .99f*current + .01f*target;
}
float drumMotionProfile(float x,float secondaryPhase) noexcept {
    // 0B1404..143E: two quartic segments gated by the secondary cycle,
    // and a squared tip that is present in both halves.
    if(secondaryPhase<.5f && x>-.3f && x<.6f) {
        const float p=(x+.3f)*(x-.6f);
        return 4.f*p*p;
    }
    if(secondaryPhase>.5f && x>-.5f && x<.99f) {
        const float p=(x+.5f)*(x-.99f);
        return .5f*p*p;
    }
    if(x<-.7f) return 6.f*(x+.7f)*(x+.7f);
    return 0;
}
void RoutingMonitor::prepare(double rate) noexcept {
    gain=0;
    step=1.f/float(std::max(1.,rate*.015));
}
void RoutingMonitor::process(float* const* data, int channels, int frames, bool armed, float db) noexcept {
    const float target = armed && std::isfinite(db) ? std::pow(10.f,std::clamp(db,-60.f,0.f)/20) : 0;
    if (!armed) gain=0;
    for (int n=0;n<frames;++n) {
        gain+=std::clamp(target-gain,-step,step);
        for (int c=0;c<channels;++c) {
            const float x=data[c][n];
            data[c][n]=std::isfinite(x) ? std::clamp(x*gain,-1.f,1.f) : 0.f;
        }
    }
}
}
