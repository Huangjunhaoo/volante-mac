#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "BinaryData.h"
#include "SpringWeights.h"

namespace volante {
class SpringTank {
public:
    static constexpr int quantum=256;
    void prepare(double rate) {
        juce::WavAudioFormat wav;
        const char* data[]={BinaryData::springshort_wav,BinaryData::spring32_wav,BinaryData::spring80_wav,BinaryData::spring127_wav,
                            BinaryData::springdelta1_wav,BinaryData::springdelta2_wav};
        const int sizes[]={BinaryData::springshort_wavSize,BinaryData::spring32_wavSize,BinaryData::spring80_wavSize,BinaryData::spring127_wavSize,
                           BinaryData::springdelta1_wavSize,BinaryData::springdelta2_wavSize};
        for(size_t i=0;i<tanks.size();++i) {
            auto stream=std::make_unique<juce::MemoryInputStream>(data[i],size_t(sizes[i]),false);
            std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(),true));
            jassert(reader!=nullptr);
            if(!reader) return;
            // Remove a silent prefix to leave room for the different arrival
            // times of the two drives without delaying the audible return.
            const int prefix=int(std::lround(reader->sampleRate*kernelAdvanceSeconds));
            const int count=int(reader->lengthInSamples)-prefix;
            jassert(count>0);
            juce::AudioBuffer<float> impulse(1,count);reader->read(&impulse,0,count,prefix,true,false);
            auto& conv=tanks[size_t(i)];
            conv.loadImpulseResponse(std::move(impulse),reader->sampleRate,
                juce::dsp::Convolution::Stereo::no,juce::dsp::Convolution::Trim::no,juce::dsp::Convolution::Normalise::no);
            conv.prepare({rate,quantum,1});
        }
        const float dryDelay=float(rate*kernelAdvanceSeconds);
        for(auto* delay:{&directDelay,&headDelay}) {
            delay->setMaximumDelayInSamples(int(std::ceil(dryDelay))+4);
            delay->prepare({rate,quantum,1});
        }
        directDelay.setDelay(dryDelay);
        headPadding=float(rate*(kernelAdvanceSeconds-28./48000.));
        tapeAdvance=float(rate*.25/48000.);
        const double k=std::tan(juce::MathConstants<double>::pi*std::min(4080.,.45*rate)/rate);
        shelfStep=float(k/(1.+k));
        const double directPole=std::tan(juce::MathConstants<double>::pi*std::min(3950.,.45*rate)/rate);
        directShelfStep=float(directPole/(1.+directPole));
        smoothing=float(1.-std::exp(-1./(.012*rate)));reset();
    }
    void reset() noexcept {
        for(auto& tank:tanks) tank.reset();
        directDelay.reset();headDelay.reset();shelfState=directShelfState=0;directHigh=directLow=0;dryTrim=1;returnTrim=1;tapeColour=0;
        active=false;sendGain=0;blend=2.f;
    }
    // Replace fresh guitar samples with the wet spring return.
    void process(float* dry,const float* heads,int n,int spring,int decay,float echoLevel,int medium,int recLevel) noexcept {
        const bool tape=medium==2;
        const float level=spring<=1?0.f:std::pow(spring/255.f,1.5f);
        if(level==0 && std::abs(sendGain)<.00001f) {
            if(active) reset();
            std::fill_n(dry,n,0);return;
        }
        // 090595..0905AD and 090602..090629 share the wet output wiper.
        // The 49% Spring capture measures a 1.17x direct spring return at
        // full Echo Level. Interpolate above the established CC100 reference.
        const auto wiperTrim=[](float v){ return 1.f+.17f*std::max(0.f,(v-.63f)/.37f); };
        const float sharedLevel=std::max(echoLevel,level);
        // 090595..0905AD chooses a common output wiper. A Tape sweep
        // calibrates its response at the user's current Spring setting.
        const float returnTarget=tape?tapeReturnTrim(sharedLevel):1.f;
        const float trimTarget=wiperTrim(sharedLevel)/wiperTrim(level)*directRecordTrim(recLevel);
        const float colourTarget=tape?1.f:0.f;
        // Fresh guitar and returning heads are separate spring drives (0B0D5A..7E).
        // The three single-spring sweeps isolate the medium colour on the fresh drive.
        static constexpr std::array<float,3> highDelta={-.11377f,-.20974f,0.f};
        static constexpr std::array<float,3> lowDelta={.12694f,.72929f,0.f};
        const auto mode=size_t(std::clamp(medium,0,2));
        if(!active) {
            dryTrim=trimTarget;returnTrim=returnTarget;tapeColour=colourTarget;
            directHigh=highDelta[mode];directLow=lowDelta[mode];
        }
        active=true;
        for(int j=0;j<n;++j) {
            dryTrim+=smoothing*(trimTarget-dryTrim);
            tapeColour+=smoothing*(colourTarget-tapeColour);
            directDelay.pushSample(0,dry[j]);
            headDelay.pushSample(0,heads[j]);
            const float direct=directDelay.popSample(0);
            const float deltaDirect=directShelfStep*(direct-directShelfState);
            const float lowDirect=directShelfState+deltaDirect;
            directShelfState=lowDirect+deltaDirect;
            directHigh+=smoothing*(highDelta[mode]-directHigh);
            directLow+=smoothing*(lowDelta[mode]-directLow);
            const float springInput=direct+(directHigh*direct+directLow*lowDirect);
            // Same-sweep measurements place the Tape head excitation just
            // ahead of the playback output. Delay both drives relative to the
            // advanced IR so the fractional head offset is causal at all rates.
            const float head=headDelay.popSample(0,headPadding-tapeAdvance*tapeColour);
            const float drive=dryTrim*springInput+(4.71f+.022f*tapeColour)*head;
            const float delta=shelfStep*(drive-shelfState);
            const float low=shelfState+delta;
            shelfState=low+delta;
            const float coloured=.5013f*drive+(1.0309f-.5013f)*low;
            dry[j]=drive+tapeColour*(coloured-drive);
        }
        for(size_t k=0;k<tanks.size();++k) {
            std::copy_n(dry,n,scratch[k].data());
            float* ptr=scratch[k].data();juce::dsp::AudioBlock<float> block(&ptr,1,size_t(n));
            tanks[k].process(juce::dsp::ProcessContextReplacing<float>(block));
        }
        // Feedback target at 09055B..09056F is affine in sqrt(Decay).
        // The four recorded Decay positions are CC 0, 32, 80 and 127.
        // USER 080195E8 doubles each of these before the DSP square root.
        const float position=std::sqrt(float(std::min(decay,254))/254.f);
        constexpr float shortAnchor=.50196464f, middleAnchor=.79367579f; // sqrt(64/254), sqrt(160/254)
        float target=position/shortAnchor;
        if(position>middleAnchor) target=2.f+(position-middleAnchor)/(1.f-middleAnchor);
        else if(position>shortAnchor) target=1.f+(position-shortAnchor)/(middleAnchor-shortAnchor);
        for(int j=0;j<n;++j) {
            sendGain+=smoothing*(level-sendGain);blend+=smoothing*(target-blend);
            const int base=std::clamp(int(blend),0,2);
            const float f=blend-float(base);
            float out=scratch[base][j]+f*(scratch[base+1][j]-scratch[base][j]);
            const float positionInTable=std::clamp(blend,0.f,3.f)*springSubdivisions;
            const int index=std::min(int(positionInTable),int(springCorrectionWeights.size())-2);
            const float fraction=positionInTable-float(index);
            for(size_t c=0;c<2;++c) {
                const float w0=springCorrectionWeights[index][c];
                const float w1=springCorrectionWeights[index+1][c];
                out+=(w0+fraction*(w1-w0))*scratch[4+c][j];
            }
            returnTrim+=smoothing*(returnTarget-returnTrim);
            dry[j]=sendGain*returnTrim*out;
        }
    }
