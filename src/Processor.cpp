#include "Processor.h"
using namespace juce;
using namespace volante;
namespace {
constexpr float noUpdate=-10000;
bool inPatch(int i) {
    return i!=Input && i!=OutputDb && i!=Mix && i!=TimingRef && i!=OutputMode && i!=LineInput
        && i!=KillDry && i!=Persist && i!=GlobalTime && i!=Enabled && i!=MidiChannel;
}
}
Processor::Processor(): AudioProcessor(BusesProperties().withInput("Guitar input",AudioChannelSet::stereo(),true)
    .withOutput("Main output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"VolanteEcho",makeLayout(usesHostAudio())) {
    for(int i=0;i<Count;++i) {
        raw[i]=state.getRawParameterValue(controls[i].id);params[i]=state.getParameter(controls[i].id);pending[i]=noUpdate;
    }
    // Local audition slots: captured Studio, Drum and Tape settings, plus four heads.
    for(int slot=0;slot<4;++slot) {
        auto& p=patches[slot];copyPatch(p);
        p.v[Medium]=float(std::min(slot,2));p.v[volante::Time]=slot==3?110:0;
        p.v[Wear]=slot==0?0:128;p.v[Repeats]=slot==3?139:161;
        for(int h=0;h<4;++h)p.v[Play1+h*3]=slot==3 || h==3?2:0;
        if(slot==3){p.v[Speed]=0;p.v[Spacing]=80;p.v[Fb2]=1;p.v[Mechanics]=90;p.v[Spring]=100;}
    }
    seedAuditionSlots();seedWarmTape();readLibrary();
    startTimerHz(30);
}
void Processor::set(Param p,float v) noexcept {
    v=std::clamp(v,controls[p].low,controls[p].high);
    raw[p]->store(v);pending[p].store(v);
}
void Processor::timerCallback() {
    flushProgramWrites();
    for(int i=0;i<Count;++i) {
        const float v=pending[i].exchange(noUpdate);
        if(v!=noUpdate && v==raw[i]->load()) params[i]->setValueNotifyingHost(params[i]->convertTo0to1(v));
    }
}
void Processor::prepareToPlay(double rate,int) {
    echo.prepare(rate);tape.prepare(rate);tank.prepare(rate);
    footDown.fill(-1);longPress.fill(false);saveArmed=false;selectedWhileHeld=false;
    frames=clocks=0;clockStart=-1;lastTap=lastUiTap=-1;lastTime=value(volante::Time);
    wasEnabled=value(Enabled)>.5f;bypassBlend=wasEnabled?1:0;
}
void Processor::copyPatch(Patch& p) noexcept {
    for(int i=0;i<Count;++i) if(inPatch(i)) p.v[i]=value(Param(i));
    p.withRouting=false;
    p.valid=true;
}
void Processor::captureManual(bool withRouting) {
    auto& snapshot=patches[manual];
    copyPatch(snapshot);
    if(withRouting) {
        snapshot.v[Mix]=value(Mix);snapshot.v[OutputMode]=value(OutputMode);snapshot.withRouting=true;
    }
}
void Processor::loadPatch(const Patch& p) noexcept {
    for(int i=0;i<Count;++i)
        if(inPatch(i) && !(value(GlobalTime) && (i==volante::Time || i==TapMs))) set(Param(i),p.v[i].load());
    if(p.withRouting) {set(Mix,p.v[Mix]);set(OutputMode,p.v[OutputMode]);}
}
void Processor::favoriteTap() {favoriteTapImpl(false);}
void Processor::favoriteTapImpl(bool midiSource) noexcept {
    if(saveArmed.exchange(false)) storeFavoriteImpl(selected,midiSource);
    else recallFavorite(loaded==selected?manual:selected.load());
}
void Processor::storeFavorite(int slot) {storeFavoriteImpl(slot,false);}
void Processor::storeFavoriteImpl(int slot,bool midiSource) noexcept {
    if(slot<0 || slot>=slots || slot==manual) return;
    static_assert(std::atomic<uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free);
    auto& patch=patches[slot];
    const bool keepRouting=patch.withRouting.load();
    auto& buffer=midiSource?savedSlots[slot].midi:savedSlots[slot].panel;
    // Zero marks an update in progress. Publish only after capturing the
    // complete numeric patch, independent of the host's mutable preset bank.
    saveArmed=false;buffer.ticket=0;
    buffer.withRouting=keepRouting;
    for(int i=0;i<Count;++i) {
        const bool store=inPatch(i) || (keepRouting && (i==Mix || i==OutputMode));
        const float v=store?value(Param(i)):patch.v[i].load();
        buffer.values[i]=v;
        if(store)patch.v[i]=v;
    }
    patch.valid=true;
    buffer.ticket=++serial;
    selected=slot;pendingLibraryWrite=true;++bankRevision;
}
void Processor::recallFavorite(int slot) {
    if(slot<0 || slot>=slots || !patches[slot].valid.load()) return;
    if(slot!=manual) {
        auto& prior=patches[manual];
        if(loaded<0) captureManual(patches[slot].withRouting);
        else if(prior.valid && !prior.withRouting && patches[slot].withRouting) {
            // Older favorites leave routing alone. Keep the original manual
            // sound and capture routing just before it is first overridden.
            prior.v[Mix]=value(Mix);prior.v[OutputMode]=value(OutputMode);prior.withRouting=true;
        }
    }
    loadPatch(patches[slot]);
    loaded=slot==manual?-1:slot;if(slot!=manual) selected=slot;
    recallSerial.fetch_add(1);
}
void Processor::interval(double seconds) noexcept {
    const double limit=value(Speed)==0?4.:2.;
    if(seconds>=.096 && seconds<=limit+.02) set(TapMs,float(std::round(1000*std::clamp(seconds,.1,limit))));
}
void Processor::updateFootswitches(int64_t now) noexcept {
    for(size_t i=0;i<footDown.size();++i) {
        if(footDown[i]<0 || longPress[i]) continue;
        const double seconds=(i==0 && sos)?1.:.6;
        if(now-footDown[i]<seconds*getSampleRate()) continue;
        longPress[i]=true;
        if(i==2) {if(!saveArmed) sos=!sos.load();}
        else if(i==0 && sos) hold=!hold.load();
    }
}
void Processor::midi(const MidiMessageMetadata& event,int64_t now) noexcept {
    auto d=event.data;const int size=event.numBytes;if(size<1) return;
    if(d[0]==0xfa || d[0]==0xfc) {clockStart=-1;clocks=0;return;}
    if(d[0]==0xf8 && value(ClockOn) && !usesHostAudio()) {
        if(clockStart<0) {clockStart=now;clocks=0;}
        else if(++clocks==24) {interval((now-clockStart)/getSampleRate());clockStart=now;clocks=0;}
        return;
    }
    const int channel=int(value(MidiChannel));
    if(channel!=0 && (d[0]&15)+1!=channel) return;
    if(size>=2 && (d[0]&0xf0)==0xc0) {
        const int slot=bank*128+d[1];
        if(saveArmed) storeFavoriteImpl(slot,true);else recallFavorite(slot);
        return;
    }
    if(size<3 || (d[0]&0xf0)!=0xb0) return;
    const int cc=d[1],v=d[2];const bool on=v!=0;
    // USER 080195E8 passes the ordinary continuous CCs to the parameter table as v << 1.
    const float knob=float(v*2);
    constexpr Param knobs[]={EchoLevel,RecLevel,Mechanics,Wear,LowCut,volante::Time,Spacing};
    if(cc>=12 && cc<=18) {set(knobs[cc-12],knob);if(cc==17)set(TapMs,0);return;}
    const bool playButton=cc>=21 && cc<=24;
    const bool returnButton=cc>=34 && cc<=37;
    if(!sos && (playButton || returnButton) && (footDown[1]>=0 || saveArmed)) {
        if(on) {
            const int slot=playButton?cc-21:4+cc-34;
            if(saveArmed) storeFavoriteImpl(slot,true);
            else {selected=slot;selectedWhileHeld=true;}
        }
        return;
    }
    if(playButton) {
        const auto p=Param(Play1+3*(cc-21));set(p,on?(value(p)==1?1:2):0);return;
    }
    if(cc>=25 && cc<=28) {set(Param(Level1+cc-25),knob);return;}
    if(cc>=29 && cc<=32) {set(Param(Pan1+3*(cc-29)),v<64?(v-64)/64.f:(v-64)/63.f);return;}
    if(cc>=34 && cc<=37) {set(Param(Fb1+3*(cc-34)),on);return;}
    auto tapMidi=[&] {
        if(lastTap>=0) interval((now-lastTap)/getSampleRate());
        lastTap=double(now);
    };
    if(cc>=80 && cc<=82) {
        const int i=cc-80;
        if(on) {
            if(footDown[i]<0) {footDown[i]=now;longPress[i]=false;if(i==1)selectedWhileHeld=false;}
            return;
        }
        if(footDown[i]<0) return;
        updateFootswitches(now);
        const bool held=longPress[i];
        footDown[i]=-1;longPress[i]=false;
        if(i==2) {
            if(saveArmed.exchange(false)) return;
            if(!held) {if(sos) splice();else tapMidi();}
        } else if(i==0) {
            if(!held) {if(sos) reverse=!reverse.load();else set(Enabled,!value(Enabled));}
        } else if(sos) {if(!held)pause=!pause.load();}
        else if(!selectedWhileHeld) {
            if(held) saveArmed=true;else favoriteTapImpl(true);
        }
        return;
    }
    switch(cc) {
        case 0:bank=std::min(v,2);break;
        case 11:if(v>=1 && v<=3)set(Medium,v-1);break;
        case 19:if(v>=1 && v<=3)set(Speed,v==1?2:v==2?0:1);break;
        case 20:set(Repeats,knob);break;
        case 38:set(Ramp,knob);break;
        case 39:set(Spring,2*v);break;
        case 40:set(Decay,2*v);break;
        case 41:sos=on;break;
        case 42:pause=on;break;
        case 43:brake=on;break;
        case 44:reverse=on;break;
        case 45:osc=on;break;
        case 46:hold=on;break;
        case 47:set(SosRepeats,knob);break;
        case 48:set(SosLevel,knob);break;
        case 49:if(sos)splice();break;
        case 50:sos=false;break;
        case 63:set(ClockOn,on);clockStart=-1;clocks=0;break;
        case 78:set(EchoOn,on);break;
        case 79:set(SpringOn,on);break;
        case 83:set(Persist,on);break;
        case 84:set(KillDry,!on);break;
        // v1.71: the hard-left playback is summed at CC0 and split at CC127.
        case 85:set(OutputMode,on?1:0);break;
        case 93:tapMidi();break;
        case 102:set(Enabled,on);break;
    }
}
void Processor::render(AudioBuffer<float>& b,int offset,int count,std::array<float,3>& peak) {
    if(clearRequested.exchange(false)) {echo.clear();tape.reset();tank.reset();sosState=0;}
    const int serial=recallSerial.load();
    if(lastTime!=value(volante::Time) && seenRecall==serial && lastTime>=0) set(TapMs,0);
    lastTime=value(volante::Time);seenRecall=serial;
    const double tapTime=tapRequested.exchange(-1);
    if(tapTime>=0) {if(lastUiTap>=0)interval((tapTime-lastUiTap)*.001);lastUiTap=tapTime;}
    const bool enabled=value(Enabled)!=0, spill=value(Persist)!=0;
    if(!enabled && wasEnabled && !spill) {echo.clear();tank.reset();tape.clearHistory();}
    wasEnabled=enabled;
    updateFootswitches(frames+offset);
    const bool looping=sos.load();
    const bool longOn=longPress[0];
    const bool ramp=brake || (looping && longPress[1]);
    const bool frozen=hold || (looping && osc);
    auto requests=spliceRequests.exchange(0);if(looping) while(requests-->0) tape.splice();
    EchoSettings s;s.time=int(value(volante::Time));s.tappedSeconds=timeOverrideMs()*.001f;
    s.spacingValue=int(value(Spacing));s.repeats=int(value(Repeats));s.wear=int(value(Wear));s.lowCut=int(value(LowCut));
    s.medium=int(value(Medium));s.mechanics=int(value(Mechanics));s.recLevel=int(value(RecLevel));s.lineInput=value(LineInput)!=0;
    s.speed=int(value(Speed));s.oscillate=!looping && (osc || longOn);
    s.echoLevel=value(EchoOn)?int(value(EchoLevel)):0;s.earlierTiming=value(TimingRef)!=0;
    s.monoSum=value(OutputMode)==0;s.outputDb=value(OutputDb);s.mix=value(Mix)*.01f;
    for(int i=0;i<4;++i){
        s.play[i]=int(value(Param(Play1+3*i)));s.feedback[i]=value(Param(Fb1+3*i))!=0;
        s.pan[i]=value(Param(Pan1+3*i));s.level[i]=value(Param(Level1+i))/255;
    }
    if(s.oscillate && std::none_of(s.feedback.begin(),s.feedback.end(),[](bool v){return v;}))s.feedback[3]=true;
    echo.configure(s);
    const float speed=s.speed==0?.5f:s.speed==2?2.f:1.f;
    tape.setMotor(speed,pause || ramp,ramp || lastBrake,value(Ramp)/255);
    if(ramp)lastBrake=true;else if(tape.atSpeed())lastBrake=false;
    const int period=int(getSampleRate()*(s.tappedSeconds>0?s.tappedSeconds:normalTimeSeconds(uint8_t(s.time))/speed));
    const int ins=getTotalNumInputChannels(),outs=getTotalNumOutputChannels(),input=usesHostAudio()?3:int(value(Input));
    const float retention=value(SosRepeats)/255,loopGain=value(SosLevel)/255;
    const bool silent=muted, dryOn=!value(KillDry), rev=reverse;
    const int spring=value(SpringOn)?int(value(Spring)):0;
    float* left=b.getWritePointer(0,offset);
    float* right=b.getNumChannels()>1?b.getWritePointer(1,offset):nullptr;
    std::array<float,SpringTank::quantum> tankIn{},headSend{},levels{},wetLevels{},wetPeaks{};
    for(int i=0;i<count;++i) {
        const float a=std::isfinite(left[i])?left[i]:0,r=right && ins>1 && std::isfinite(right[i])?right[i]:0;
        const float mono=ins==1?a:input==1?a:input==2?r:(input==3?.5f:1.f)*(a+r);
        const float fresh=enabled?mono:0;
        auto wet=echo.processWet(frozen && !looping?0:fresh);
        wet=tape.process(wet,fresh,looping,rev,frozen,loopGain,retention,period);
        tankIn[i]=fresh;headSend[i]=.5f*(wet[0]+wet[1]);
        const float mix=echo.wetMix(),g=silent?0:echo.outputGain();
        bypassBlend+=std::clamp((enabled?1.f:0.f)-bypassBlend,-.01f,.01f);
        levels[i]=g;wetLevels[i]=mix*(spill?1.f:bypassBlend);
        const float dryGain=dryOn?1-mix*bypassBlend:0;
        left[i]=dryGain*(ins>1 && input==3?a:mono)+wetLevels[i]*wet[0];
        if(right)right[i]=dryGain*(ins>1 && input==3?r:mono)+wetLevels[i]*wet[1];
        wetPeaks[i]=std::max(std::abs(wet[0]),std::abs(wet[1]));
        peak[0]=std::max(peak[0],std::abs(mono));
    }
    tank.process(tankIn.data(),headSend.data(),count,spring,int(value(Decay)),
                 echoPlaybackLevel(s.echoLevel),s.medium,s.recLevel);
    for(int i=0;i<count;++i) {
        const float reverb=wetLevels[i]*tankIn[i];
        const float l=jlimit(-1.f,1.f,levels[i]*(left[i]+reverb));
        const float r=right?jlimit(-1.f,1.f,levels[i]*(right[i]+reverb)):l;
        left[i]=outs>1?l:.5f*(l+r);if(right && outs>1)right[i]=r;
        peak[1]=std::max({peak[1],wetPeaks[i],std::abs(tankIn[i])});
        peak[2]=std::max({peak[2],std::abs(l),std::abs(r)});
    }
    sosState=tape.status();
}
void Processor::processBlock(AudioBuffer<float>& b,MidiBuffer& events) {
    ScopedNoDenormals guard;std::array<float,3> peak{};
    if(usesHostAudio()) {
        float tempo=0;
        if(auto* playhead=getPlayHead())
            if(auto position=playhead->getPosition())
                if(auto bpm=position->getBpm();bpm && std::isfinite(*bpm) && *bpm>0)
                    tempo=float(60000. / *bpm);
        hostTempoMs=tempo;
    }
    int pos=0;
    auto until=[&](int stop) {
        while(pos<stop){const int n=std::min(SpringTank::quantum,stop-pos);render(b,pos,n,peak);pos+=n;}
    };
    for(auto event:events){until(jlimit(0,b.getNumSamples(),event.samplePosition));midi(event,frames+pos);}
    until(b.getNumSamples());frames+=pos;events.clear();
    const float fall=std::exp(-float(pos)/float(.22*getSampleRate()));
    auto meter=[fall](auto& m,float v){m.store(std::max(v,fall*m.load()));};
    meter(inputMeter,peak[0]);meter(wetMeter,peak[1]);meter(outputMeter,peak[2]);
}
void Processor::getStateInformation(MemoryBlock& dst) {
    auto snapshot=state.copyState();
    for(int i=0;i<Count;++i) {
        auto child=snapshot.getChildWithProperty("id",controls[i].id);
        if(child.isValid())child.setProperty("value",value(Param(i)),nullptr);
    }
    ValueTree mem("PanelMemory");
    mem.setProperty("libraryVersion",2,nullptr);
    mem.setProperty("selected",selected.load(),nullptr);mem.setProperty("loaded",loaded.load(),nullptr);
    const ScopedLock guard(libraryLock);
    for(int slot=0;slot<slots;++slot)
        if(patches[slot].valid)mem.addChild(patchTree(slot),-1,nullptr);
    snapshot.addChild(mem,-1,nullptr);if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,dst);
}
void Processor::setStateInformation(const void* data,int size) {
    auto xml=getXmlFromBinary(data,size);if(!xml || !xml->hasTagName("VolanteEcho"))return;
    auto tree=ValueTree::fromXml(*xml);
    for(int i=0;i<Count;++i) {
        pending[i]=noUpdate;
        if(tree.getChildWithProperty("id",controls[i].id).isValid())continue;
        ValueTree child("PARAM");child.setProperty("id",controls[i].id,nullptr);child.setProperty("value",controls[i].initial,nullptr);
        tree.addChild(child,-1,nullptr);
    }
    auto mem=tree.getChildWithName("PanelMemory");
    const ScopedLock guard(libraryLock);
    // Capture the old titles before a project can replace them. Never
    // perform the pending disk operation on the host restore thread.
    stageProgramWrites();
    if(mem.isValid()) {
        for(auto& p:patches)p.valid=false;
        titles.fill({});
        for(auto child:mem)restorePatch(child);
        if(!mem.hasProperty("libraryVersion"))seedAuditionSlots();
        if(int(mem.getProperty("libraryVersion",0))<2)seedWarmTape();
        selected=jlimit(0,slots-1,int(mem.getProperty("selected",0)));loaded=jlimit(-1,slots-1,int(mem.getProperty("loaded",-1)));
        tree.removeChild(mem,nullptr);
    }
    auto legacy=tree.getChildWithProperty("id","exprOn");
    if(legacy.isValid())tree.removeChild(legacy,nullptr);
    if(!usesHostAudio() || !mem.isValid())readLibrary();
    if(loaded>=0 && !hasSlot(loaded))loaded=-1;
    state.replaceState(tree);recallSerial.fetch_add(1);++bankRevision;
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
