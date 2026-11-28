#pragma once
#include <algorithm>
#include <array>

namespace volante::record {
// 0E1F8A and 0E1F54 contain the same two phases. The SHARC history traverses
// oldest first, after the just-written slot. 0914BA multiplies each sum by two.
constexpr float phaseA[] = {-.0047532f,-.016602f,.046564f,.23099f,.29712f,.13294f,-.0027347f,-.012077f,-.00091563f};
constexpr float decimator[] = {-.00091563f,-.0047532f,-.012077f,-.016602f,-.0027347f,.046564f,.13294f,.23099f,.29712f,
    .29712f,.23099f,.13294f,.046564f,-.0027347f,-.016602f,-.012077f,-.0047532f,-.00091563f};
template <size_t N>
void push(std::array<float,N>& h, float x) noexcept {
    std::move(h.begin()+1,h.end(),h.begin()); h.back()=x;
}
inline std::array<float,2> upsample(std::array<float,9>& h, float x) noexcept {
    push(h,x);
    std::array<float,2> out{};
    for (size_t i=0;i<h.size();++i) {
        out[0]+=h[i]*phaseA[i]; out[1]+=h[i]*phaseA[8-i];
    }
    return {2*out[0],2*out[1]};
}
inline float soft(float x) noexcept { return 1.5f*x-.5f*x*x*x; }
inline float shapeRecord(float x) noexcept {
    x=soft(soft(std::clamp(x,-1.f,1.f)));
    return .3333329856f*x-.1111110970f*x*x*x;
}
inline float downsample(std::array<float,18>& history, const std::array<float,2>& phases) noexcept {
    push(history,shapeRecord(phases[0]));
    float recorded=0;
    for (size_t i=0;i<history.size();++i) recorded+=history[i]*decimator[i];
    push(history,shapeRecord(phases[1]));
    return recorded;
}
}
