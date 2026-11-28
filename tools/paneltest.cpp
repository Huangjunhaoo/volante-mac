#include <juce_audio_utils/juce_audio_utils.h>
#include "../src/Processor.h"
#include "../src/Brand.h"
#include "../src/Spring.h"
#include "../src/Echo.h"
#include <iostream>
#include <stdexcept>
#include <chrono>
using namespace juce;
void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
struct Rig {
    std::unique_ptr<AudioProcessor> p{createPluginFilter()};int rate,block;
    Rig(int hz=48000,int n=128):rate(hz),block(n){p->setPlayConfigDetails(2,2,rate,block);p->prepareToPlay(rate,block);}
    RangedAudioParameter& param(String id){for(auto* q:p->getParameters()) if(auto* r=dynamic_cast<RangedAudioParameter*>(q);r && r->paramID==id)return *r;
        throw std::runtime_error(id.toStdString());}
    void set(String id,float value){auto& q=param(id);q.setValueNotifyingHost(q.convertTo0to1(value));}
    float saved(String id){MemoryBlock m;p->getStateInformation(m);auto xml=AudioProcessor::getXmlFromBinary(m.getData(),int(m.getSize()));
        for(auto* child:xml->getChildIterator())if(child->getStringAttribute("id")==id)return float(child->getDoubleAttribute("value"));
        throw std::runtime_error(id.toStdString());}
    void audio(AudioBuffer<float>& b,MidiBuffer midi={}){p->processBlock(b,midi);
        for(int c=0;c<2;++c)for(int i=0;i<b.getNumSamples();++i)check(std::isfinite(b.getSample(c,i)) && std::abs(b.getSample(c,i))<=1,"invalid audio");}
    void cc(int cc,int v,int channel=1){AudioBuffer<float>b(2,block);b.clear();MidiBuffer m;
        m.addEvent(MidiMessage::controllerEvent(channel,cc,v),0);audio(b,m);}
    double impulseTail(int from,int end) {
        double power=0;
        for(int pos=0;pos<end;pos+=block){
            AudioBuffer<float> b(2,std::min(block,end-pos));b.clear();if(pos==0)b.setSample(0,0,.3f);
            audio(b);for(int i=std::max(0,from-pos);i<b.getNumSamples();++i)power+=std::pow(b.getSample(1,i),2);
        }
        return power;
    }
};
void mediaMotorTest() {
    for(int rate:{44100,48000,96000}) {
        const int block=rate==44100?47:rate==48000?512:193;
        Rig r(rate,block);
        r.set("mix",100);r.set("time",0);r.set("outputDb",-6);r.set("wear",128);
        for(int medium:{1,2}) {
            r.set("medium",float(medium));r.set("mechanics",255);
            for(int speed:{0,1,2}) {
                r.set("speed",float(speed));
                double lateEnergy=0;
                for(int i=0;i<rate;i+=block) {
                    AudioBuffer<float> b(2,std::min(block,rate-i));b.clear();
                    for(int n=0;n<b.getNumSamples();++n)
                        b.setSample(0,n,.18f*std::sin(float(i+n)*.081f));
                    r.audio(b);
                    if(i>rate/2) lateEnergy+=b.getRMSLevel(1,0,b.getNumSamples());
                }
                check(lateEnergy>.01,"active medium did not return wet signal");
            }
        }
        std::cout<<rate<<" Hz Drum and Tape max Mechanics, three speeds, "<<block<<" sample blocks passed\n";
    }
}
void looperTests() {
    for(float speed:{.5f,1.f,2.f}) {
        volante::PerformanceTape tape;tape.prepare(1000);tape.setMotor(speed,false,false,.5f);tape.splice();
        const int n=int(32000/speed);
        for(int i=0;i<n-1;++i)tape.process({},.2f,true,false,false,1,.8f,100);
        check(tape.status()==1,"SOS closed early");tape.process({},.2f,true,false,false,1,.8f,100);
        check(tape.status()==2,"SOS capacity");tape.splice();check(tape.status()==0,"SOS erase");
    }
    volante::PerformanceTape tape;tape.prepare(1000);tape.setMotor(1,false,false,.5f);
    tape.splice();for(int i=0;i<400;++i)tape.process({},i/1000.f,true,false,false,1,.2f,200);tape.splice();
    for(int j=0;j<850;++j){auto y=tape.process({},.6f,true,false,true,1,0,200);
        check(std::abs(y[0]-(j%400)/1000.f)<.00001,"SOS infinite altered loop");}
    float a=tape.process({},0,true,true,true,1,0,200)[0],b=tape.process({},0,true,true,true,1,0,200)[0];
    check(b<a,"SOS reverse");tape.setMotor(1,true,false,.5f);
    for(int i=0;i<140;++i)tape.process({},0,true,true,true,1,0,200);
    check(tape.process({},0,true,true,true,1,0,200)[0]==0,"SOS pause");
    tape.setMotor(1,false,false,.5f);
    for(int i=0;i<1000;++i)tape.process({},0,true,false,false,1,0,200);
    check(tape.process({},0,true,false,false,1,0,200)[0]==0,"SOS zero repeats retained audio");
    std::cout<<"SOS close, erase, reverse, pause, infinite, overdub and 16 / 32 / 64 s capacity passed\n";
}
void transportChecks() {
    Rig rig;
    auto& proc=dynamic_cast<Processor&>(*rig.p);
    auto silence=[&](int samples) {AudioBuffer<float> b(2,samples);b.clear();rig.audio(b);};
    rig.cc(82,127);silence(32000);
    check(proc.sos,"TAP long press must enter SOS before release");
    rig.cc(82,0);check(proc.sos && proc.sosState==0,"TAP release started a splice");
    rig.cc(80,127);silence(40000);check(!proc.hold,"SOS infinite entered early");
    silence(9000);check(proc.hold,"SOS infinite did not engage while ON was down");
    rig.cc(80,0);check(proc.hold && !proc.reverse,"ON release changed latched infinite");
    rig.cc(41,0);rig.cc(45,127);rig.cc(80,127);silence(32000);rig.cc(80,0);
    check(proc.osc,"footswitch released independent oscillation CC");
    rig.cc(85,0);check(rig.saved("outputMode")==0,"hardware CC85 sum");
    rig.cc(85,127);check(rig.saved("outputMode")==1,"hardware CC85 stereo");

    proc.selected=16;rig.cc(81,127);silence(32000);rig.cc(81,0);
    check(proc.saveArmed && !proc.hasSlot(16),"holding Favorite wrote a preset without a destination");
    rig.cc(82,127);rig.cc(82,0);check(!proc.saveArmed && !proc.hasSlot(16),"Tap did not cancel save");
    rig.cc(81,127);silence(32000);rig.cc(81,0);rig.cc(81,127);rig.cc(81,0);
    check(proc.hasSlot(16) && !proc.saveArmed,"Favorite confirmation did not save");
    rig.cc(81,127);rig.cc(23,127);rig.cc(81,0);
    check(proc.selected==2 && !proc.saveArmed,"held Favorite did not select a head slot");

    volante::PerformanceTape tape;tape.prepare(100);
    tape.setMotor(1,false,false,.5f);
    for(int n=0;n<500;++n)tape.process({float(n),-float(n)},0,false,false,false,1,1,400);
    for(int n=0;n<500;++n) {
        auto y=tape.process({999,999},0,false,false,true,1,1,n<8?400:13);
        check(y[0]==float(100+n%400) && y[1]==-y[0],"hold changed recorded span on time edit");
    }
    auto back=tape.process({},0,false,true,true,1,1,9);
    check(back[0]==198,"held reverse lost the current playhead");
    tape.reset();for(int n=0;n<400;++n)tape.process({float(n),0},0,false,false,false,1,1,400);
    for(int n=0;n<400;++n) {
        auto y=tape.process({900,900},0,false,true,false,1,1,400);
        check(y[0]==float(399-n),"long reverse overwrote its current source");
    }
    tape.clearHistory();
    check(tape.process({},0,false,true,true,1,1,400)[0]==0,"cleared history was audible");
    std::cout<<"Footswitch thresholds, independent latches, hardware CC85, frozen interval and reverse history passed\n";
}
void renderProbe(Rig& rig,const File& source,const File& target) {
    WavAudioFormat fmt;
    auto stream=source.createInputStream();check(bool(stream),"source WAV");
    std::unique_ptr<AudioFormatReader> reader(fmt.createReaderFor(stream.release(),true));
    check(reader && reader->sampleRate==48000,"expected 48 kHz probe");
    AudioBuffer<float> output(2,int(reader->lengthInSamples));reader->read(&output,0,output.getNumSamples(),0,true,true);
    for(int pos=0;pos<output.getNumSamples();pos+=512) {
        AudioBuffer<float> block(output.getArrayOfWritePointers(),2,pos,std::min(512,output.getNumSamples()-pos));
        rig.audio(block);
    }
    auto dst=target.createOutputStream();check(dst && dst->setPosition(0) && dst->truncate().wasOk(),"target WAV");
    std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(dst.get(),48000,2,24,{},0));check(bool(writer),"writer");
    dst.release();check(writer->writeFromAudioSampleBuffer(output,0,output.getNumSamples()),"render");
}
void renderEnsemble(const File& source,const File& target,const File& controls,int prerollMs) {
    Rig rig(48000,512);
    rig.set("input",1);rig.set("mix",100);rig.set("killDry",1);rig.set("outputDb",0);
    rig.set("midiChannel",0);
    StringArray lines;controls.readLines(lines);lines.removeEmptyStrings(true);
    check(lines.size()>30,"incomplete pedal control log");
    for(const auto& line:lines) {
        auto words=StringArray::fromTokens(line," ","");
        check(words.size()==5 && words[2]=="CC","invalid pedal control log");
        rig.cc(words[3].getIntValue(),words[4].getIntValue(),2);
    }
    for(int n=0;n<48*prerollMs;n+=512) {
        AudioBuffer<float> block(2,std::min(512,48*prerollMs-n));block.clear();rig.audio(block);
    }
    renderProbe(rig,source,target);
}
void renderSpringSend(const File& source,const File& target,String mode,int prerollMs) {
    const bool stereo=mode.startsWith("stereo-");
    if(stereo)mode=mode.substring(7);
    const bool four=mode=="four" || mode=="four-open";
    const bool guitar=mode=="guitar" || mode=="guitar-open";
    const bool spring=mode=="solo" || mode=="four" || mode=="guitar";
    check(four || guitar || spring,"unknown spring routing case");
    Rig rig(48000,512);
    rig.set("mix",100);rig.set("killDry",1);rig.set("outputDb",0);
    for(int i=0;i<4;++i){
        rig.set("play"+String(i+1),(four || i==3)?2:0);
        rig.set("fb"+String(i+1),(four || guitar) && i==3?1:0);
    }
    if(stereo) {
        rig.set("outputMode",1);rig.set("level4",254);
        const float pans[]={-1.f,-.39f,.37f,0.f};
        for(int i=0;i<4;++i)rig.set("pan"+String(i+1),pans[i]);
    }
    rig.set("medium",2);rig.set("wear",stereo?128:129);rig.set("recLevel",stereo?128:129);
    rig.set("mechanics",guitar?(stereo?192:193):0);rig.set("time",0);
    rig.set("lowCut",88);rig.set("repeats",stereo?132:133);rig.set("echoLevel",four || guitar?(stereo?254:255):0);
    rig.set("spring",spring?(stereo?142:126):0);rig.set("decay",stereo?198:175);
    AudioBuffer<float> silent(2,512);silent.clear();rig.audio(silent);
    rig.set("time",62);
    for(int n=0;n<48*prerollMs;n+=512){
        AudioBuffer<float> block(2,std::min(512,48*prerollMs-n));block.clear();rig.audio(block);
    }
    renderProbe(rig,source,target);
}

