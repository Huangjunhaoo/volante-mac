#pragma once
#include <array>
#include <cstdint>

namespace volante {
using Heads = std::array<float, 4>;
// Rows follow feedback control numbers. Within each row: newest, middle, oldest.
using Histories = std::array<std::array<float, 3>, 4>;
Heads spacing(std::uint8_t internalValue) noexcept;
float normalTimeSeconds(std::uint8_t internalValue) noexcept;
Heads interpolate(const Histories&, float sharedPhase) noexcept;
float feedbackStage(const Heads& samples, const Heads& smoothedGains, float scale) noexcept;
// TYPE=1 common return filter. The caller supplies already updated coefficients.
float filterFeedback(float shapedSum, float repeats, float pole, float& lowState) noexcept;
float smoothHeadGain(float current, float target) noexcept;
float drumMotionProfile(float position,float secondaryPhase) noexcept;

// Engineering monitor for the routing build. Volatile mute resets on device changes.
class RoutingMonitor {
public:
    void prepare(double sampleRate) noexcept;
    void process(float* const* data, int channels, int frames, bool armed, float dB) noexcept;
private:
    float gain = 0, step = 0;
};
}
