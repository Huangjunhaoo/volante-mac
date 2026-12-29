#pragma once
#include "Controls.h"
#include "Echo.h"
#include "Performance.h"
#include "Spring.h"

class Processor final : public juce::AudioProcessor,private juce::Timer {
public:
    Processor();
    ~Processor() override {stopTimer();flushProgramWrites();}
    using Param=volante::Param;
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inputMeter{0},wetMeter{0},outputMeter{0};
    std::atomic<bool> clearRequested{false}, muted{false},sos{false},reverse{false},pause{false},brake{false},hold{false},osc{false};
    std::atomic<int> sosState{0},selected{0},loaded{-1};
    void splice() {spliceRequests.fetch_add(1);}
    std::atomic<bool> saveArmed{false};
    void favoriteTap();
    void tap() {if(saveArmed.exchange(false)) return; tapRequested.store(juce::Time::getMillisecondCounterHiRes());}
    void storeFavorite(int slot);
    void recallFavorite(int slot);
    bool hasSlot(int slot) const {return slot>=0 && slot<slots && patches[slot].valid.load();}
    static constexpr int slots=300, manual=127;
    bool saveProgram(int slot,const juce::String& name);
    bool renameProgram(int slot,const juce::String& name);
    bool removeProgram(int slot);
    bool programEdited() const;
    juce::String programName(int slot) const;
    std::atomic<unsigned> bankRevision{0};
    float value(Param p) const noexcept {return raw[p]->load();}
    bool usesHostAudio() const noexcept {return wrapperType==wrapperType_AudioUnit;}
    float timeOverrideMs() const noexcept {
        const float tempo=hostTempoMs.load();
        return usesHostAudio() && value(volante::ClockOn)!=0 && tempo>0
            ? std::clamp(tempo,100.f,value(volante::Speed)==0?4000.f:2000.f)
            : value(volante::TapMs);
    }
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void reset() override {clearRequested=true;}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const int in=l.getMainInputChannelSet().size(),out=l.getMainOutputChannelSet().size();
        if(usesHostAudio())return (in==1 || in==2) && out==2;
        return (in==1 || in==2) && (out==1 || out==2);
    }
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    const juce::String getName() const override {return "Volante";}
    int getNumPrograms() override {return slots;}
    int getCurrentProgram() override {return loaded<0?manual:loaded.load();}
    void setCurrentProgram(int n) override {recallFavorite(n);}
    const juce::String getProgramName(int n) override {return programName(n);}
    void changeProgramName(int n,const juce::String& name) override {renameProgram(n,name);}
    bool acceptsMidi() const override {return true;}
    bool producesMidi() const override {return false;}
    double getTailLengthSeconds() const override {return 64;}
    bool hasEditor() const override {return true;}
    juce::AudioProcessorEditor* createEditor() override;
private:
    struct Patch {
        std::atomic<bool> valid{false}, withRouting{false};
        std::array<std::atomic<float>,volante::Count> v{};
    };
    std::array<Patch,slots> patches{};
    std::array<juce::String,slots> titles{}, fileVersions{};
    mutable juce::CriticalSection libraryLock;
    // Split the two publishers so neither a MIDI save nor a panel save has
    // to wait for the other. Only the message thread encodes or writes XML.
    struct SaveBuffer {
        std::atomic<uint64_t> ticket{0};
        std::array<std::atomic<float>,volante::Count> values{};
        std::atomic<bool> withRouting{false};
    };
    struct SavedSlot {
        SaveBuffer midi, panel;
        uint64_t consumed=0; // libraryLock
        juce::ValueTree queued;
    };
    std::array<SavedSlot,slots> savedSlots{};
    std::atomic<uint64_t> serial{0};
    void stageProgramWrites();
    void storeFavoriteImpl(int slot,bool midiSource) noexcept;
    void favoriteTapImpl(bool midiSource) noexcept;
    juce::ValueTree patchTree(int slot) const;
    void restorePatch(juce::ValueTree patch);
    void readLibrary();
    void seedAuditionSlots();
    void seedWarmTape();
    bool writeProgram(int slot,juce::ValueTree patch,bool checkVersion=false);
    void flushProgramWrites();
    void captureManual(bool withRouting);
    std::atomic<bool> pendingLibraryWrite{false};
    std::array<std::atomic<float>*,volante::Count> raw{};
    std::array<juce::RangedAudioParameter*,volante::Count> params{};
    std::array<std::atomic<float>,volante::Count> pending{};
    std::atomic<int> spliceRequests{0};
    std::atomic<double> tapRequested{-1};
    std::atomic<float> hostTempoMs{0};
    float lastTime=-1;
    double lastTap=-1,lastUiTap=-1;
    int64_t frames=0,clockStart=-1;int clocks=0,bank=0;
    float bypassBlend=1;
    bool wasEnabled=true,lastBrake=false;
    std::array<int64_t,3> footDown{-1,-1,-1};
    std::atomic<int> recallSerial{0};int seenRecall=0;
    volante::Echo echo;volante::PerformanceTape tape;volante::SpringTank tank;
    void set(Param,float) noexcept;
    void timerCallback() override;
    void interval(double seconds) noexcept;
    std::array<bool,3> longPress{};
    bool selectedWhileHeld=false;
    void updateFootswitches(int64_t now) noexcept;
    void midi(const juce::MidiMessageMetadata&,int64_t) noexcept;
    void render(juce::AudioBuffer<float>&,int,int,std::array<float,3>&);
    void copyPatch(Patch&) noexcept;
    void loadPatch(const Patch&) noexcept;
};
