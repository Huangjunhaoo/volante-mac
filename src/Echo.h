#pragma once
#include "Core.h"
#include <vector>

namespace volante {
struct EchoSettings {
    int time = 145, spacingValue = 0, speed = 1, repeats = 220, echoLevel = 200;
    int lowCut = 0, wear = 0, recLevel = 128;
    int medium=0, mechanics=0; // Studio, Drum, Tape
    float tappedSeconds=0; // actual fourth-head time; zero selects the Time knob
    bool oscillate=false, lineInput=false;
    Heads level{1,1,1,1};
    bool earlierTiming = false;
    bool monoSum = true;
    float mix = .52f, outputDb = -12.f;
    std::array<int,4> play = {2,2,2,2};
    std::array<bool,4> feedback = {false,false,false,true};
    Heads pan{};
};

// Relative Studio recording filter, referenced to the calibrated unworn medium.
class StudioWearFilter {
public:
    void configure(int amount,bool startup,int medium=0) noexcept;
    float process(float input) noexcept;
private:
    float step=0, damping=0, stepTarget=0, dampingTarget=0;
    float delay1=0, delay2=0;
};

float echoPlaybackLevel(int knob) noexcept;
int studioRecordWiper(int knob) noexcept;

class Echo {
    friend struct DrumPhaseBench;
public:
    void prepare(double sampleRate);
    void clear() noexcept;
    void configure(const EchoSettings&) noexcept;
    // A mono guitar excites a shared medium. Dry routing is handled by the processor.
    std::array<float,2> processWet(float input) noexcept;
    float wetMix() const noexcept { return mix; }
    float outputGain() const noexcept { return gain; }
private:
    static constexpr int ringSize = 0x2af80;
    static constexpr double dspRate = 96000., normalTicks = 2.*dspRate/4.4;
    float ringRead(int age) const noexcept;
    void mediumStep(float recordSample) noexcept;
    void internalStep(float input) noexcept;
    std::vector<float> ring;
    int write = 0, valid = 0;
    Histories heads{};
    std::array<float,9> preFir{}, writeFir{};
    std::array<float,18> postFir{};
    Heads distance{}, distanceTarget{}, distanceDrive{}, play{}, playTarget{}, fb{}, fbTarget{};
    Heads referenceOffset{};
    std::array<double,4> earlierDistance{};
    Heads left{}, right{}, leftTarget{}, rightTarget{};
    float normalization = 1, normTarget = 1, velocity = 1, speedTarget = 1;
    float repeats = 0, repeatsTarget = 0, mix = 0, mixTarget = 0, gain = 0, gainTarget = 0;
    float center = 1, centerTarget = 1;
    std::array<float,288> stereoHistory{};
    std::array<size_t,4> stereoIndex{};
    float stereoCenter=0, stereoCenterTarget=0;
    float diffuseLeft(float input) noexcept;
    float playbackGain = 1, playbackTarget = 1, bassStep = 0, bassTarget = 0;
    struct LowCutStage {
        float step=0, stepTarget=0, amount=0, amountTarget=0;
        void set(float baseHz,float hz,bool startup) noexcept;
        void advance() noexcept;
        float process(float input,float& low) const noexcept;
    };
    LowCutStage playbackCut,returnCut;
    StudioWearFilter wear;
    struct Motor {
        void configure(int amount,int medium,int speed,bool initial) noexcept;
        float advance(float velocity) noexcept;
        static float nextRandom(uint32_t& state) noexcept;
        float drumShape(float velocity) noexcept;
        void updateMediaNoise() noexcept;
        void updateMediaShape(float velocity) noexcept;
        struct NoiseFilter {
            float band=0,low=0;
            float highpass(float input,float step,float damping) noexcept;
        };
        float slow=0,slowTarget=0,quadrature=0,noiseDepth=0,noiseInput=0;
        float noiseBand=0,noiseLow=0,noiseHigh=0,rateJitter=0;
        double phase=0;
        uint32_t rateSeed=1,noiseSeed=1;
        int divider=0,rateTicks=0,noiseTicks=0,noisePeriod=0;
        bool enabled=false;
        int type=0,knob=-1,speedMode=-1,stepTicks=0,stepPeriod=1,cycleIndex=0;
        float whiteDepth=0,stepDepth=0,stepInput=0,texture=0,pitched=0;
        float secondaryPhase=0,cycleRate=15,drumX=1,drumY=0,drumScale=1;
        float speedScale=1.2f,resonanceStep=.04f;
        uint32_t whiteSeed=1,stepSeed=1;
        NoiseFilter rumble,resonance,steps;
    } motor;
    float colour=0,colourTarget=0, lowBody=0;
    float drumBlend=0,drumTarget=0,tapeBlend=0,tapeTarget=0,mediumInputLow=0,mediumReturnLow=0,drumPole=.086f;
    std::array<float,3> loopBands{};
    std::array<float,3> drumReturnDelay{};
    float drumReturnFraction=0;
    struct ReturnBand {
        float first=0, second=0;
        float process(float input, float numerator, float a1, float a2) noexcept;
    };
    ReturnBand drumMid, drumUpper;
    float recordGain=1, recordGainTarget=1;
    float wearPreemphasis=0, wearPreemphasisTarget=0, wearInputLow=0;
    std::array<float,2> playbackCutLow{};
    float returnCutLow=0;
    float feedbackPole=.9949f, feedbackPoleTarget=.9949f;
    float feedbackLow = 0, feedbackReturn = 0, recordLow = 0, recordBass = 0;
    float recordTreble = 0, envelope = 0, headFilter = 0, previousWrite = 0, previousInput = 0;
    std::array<float,2> previousWet{}, currentWet{};
    // Centred 13-tap output response sits inside the measured playback delay.
    std::array<std::array<float,2>,64> playbackDelay{};
    size_t playbackIndex=0;
    double hostStep = 2, hostPhase = 0, mediumPhase = 0;
    bool initial = true;
    bool useEarlierGeometry = false;
};
}