// The reference file carries dry guitar on L and the measured magnetic send on R.
// Exercise the same spring used for real-time playback, preserving a pedal take's motor phase.
void renderSpringDrive(const File& source,const File& target) {
    WavAudioFormat wav;
    auto input=source.createInputStream();check(bool(input),"spring drive input");
    std::unique_ptr<AudioFormatReader> reader(wav.createReaderFor(input.release(),true));
    check(reader && reader->numChannels==2 && reader->sampleRate==48000,"48 kHz stereo spring drives");
    auto stream=target.createOutputStream();check(stream && stream->setPosition(0) && stream->truncate().wasOk(),"spring drive output");
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),48000,1,24,{},0));
    check(bool(writer),"spring drive writer");stream.release();
    volante::SpringTank tank;tank.prepare(reader->sampleRate);
    const float echoLevel=volante::echoPlaybackLevel(254);
    AudioBuffer<float> buffer(2,tank.quantum);
    for(int offset=0;offset<reader->lengthInSamples;offset+=tank.quantum) {
        const int count=std::min<int64>(tank.quantum,reader->lengthInSamples-offset);
        check(reader->read(&buffer,0,count,offset,true,true),"spring drive read");
        tank.process(buffer.getWritePointer(0),buffer.getReadPointer(1),count,142,198,echoLevel,2,128);
        check(writer->writeFromAudioSampleBuffer(buffer,0,count),"spring drive write");
    }
}