private:
    static float directRecordTrim(int knob) noexcept {
        // Independently of head recording gain, the direct spring level follows these
        // measured return levels at CC13 = 0, 64, 96 and 127, relative to noon.
        const float k=float(std::clamp(knob,0,254));
        const float db=k<=128?2.f*(1.f-k/128.f):
                       k<=192?-.15f*(k-128.f)/64.f:
                       -.15f+2.65f*(k-192.f)/62.f;
        return juce::Decibels::decibelsToGain(db);
    }
    static float tapeReturnTrim(float level) noexcept {
        // Spring Level uses x^1.5. Bound the adjustment to the interval
        // between the previous 49% Tape capture and the 63% IR reference.
        constexpr float lower=.34733260f, measured=.41554900f, upper=.49701524f;
        const float weight=std::clamp(std::min((level-lower)/(measured-lower),
                                               (upper-level)/(upper-measured)),0.f,1.f);
        return 1.f-.01556f*weight;
    }
    using Convolution=juce::dsp::Convolution;
    std::array<Convolution,6> tanks{
        Convolution{Convolution::NonUniform{512}},Convolution{Convolution::NonUniform{512}},
        Convolution{Convolution::NonUniform{512}},Convolution{Convolution::NonUniform{512}},
        Convolution{Convolution::NonUniform{512}},Convolution{Convolution::NonUniform{512}}};
    std::array<std::array<float,quantum>,6> scratch{};
    static constexpr double kernelAdvanceSeconds=32./48000.;
    using DriveDelay=juce::dsp::DelayLine<float,juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>;
    DriveDelay directDelay,headDelay;
    float headPadding=0,tapeAdvance=0;
    float directShelfStep=0,directShelfState=0,directHigh=0,directLow=0;
    float shelfStep=0,shelfState=0,dryTrim=1,returnTrim=1,tapeColour=0;
    float sendGain=0,blend=.63f,smoothing=.002f;
    bool active=false;
};
}
