#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
namespace volante {
enum Param {Time,Spacing,EchoLevel,LowCut,Wear,TimingRef,OutputMode,Repeats,Mix,Speed,Input,OutputDb,
    Play1,Fb1,Pan1,Play2,Fb2,Pan2,Play3,Fb3,Pan3,Play4,Fb4,Pan4,RecLevel,
    Medium,Mechanics,Spring,Decay,Ramp,SosRepeats,SosLevel,Level1,Level2,Level3,Level4,
    Enabled,EchoOn,SpringOn,Persist,KillDry,LineInput,ClockOn,GlobalTime,TapMs,MidiChannel,Count};
struct ControlSpec {const char* id;const char* name;float low,high,initial;const char* choices=nullptr;};
inline constexpr ControlSpec controls[Count]={
    {"time","Time",0,255,145},{"spacing","Spacing",0,255,0},{"echoLevel","Echo level",0,255,200},
    {"lowCut","Low cut",0,255,0},{"wear","Wear",0,255,0},{"timingReference","Timing reference",0,1,0,"Latest capture|Earlier capture"},
    {"outputMode","Output mode",0,1,0,"Mono Sum|Stereo"},{"repeats","Repeats",0,255,220},{"mix","Wet mix",0,100,52},
    {"speed","Speed",0,2,1,"Half speed|Normal speed|Double speed"},{"input","Input",0,3,0,"Guitar 1 + 2|Guitar 1|Guitar 2|Stereo"},
    {"outputDb","Output (dB)",-60,0,-12},
    {"play1","Head 1 playback",0,2,2,"Off|Half|Full"},{"fb1","Head 1 return",0,1,0},{"pan1","Head 1 pan",-1,1,0},
    {"play2","Head 2 playback",0,2,2,"Off|Half|Full"},{"fb2","Head 2 return",0,1,0},{"pan2","Head 2 pan",-1,1,0},
    {"play3","Head 3 playback",0,2,2,"Off|Half|Full"},{"fb3","Head 3 return",0,1,0},{"pan3","Head 3 pan",-1,1,0},
    {"play4","Head 4 playback",0,2,2,"Off|Half|Full"},{"fb4","Head 4 return",0,1,1},{"pan4","Head 4 pan",-1,1,0},
    {"recLevel","Rec level",0,255,128},{"medium","Type",0,2,0,"Studio|Drum|Tape"},{"mechanics","Mechanics",0,255,0},
    {"spring","Spring",0,255,0},{"decay","Spring decay",0,255,161},{"ramp","Pause ramp speed",0,255,128},
    {"sosRepeats","SOS repeats",0,255,200},{"sosLevel","SOS loop level",0,255,200},
    {"level1","Head 1 level",0,255,255},{"level2","Head 2 level",0,255,255},{"level3","Head 3 level",0,255,255},{"level4","Head 4 level",0,255,255},
    {"enabled","Effect on",0,1,1},{"echoOn","Echo on",0,1,1},{"springOn","Reverb on",0,1,1},{"persist","Spillover",0,1,0},
    {"killDry","Kill dry",0,1,0},{"lineInput","Input headroom",0,1,0,"Instrument|Line +10 dB"},
    {"clockOn","MIDI clock",0,1,0},{"globalTime","Global time",0,1,0},
    {"tapMs","Tapped time (ms)",0,4000,0},{"midiChannel","MIDI channel",0,16,0,"Omni|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16"}
};
inline juce::StringArray choicesFor(Param p) {
    return juce::StringArray::fromTokens(controls[p].choices,"|","");
}
inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout(bool hostAudio=false){
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for(int i=0;i<Count;++i){
        const auto& c=controls[i];juce::ParameterID id{c.id,1};
        const float initial=hostAudio && i==OutputDb?0.f:c.initial;
        const juce::String name=hostAudio && i==ClockOn?"Host sync":c.name;
        if(c.choices) layout.add(std::make_unique<juce::AudioParameterChoice>(id,name,choicesFor(Param(i)),int(initial)));
        else if(i==OutputDb || c.low<0) layout.add(std::make_unique<juce::AudioParameterFloat>(id,c.name,
            juce::NormalisableRange<float>{c.low,c.high,i==OutputDb?.1f:.01f},initial));
        else if(c.high==1) layout.add(std::make_unique<juce::AudioParameterBool>(id,name,initial!=0));
        else layout.add(std::make_unique<juce::AudioParameterInt>(id,name,int(c.low),int(c.high),int(initial)));
    }
    return layout;
}
}