#include "drum_phase_render.h"

// Use the same letter outlines and case colour as the operating panel. Small
// Dock sizes get a slightly stronger stroke at their actual display size.
void exportIconSet(const File& destination) {
    check(destination.createDirectory().wasOk(),"iconset directory");
    for(int points:{16,32,128,256,512})for(int density:{1,2}) {
        const int pixels=points*density;
        Image icon(Image::ARGB,pixels,pixels,true);
        Graphics g(icon);
        const float size=float(pixels);
        auto box=Rectangle<float>(size,size).reduced(.079f*size);
        const float radius=.19f*box.getWidth();
        const auto base=volanteBrand::caseColour;
        ColourGradient metal(base.brighter(.19f),box.getTopLeft(),base.darker(.12f),box.getBottomRight(),false);
        metal.addColour(.51,base);
        g.setGradientFill(metal);g.fillRoundedRectangle(box,radius);
        const float weight=size*(points<=32?.014f:.0085f);
        volanteBrand::drawWordmark(g,box.reduced(.043f*size,0),weight);
        auto filename="icon_"+String(points)+"x"+String(points)+(density==2?"@2x":"")+".png";
        auto stream=destination.getChildFile(filename).createOutputStream();
        check(stream && stream->setPosition(0) && stream->truncate().wasOk() && PNGImageFormat().writeImageToStream(icon,*stream),"icon export");
    }
}

void checkSelectorDrag(AudioProcessorEditor& editor,Rig& rig,const String& title,const String& parameter,
                       const std::array<int,3>& stages) {
    std::function<Component*(Component&)> find=[&](Component& c)->Component* {
        if(c.getTitle()==title)return &c;
        for(auto* child:c.getChildren())if(auto* match=find(*child))return match;
        return nullptr;
    };
    auto* lever=find(editor);check(lever!=nullptr,"missing physical selector");
    const auto start=lever->getLocalBounds().toFloat().getCentre();
    auto event=[&](int dy,bool held) {
        const auto now=juce::Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),start.translated(0,float(dy)),
                          ModifierKeys(held?ModifierKeys::leftButtonModifier:0),1,0,0,0,0,lever,lever,now,start,now,1,dy!=0);
    };
    rig.set(parameter,float(stages[1]));
    lever->mouseDown(event(0,true));
    lever->mouseDrag(event(-15,true));check(rig.saved(parameter)==stages[0],"selector drag up");
    lever->mouseDrag(event(-60,true));check(rig.saved(parameter)==stages[0],"selector upper stop");
    lever->mouseDrag(event(-45,true));check(rig.saved(parameter)==stages[1],"selector reverse from upper stop through centre");
    lever->mouseDrag(event(30,true));check(rig.saved(parameter)==stages[2],"selector drag down");
    lever->mouseUp(event(30,false));check(rig.saved(parameter)==stages[2],"selector stepped again on release");
}
int main(int argc,char** argv) {
    try {
        if(argc==3 && String(argv[1])=="--au-panel") {
            ScopedJuceInitialiser_GUI ui;
            auto make=[] {
                AudioProcessor::setTypeOfNextNewPlugin(AudioProcessor::wrapperType_AudioUnit);
                auto p=std::make_unique<Processor>();
                AudioProcessor::setTypeOfNextNewPlugin(AudioProcessor::wrapperType_Undefined);
                return p;
            };
            auto p=make();
            check(p->usesHostAudio() && p->value(volante::OutputDb)==0,"AU default unity output");
            auto layout=p->getBusesLayout();
            layout.inputBuses.set(0,AudioChannelSet::mono());
            layout.outputBuses.set(0,AudioChannelSet::stereo());
            check(p->isBusesLayoutSupported(layout),"AU mono input to stereo output");
            layout.outputBuses.set(0,AudioChannelSet::mono());
            check(!p->isBusesLayoutSupported(layout),"AU advertised a mono output");
            p->recallFavorite(6);
            check(p->programName(6)=="Warm Tape","AU factory Warm Tape");
            check(p->saveProgram(9,"Project snapshot"),"AU save project test preset");
            MemoryBlock project;p->getStateInformation(project);
            check(p->renameProgram(9,"Later library edit"),"AU library edit");
            auto second=make();
            second->setStateInformation(project.getData(),int(project.getSize()));
            check(second->programName(9)=="Project snapshot","AU project state overridden by external library");
            p->recallFavorite(6);
            std::unique_ptr<AudioProcessorEditor> editor(p->createEditor());
            check(editor->getWidth()==709 && editor->getHeight()==460,"AU blank top bar dimensions");
            auto find=[&](const String& title) {
                std::function<Component*(Component&)> visit=[&](Component& c)->Component* {
                    if(auto* b=dynamic_cast<Button*>(&c);b && b->getButtonText()==title)return b;
                    for(auto* child:c.getChildren())if(auto* match=visit(*child))return match;
                    return nullptr;
                };
                return visit(*editor);
            };
            auto click=[&](const String& text) {
                auto* b=dynamic_cast<Button*>(find(text));
                check(b && bool(b->onClick),"AU button");b->onClick();
            };
            auto shot=[&](const char* name) {
                Thread::sleep(60);
                Timer::callPendingTimersSynchronously();
                auto image=editor->createComponentSnapshot(editor->getLocalBounds());
                auto stream=File(argv[2]).getChildFile(name).createOutputStream();
                check(stream && stream->setPosition(0) && stream->truncate().wasOk() &&
                      PNGImageFormat().writeImageToStream(image,*stream),"AU preview");
            };
            shot("Panel.png");click("Live edit");click("Heads");shot("Head-pans.png");click("I/O");
            check(find("Host sync") && find("Host sync")->isVisible(),"AU host tempo control");
            check(find("Mute output") && !find("Mute output")->isVisible(),"AU monitoring mute still visible");
            shot("Host-settings.png");click("Presets");shot("Presets.png");
            std::cout<<"PASS AU editor, compact host settings, Warm Tape and project bank isolation\n";
            return 0;
        }
        if(argc==5 && (String(argv[1])=="--render-program" || String(argv[1])=="--render-au-program")) {
            ScopedJuceInitialiser_GUI ui;
            if(String(argv[1])=="--render-au-program")
                AudioProcessor::setTypeOfNextNewPlugin(AudioProcessor::wrapperType_AudioUnit);
            Rig rig(48000,512);
            AudioProcessor::setTypeOfNextNewPlugin(AudioProcessor::wrapperType_Undefined);
            rig.set("input",1);rig.set("outputDb",0);
            const int slot=String(argv[2]).getIntValue();
            rig.p->setCurrentProgram(slot);
            check(rig.p->getCurrentProgram()==slot,"program recall");
            renderProbe(rig,File(argv[3]),File(argv[4]));
            return 0;
        }
        if(argc==3 && String(argv[1])=="--export-iconset"){
            ScopedJuceInitialiser_GUI ui;exportIconSet(File(argv[2]));return 0;
        }
        if(argc==3 && String(argv[1])=="--drum-spring-kernels") {
            ScopedJuceInitialiser_GUI ui;renderDrumSpringKernels(File(argv[2]));return 0;
        }
        if(argc==6 && String(argv[1])=="--drum-phase") {
            ScopedJuceInitialiser_GUI ui;
            renderDrumPhase(File(argv[2]),File(argv[3]),File(argv[4]),argv[5]);return 0;
        }
        if(argc==6 && String(argv[1])=="--ensemble") {
            ScopedJuceInitialiser_GUI ui;
            renderEnsemble(File(argv[2]),File(argv[3]),File(argv[4]),String(argv[5]).getIntValue());
            return 0;
        }
        if(argc==4 && String(argv[1])=="--spring-drive") {
            ScopedJuceInitialiser_GUI ui;
            renderSpringDrive(File(argv[2]),File(argv[3]));return 0;
        }
        if(argc==6 && String(argv[1])=="--spring-send") {
            ScopedJuceInitialiser_GUI ui;
            renderSpringSend(File(argv[2]),File(argv[3]),argv[4],String(argv[5]).getIntValue());
            return 0;
        }
        check(argc==3 || argc==4,"provide probe.wav, render.wav, and optionally --long or a UI preview directory");
        const String renderOption=argc==4?String(argv[3]):String();
        const bool decayOption=renderOption=="--long" || renderOption=="--min" || renderOption=="--short" || renderOption=="--saved";
        const int renderDecay=renderOption=="--long"?255:renderOption=="--min"?0:renderOption=="--short"?64:renderOption=="--saved"?175:161;
        ScopedJuceInitialiser_GUI ui;looperTests();transportChecks();mediaMotorTest();
        for(int rate:{44100,48000,96000}){
            Rig r(rate,rate==48000?2048:127);r.set("mix",100);r.set("outputDb",0);r.set("echoLevel",0);r.set("spring",255);
            r.set("decay",0);double shortTail=r.impulseTail(rate/2,rate*2);
            r.p->reset();r.set("decay",255);double longTail=r.impulseTail(rate/2,rate*2);
            check(shortTail>1.e-10 && longTail>shortTail*1.5,"spring decay");
            r.p->reset();r.set("springOn",0);check(r.impulseTail(0,rate/2)==0,"independent spring off");
            r.set("spring",0);r.set("echoLevel",200);r.set("time",0);r.set("mix",100);
            r.set("enabled",0);AudioBuffer<float> b(2,512);b.clear();b.setSample(0,256,.2f);r.audio(b);
            check(std::abs(b.getSample(0,256)-.2f)<1e-6,"bypass dry");
            r.set("killDry",1);b.clear();b.setSample(0,256,.2f);r.audio(b);check(b.getMagnitude(0,512)==0,"kill dry");
            std::cout<<rate<<" Hz spring late energy short / long "<<shortTail<<" / "<<longTail<<" and bypass passed\n";
        }
        Rig r;
        r.cc(39,71);r.cc(40,99);
        check(r.saved("spring")==142 && r.saved("decay")==198,"7-bit spring and decay controls");
        struct Mapping {int cc;const char* id;};
        for(auto m:std::initializer_list<Mapping>{{12,"echoLevel"},{13,"recLevel"},{14,"mechanics"},{15,"wear"},
                {16,"lowCut"},{17,"time"},{18,"spacing"},{20,"repeats"},{25,"level1"},{26,"level2"},
                {27,"level3"},{28,"level4"},{38,"ramp"},{47,"sosRepeats"},{48,"sosLevel"}})
            for(int v:{0,63,64,95,127}) {r.cc(m.cc,v);check(r.saved(m.id)==2*v,"continuous MIDI byte");}
        r.cc(11,2);check(r.saved("medium")==1,"CC type");
        r.set("midiChannel",2);r.cc(11,3,1);check(r.saved("medium")==1,"channel filter");
        r.cc(11,3,2);check(r.saved("medium")==2,"CC tape");
        r.cc(63,127,2);
        AudioBuffer<float> clockBlock(2,25000);clockBlock.clear();MidiBuffer ticks;
        for(int i=0;i<25;++i)ticks.addEvent(MidiMessage::midiClock(),i*1000);
        r.audio(clockBlock,ticks);check(r.saved("tapMs")==500,"24 PPQN clock");
        r.cc(17,100,2);check(r.saved("tapMs")==0,"time overrides tap");
        MidiBuffer pc;pc.addEvent(MidiMessage::programChange(2,1),7);AudioBuffer<float> block(2,128);block.clear();r.audio(block,pc);
        check(r.saved("medium")==1 && r.saved("wear")==128,"favorite recall");
        pc.clear();pc.addEvent(MidiMessage::programChange(2,127),0);r.audio(block,pc);check(r.saved("medium")==2,"manual recall");
        MemoryBlock memory;r.p->getStateInformation(memory);Rig other;other.p->setStateInformation(memory.getData(),int(memory.getSize()));
        check(other.saved("midiChannel")==2 && other.saved("medium")==2,"patch round trip");
        std::cout<<"MIDI channel, PC, manual, CC, MIDI clock, time override and state round trip passed\n";
        {
            Rig panel;
            auto* core=dynamic_cast<Processor*>(panel.p.get());check(core,"Volante processor");
            auto old=File(argv[1]).getSiblingFile("Drum-200ms-76.filterstate");
            if(old.existsAsFile()) {MemoryBlock bytes;check(old.loadFileAsData(bytes),"old state read");
                core->setStateInformation(bytes.getData(),int(bytes.getSize()));}
            check(core->hasSlot(6) && core->programName(6)=="Warm Tape","Warm Tape migration");
            panel.p->setCurrentProgram(6);
            check(panel.saved("time")==129 && panel.saved("tapMs")==335 && panel.saved("medium")==2 &&
                  panel.saved("speed")==0 && panel.saved("outputMode")==0,"Warm Tape transport");
            check(panel.saved("play1")==1 && panel.saved("level1")==255 && panel.saved("play2")==2 &&
                  panel.saved("level2")==254 && panel.saved("play3")==1 && panel.saved("play4")==2 &&
                  panel.saved("fb1")==1 && panel.saved("fb2")==0 && panel.saved("fb3")==1 &&
                  panel.saved("fb4")==0,"Warm Tape head levels and returns");
            std::unique_ptr<AudioProcessorEditor> editor(panel.p->createEditor());
            std::function<Button*(Component&,const String&)> findButton=[&](Component& c,const String& name)->Button* {
                if(auto* b=dynamic_cast<Button*>(&c);b && b->getButtonText()==name)return b;
                for(auto* child:c.getChildren())if(auto* b=findButton(*child,name))return b;
                return nullptr;
            };
            auto click=[&](String name){
                auto* b=findButton(*editor,name);check(b && b->isVisible() && bool(b->onClick),"UI button missing");
                b->onClick();
            };
            auto preview=[&](const char* name) {
                if(argc!=4 || decayOption)return;
                auto shot=editor->createComponentSnapshot(editor->getLocalBounds());
                auto stream=File(argv[3]).getChildFile(name).createOutputStream();
                check(bool(stream) && stream->setPosition(0) && stream->truncate().wasOk(),"preview output");
                check(PNGImageFormat().writeImageToStream(shot,*stream),"preview render");
            };
            check(panel.p->getName()=="Volante" && !core->state.getParameter("exprOn"),"name or legacy EXP control");
            if(old.existsAsFile()) {
                Rig legacy;MemoryBlock raw;old.loadFileAsData(raw);
                legacy.p->setStateInformation(raw.getData(),int(raw.getSize()));
                auto* restored=dynamic_cast<Processor*>(legacy.p.get());
                check(restored->programName(4)=="Drum 200 ms" && restored->programName(5)=="Tape Stereo Spring","audition slots on upgrade");
                legacy.set("mix",19);legacy.set("outputMode",0);legacy.p->setCurrentProgram(5);
                check(legacy.saved("medium")==2 && legacy.saved("time")==62 && legacy.saved("mechanics")==193 &&
                      legacy.saved("spring")==142 && legacy.saved("decay")==198 && legacy.saved("mix")==43 && legacy.saved("outputMode")==1,"Tape audition preset");
                legacy.p->setCurrentProgram(127);check(legacy.saved("mix")==19 && legacy.saved("outputMode")==0,"manual stereo/mix restore");
                legacy.p->setCurrentProgram(4);
                check(legacy.saved("medium")==1 && legacy.saved("time")==0 && legacy.saved("repeats")==194 && legacy.saved("lowCut")==88,"Drum audition preset");
            }
            check(editor->getWidth()==709 && editor->getHeight()==418,"compact panel size");
            preview("Panel.png");
            checkSelectorDrag(*editor,panel,"Type","medium",{1,2,0});
            checkSelectorDrag(*editor,panel,"Speed","speed",{0,1,2});
            click("studio");check(panel.saved("medium")==0,"studio selector");
            click("tape");check(panel.saved("medium")==2,"tape selector");click("drum");
            click("half");check(panel.saved("speed")==0,"half speed");click("double");
            check(panel.saved("speed")==2,"double speed");click("normal");
            const auto beforeHead=panel.saved("play4");
            click("Head 4 playback");check(panel.saved("play4")!=(beforeHead),"playback button");
            click("Head 4 playback");
            const auto beforeReturn=panel.saved("fb4");click("Head 4 return");
            check(panel.saved("fb4")!=beforeReturn,"feedback button");click("Head 4 return");
            const auto beforeOn=panel.saved("enabled");click("ON");check(panel.saved("enabled")!=beforeOn,"on footswitch");click("ON");
            click("Live edit");preview("Live-edit.png");click("Heads");click("I/O");click("Live edit");
            click("Presets");check(editor->getWidth()==950 && editor->getHeight()==418,"compact drawer size");preview("Presets.png");
            panel.set("wear",121);click("PC 006");click("Save to Selected Slot");
            check(core->hasSlot(6) && core->loaded==6,"UI save");
            panel.set("wear",15);check(core->programEdited(),"dirty preset");
            click("PC 007");check(panel.saved("wear")==15 && core->loaded==6,"browsing recalled sound");
            click("PC 006");click("Load Selected Slot");check(panel.saved("wear")==121 && !core->programEdited(),"UI named recall");
            check(core->renameProgram(6,"Muted drum") && core->programName(6)=="Muted drum","rename");
            click(">");click("PC 008");check(!core->hasSlot(8),"empty program");click("<");
            MemoryBlock saved;core->getStateInformation(saved);Rig reloaded;reloaded.p->setStateInformation(saved.getData(),int(saved.getSize()));
            auto* next=dynamic_cast<Processor*>(reloaded.p.get());check(next->programName(6)=="Muted drum","preset name after restart");
            reloaded.set("wear",9);MidiBuffer program;program.addEvent(MidiMessage::programChange(1,6),0);
            reloaded.set("midiChannel",0);reloaded.audio(block,program);check(reloaded.saved("wear")==121,"named preset via MIDI PC");
            reloaded.cc(60,127);reloaded.cc(100,0);check(reloaded.saved("wear")==121,"unused expression input changed sound");
            if(SystemStats::getEnvironmentVariable("VOLANTE_TEST_LIBRARY",{}).isNotEmpty()){
                check(core->renameProgram(6,"Newer name"),"other editor rename");
                check(!next->renameProgram(6,"Stale name") && next->programName(6)=="Newer name","stale rename");
            }
            check(next->removeProgram(6) && !next->hasSlot(6),"delete slot");
            check(!next->saveProgram(127,"Reserved"),"overwrote Manual");
            std::cout<<"Volante panel, drawers, named presets, MIDI recalls and state migration passed\n";
        }
        // Nonzero offsets through the same MIDI/audio entry point as Standalone.
        {
            Rig realtime;realtime.set("mix",100);realtime.set("outputDb",0);realtime.set("echoLevel",0);
            const int t=128;AudioBuffer<float> b(2,t);
            auto step=[&](float sample,std::initializer_list<std::array<int,3>> events){
                b.clear();for(int i=0;i<t;++i)b.setSample(0,i,sample);
                MidiBuffer midi;for(auto e:events)midi.addEvent(MidiMessage::controllerEvent(1,e[1],e[2]),e[0]);
                realtime.audio(b,midi);return b.getMagnitude(0,t);
            };
            step(.23f,{{12,41,127},{22,49,127}});
            for(int j=0;j<80;++j)step(.19f,{});
            step(0,{{37,49,0},{38,46,127}});
            check(step(0,{})>.04f,"MIDI splice: no loop output");
            for(int j=0;j<150;++j)step(0,{});
            check(step(0,{})>.04f,"MIDI hold lost stored loop");
            step(0,{{0,44,127},{32,42,127}});step(0,{});
            check(step(0,{})<1.e-6f,"MIDI pause");
            step(0,{{0,42,0}});check(step(0,{})>.04f,"MIDI resume reverse");
            step(0,{{77,49,0}});check(step(0,{})<1.e-6f,"MIDI splice clear");
            constexpr int seconds=16;const auto begin=std::chrono::steady_clock::now();
            realtime.set("spring",200);realtime.set("echoLevel",200);
            for(int start=0;start<48000*seconds;start+=t) {
                MidiBuffer events;
                if(start%2048==0) {
                    int k=start/2048;
                    events.addEvent(MidiMessage::controllerEvent(1,11,1+k%3),1);
                    events.addEvent(MidiMessage::controllerEvent(1,14,k%128),17);
                    events.addEvent(MidiMessage::controllerEvent(1,39,16+k%110),23);
                    events.addEvent(MidiMessage::controllerEvent(1,40,127-k%128),83);
                    events.addEvent(MidiMessage::controllerEvent(1,43,(k%13==0)?127:0),93);
                    events.addEvent(MidiMessage::controllerEvent(1,20,127),125);
                }
                for(int n=0;n<t;++n){b.setSample(0,n,.73f*std::sin((n+start)*.101f));b.setSample(1,n,.19f*std::sin((n+start)*.046f));}
                realtime.audio(b,events);
            }
            std::cout<<"16 s hot-input mode switching, spring and MIDI automation wall "
                     <<std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()<<" s\n";
        }
        Rig spring;spring.set("echoLevel",0);spring.set("spring",161);spring.set("decay",renderDecay);spring.set("mix",100);spring.set("outputDb",0);
        WavAudioFormat fmt;auto f=File(argv[1]).createInputStream();
        std::unique_ptr<AudioFormatReader> reader(fmt.createReaderFor(f.release(),true));check(bool(reader),"probe open");
        AudioBuffer<float> output(2,int(reader->lengthInSamples));reader->read(&output,0,output.getNumSamples(),0,true,true);
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<output.getNumSamples();i+=256){const int n=std::min(256,output.getNumSamples()-i);
            AudioBuffer<float>b(output.getArrayOfWritePointers(),2,i,n);spring.audio(b);}
        auto stream=File(argv[2]).createOutputStream();check(stream && stream->setPosition(0) && stream->truncate().wasOk(),"render open");
        std::unique_ptr<AudioFormatWriter>w(fmt.createWriterFor(stream.get(),48000,2,24,{},0));check(bool(w),"writer");stream.release();
        check(w->writeFromAudioSampleBuffer(output,0,output.getNumSamples()),"spring render");
        std::cout<<"12 s spring render and sample checks wall "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" s\nPASS\n";
    }catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
