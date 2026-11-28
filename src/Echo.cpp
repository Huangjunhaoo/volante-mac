#include "Echo.h"
#include "RecordFilters.h"
#include <algorithm>
#include <cmath>

namespace volante {
namespace {
using namespace record;
float shapedBus(float v) noexcept { return soft(std::clamp(v,-.999f,.999f)); }
float feedbackTable(int v) noexcept {
    constexpr float curve[]={0,.03f,.06f,.08f,.12f,.18f,.24f,.30f,.36f,.40f,.45f,.50f,.57f,.64f,.70f,.76f,.84f,.94f,1.02f,1.10f,1.25f};
    const float p=std::clamp(v,0,255)*(20.f/255);
    const int i=std::min(int(p),19);
    return .3f*(curve[i]+(p-i)*(curve[i+1]-curve[i]));
}
float table11(const float (&nodes)[11],int value) noexcept {
    const float pos=std::clamp(value,0,255)*(10.f/255.f);
    const int i=std::min(int(pos),9);
    return nodes[i]+(pos-i)*(nodes[i+1]-nodes[i]);
}
float follow(float now,float target,float step) noexcept { return now+(target-now)*step; }
// 0B0BEA..0B0C27. The DSP rounds each product before adding. Combining
// this as old + step * (target - old) lands at a different read position.
constexpr Heads headStep={.00005f,.00005f,.00005f,.0001f};
// Input tilt from 0B0ADA..0B0AE6, normalized to the existing Wear=0 path.
constexpr float emphasisPole=.562f, unwornEmphasis=1.5f;
constexpr float emphasisDenominator=1.f+unwornEmphasis*emphasisPole;
constexpr float relativeInputPole=emphasisPole*(1.f+unwornEmphasis)/emphasisDenominator;
float settledFromAbove(float target,float step) noexcept {
    const float drive=target*step;
    float lo=target*.98f,hi=target*1.02f;
    // Find the upper fixed point without running a silent motor for seconds
    // when opening a saved Standalone state. Subsequent moves use the recurrence.
    for(int i=0;i<24;++i) {
        const float mid=(lo+hi)*.5f;
        if(mid==lo || mid==hi) break;
        if((1.f-step)*mid+drive>=mid) lo=mid; else hi=mid;
    }
    return lo;
}
}
float echoPlaybackLevel(int knob) noexcept {
    constexpr float curve[]={0,.05f,.10f,.15f,.20f,.28f,.4f,.5f,.65f,.8f,1.f};
    return knob<=2?0.f:table11(curve,knob);
}
int studioRecordWiper(int knob) noexcept {
    // 090800 -> 3FFF3F (mode 0). 09019C..0901A3 rounds the settled wiper.
    constexpr float wiper[]={1.f,.95f,.90f,.80f,.67f,.56f,.50f,.45f,.40f,.30f,.20f};
    const float position=(float(std::clamp(knob,0,255))/255.f)*10.f;
    const int index=std::min(int(position),9);
    const float fraction=position-float(index);
    const float target=wiper[index]*(1.f-fraction)+wiper[index+1]*fraction;
    return int(255.f*target+.5f);
}
void Echo::LowCutStage::set(float baseHz,float hz,bool startup) noexcept {
    stepTarget=-std::expm1(-.00006545f*hz);
    amountTarget=1.f-baseHz/hz;
    if(startup) {step=stepTarget;amount=amountTarget;}
}
void Echo::LowCutStage::advance() noexcept {
    step=follow(step,stepTarget,.001f); amount=follow(amount,amountTarget,.001f);
}
float Echo::LowCutStage::process(float input,float& low) const noexcept {
    low=follow(low,input,step);
    return input-amount*low;
}
void StudioWearFilter::configure(int amount,bool startup,int medium) noexcept {
    // TYPE 1: 090C06 and 090C0D select 0C033E and 0C0332.
    constexpr float hz[]={15000,12000,10000,8000,6000,5000,4200,3600,3100,2700,2400};
    constexpr float q[]={.7f,.7f,.7f,.7f,.7f,.7f,.7f,.7f,.7f,.7f,.85f};
    constexpr float drum[]={15000,12000,10000,8000,7000,5500,4000,2000,1600,1000,500};
    constexpr float tape[]={15000,10000,8000,6000,5000,3000,2700,2400,2100,1800,1500};
    stepTarget=table11(medium==1?drum:medium==2?tape:hz,amount)*.0000654519463f;
    dampingTarget=1.f/table11(q,amount);
    if(startup) {step=stepTarget; damping=dampingTarget;}
}
float StudioWearFilter::process(float input) noexcept {
    // 0B1355..1367, expressed relative to the Wear=0 response already
    // measured into the Studio core. The filter is traversed on every write.
    constexpr float baseStep=15000.f*.0000654519463f, baseDamping=1.f/.7f;
    constexpr float baseA2=1.f-baseStep*baseDamping;
    constexpr float baseA1=baseStep*baseStep-1.f-baseA2;
    step=follow(step,stepTarget,.002f); damping=follow(damping,dampingTarget,.002f);
    const float ratio=step/baseStep, b0=ratio*ratio;
    const float a2=1.f-step*damping, a1=step*step-1.f-a2;
    const float out=b0*input+delay1;
    delay1=(b0*baseA1)*input-a1*out+delay2;
    delay2=(b0*baseA2)*input-a2*out;
    return out;
}
void Echo::prepare(double rate) {
    ring.assign(ringSize,0.f);
    hostStep=dspRate/std::clamp(rate,8000.,384000.);
    clear();
}
float Echo::Motor::nextRandom(uint32_t& state) noexcept {
    // Separate firmware streams at 0B14B6 and 0B14D1.
    state=state*1103515245u+12345u;
    return float((state>>16)&0x7fffu)/32768.f;
}
void Echo::Motor::configure(int amount,int medium,int speed,bool startup) noexcept {
    if(!startup && amount==knob && medium==type && speed==speedMode) return;
    knob=amount;speedMode=speed;
    constexpr float slowCurve[]={.001f,.007f,.010f,.013f,.016f,.019f,.022f,.025f,.030f,.040f,.050f};
    constexpr float drumCurve[]={.001f,.008f,.015f,.020f,.027f,.034f,.044f,.055f,.070f,.085f,.110f};
    constexpr float tapeCurve[]={.0002f,.001f,.002f,.0025f,.0028f,.003f,.0034f,.0037f,.004f,.004f,.004f};
    constexpr float quadratureCurve[]={.001f,.003f,.006f,.008f,.010f,.011f,.012f,.013f,.014f,.019f,.026f};
    constexpr float noiseCurve[]={.001f,.003f,.008f,.018f,.030f,.040f,.050f,.070f,.100f,.160f,.240f};
    constexpr float interval[]={4,4,4,3.5f,3,2.5f,2,1.5f,1,.5f,0};
    constexpr float whiteCurve[]={.002f,.003f,.007f,.010f,.014f,.020f,.025f,.030f,.035f,.040f,.040f};
    constexpr float stepCurve[]={.010f,.015f,.020f,.025f,.030f,.035f,.040f,.045f,.055f,.090f,.150f};
    constexpr float stepInterval[]={8,7,7,6,6,6,6,5,4,4,3};
    type=medium;
    enabled=amount!=0;
    slowTarget=medium==0?.4f*table11(slowCurve,amount):table11(medium==1?drumCurve:tapeCurve,amount);
    quadrature=(medium==0?.25f:medium==1?0.f:1.f)*table11(quadratureCurve,amount);
    noiseDepth=(medium==0?.25f:medium==1?1.f:.5f)*table11(noiseCurve,amount);
    stepDepth=medium==2?1.5f*table11(stepCurve,amount):0.f;
    stepPeriod=int(6000.f*table11(stepInterval,amount))+1;
    const float divisor=speed==0?8.8f:speed==2?2.2f:4.4f;
    whiteDepth=(medium==1?.3f:.8f)*table11(whiteCurve,amount)*.175f*1.5f*divisor;
    drumScale=.4f*std::pow(divisor,.3f);
    // 090976 and 0909BE supply two resonator coefficients. The 713/1997 Hz
    // Drum captures select the lower response, peaking around 42 Hz at normal speed.
    resonanceStep=.08999642f/std::sqrt(divisor);
    speedScale=speed==0?1.5f:speed==2?1.f:1.2f;
    if(!enabled) slowTarget=quadrature=noiseDepth=whiteDepth=stepDepth=0;
    noisePeriod=int(6000.f*table11(interval,amount))+1;
    if(startup) slow=slowTarget;
}
float Echo::Motor::NoiseFilter::highpass(float input,float step,float damping) noexcept {
    low+=step*band;
    const float high=damping*(input-band)-low;
    band+=step*high;
    return high;
}
void Echo::Motor::updateMediaNoise() noexcept {
    // 0B0827..08D9: white noise through two state-variable stages.
    const float drive=.7f*rumble.highpass(.5f-nextRandom(whiteSeed),.00010471976f,1.42857146f);
    resonance.highpass(drive,resonanceStep,1.f/6.f);
    const float bright=6.f*resonance.band;
    // DM(0747) changes less frequently than the 0748 speed drift.
    if(++stepTicks>=stepPeriod) {stepTicks=0;stepInput=nextRandom(stepSeed);}
    const float transient=1.5f*steps.highpass(stepInput,.008377581f,2.f/3.f);
    // 0B08FF updates R2 to the new band state before 0B090A scales it.
    texture=whiteDepth*bright+stepDepth*transient+noiseDepth*.7f*noiseBand;
}
float Echo::Motor::drumShape(float velocity) noexcept {
    // 0B13E6..1403: symplectic oscillator and rising-zero phase correction.
    const float k=2.f*(1.f+.5f*rateJitter)*(.00045816365f/4.4f)*velocity;
    const float priorY=drumY;
    drumX-=k*drumY;
    drumY+=k*drumX;
    if(std::abs(drumY)<k && priorY<drumY) {drumX=1;drumY=0;}
    return drumMotionProfile(drumX,secondaryPhase);
}
void Echo::Motor::updateMediaShape(float velocity) noexcept {
    float slowShape=0;
    if(type==1) slowShape=drumScale*drumShape(velocity);
    else {
        phase+=velocity*(1.+10.*rateJitter)*(1.4/1.2)/24000.;
        if(phase>=1.) phase-=1.;
        slowShape=.75f*float(std::cos(6.283185307179586*phase));
    }
    // 0B0A70..0B0AA6: this cycle advances at a different rate on
    // each revolution. Drum uses it as a gate, Tape also mixes it in.
    secondaryPhase+=cycleRate*(.0001178135f/(4.4f*6.2831853f))*velocity;
    if(secondaryPhase>=1.f) {
        constexpr float rates[]={12,17,13,5};
        secondaryPhase-=1.f;cycleRate=rates[cycleIndex];cycleIndex=(cycleIndex+1)%4;
    }
    const float folded=(.5f-std::abs(1.f-2.f*secondaryPhase))*speedScale;
    pitched=slow*slowShape+quadrature*folded;
}
float Echo::Motor::advance(float velocity) noexcept {
    if(!enabled && slow<1.e-7f) return 1.f;
    if(divider==0) {
        // 0B0977..0986 smooths the primary target by .005 each control block.
        slow=follow(slow,slowTarget,.005f);
        if(++rateTicks>1500) {
            rateTicks=0;
            rateJitter=nextRandom(rateSeed);
        }
        if(++noiseTicks>=noisePeriod) {
            noiseTicks=0;
            noiseInput=std::clamp(.5f-nextRandom(noiseSeed),-.1f,.1f);
        }
        // 0B08F3..090B, with the 018C..018E initial data words.
        constexpr float step=.00013089970f, damping=1.42857146f;
        noiseLow+=step*noiseBand;
        const float high=damping*(noiseInput-noiseBand)-noiseLow;
        noiseBand+=step*high;
        noiseHigh=.7f*high;
        if(type!=0) updateMediaNoise();
    }
    if(type!=0 && divider%4==0) updateMediaShape(velocity);
    divider=(divider+1)%16;
    if(type!=0) return 1.f/(1.f+pitched+texture);
    // Studio uses the same phase at 0B1442..145D and 0B13C0..13C7.
    // Normal-speed base rate and control cadence cross-checked on the 828.
    phase+=velocity*(1.+.5*rateJitter)/96000.;
    if(phase>=1.) phase-=1.;
    const float folded=float(std::abs(1.-2.*phase)-.5);
    const float sine=.75f*float(std::sin(6.283185307179586*phase));
    return 1.f/(1.f+slow*folded+quadrature*sine+noiseDepth*noiseHigh);
}
float Echo::ReturnBand::process(float input,float numerator,float a1,float a2) noexcept {
    const float feed=numerator*input;
    const float output=feed+first;
    first=second-a1*output;
    second=-feed-a2*output;
    return output;
}

void Echo::clear() noexcept {
    write=valid=0; heads={}; preFir={}; writeFir={}; postFir={};
    feedbackLow=feedbackReturn=recordLow=recordBass=recordTreble=envelope=0;
    headFilter=previousWrite=previousInput=0; previousWet=currentWet={};
    playbackDelay={}; playbackIndex=0;
    playbackCutLow={}; returnCutLow=0; referenceOffset={};
    wear={}; wearInputLow=lowBody=0;
    mediumInputLow=mediumReturnLow=0; drumReturnDelay={};drumReturnFraction=0;loopBands={}; drumMid={}; drumUpper={};
    motor={};
    stereoHistory={}; stereoIndex={};
    hostPhase=mediumPhase=0; initial=true;
}
void Echo::configure(const EchoSettings& s) noexcept {
    const int wiper=studioRecordWiper(s.recLevel);
    // Relative to the 0.1.3 first echo: fit to the -48 dBFS tone at three settings.
    // Interpolate the measured dB gains against the firmware wiper position.
    const float mid=float(studioRecordWiper(128));
    const float slope=wiper>=mid ? 6.f/(255.f-mid) : 6.56f/(mid-51.f);
    recordGainTarget=std::pow(10.f,(-.09f+(mid-float(wiper))*slope-(s.lineInput?10.f:0.f))/20.f);
    if(initial) recordGain=recordGainTarget;
    wear.configure(s.wear,initial,s.medium);
    motor.configure(s.mechanics,s.medium,s.speed,initial);
    colourTarget=s.medium==1?1.f:s.medium==2?.4f:0.f;
    drumTarget=s.medium==1?1.f:0.f;tapeTarget=s.medium==2?1.f:0.f;
    constexpr float drumReturnHz[]={15000,12000,10000,8000,7000,5500,4000,2000,1600,1000,500};
    drumPole=-std::expm1(-.00006545f*.27f*table11(drumReturnHz,s.wear));
    if(initial){colour=colourTarget;drumBlend=drumTarget;tapeBlend=tapeTarget;}
    // 090C01..05 gives A = .8 + .7*(1-Wear). Only fresh input gets
    // this tilt: the feedback return is subtracted after that stage.
    wearPreemphasisTarget=-.7f*(std::clamp(s.wear,0,255)/255.f)*emphasisPole/emphasisDenominator;
    if(s.medium!=0) {
        const float fresh=1.f-std::clamp(s.wear,0,255)/255.f;
        const float emphasis=s.medium==1?fresh*fresh*fresh*fresh:0.f;
        wearPreemphasisTarget=(emphasis-unwornEmphasis)*emphasisPole/emphasisDenominator;
    }
    if(initial) wearPreemphasis=wearPreemphasisTarget;
    const auto ratios=spacing(static_cast<uint8_t>(s.spacingValue));
    const float speedRatio=s.speed==0?.5f:s.speed==2?2.f:1.f;
    const float duration=s.tappedSeconds>0?std::clamp(s.tappedSeconds,.1f,s.speed==0?4.f:2.f)*speedRatio:normalTimeSeconds(static_cast<uint8_t>(s.time));
    // Two normal-speed captures differed even with the same performance CCs.
    // Keep the earlier time anchors available for replaying that recording.
    const float timeFraction=std::clamp((duration-.2f)/(.50196f-.2f),0.f,1.f);
    const bool previousGeometry=useEarlierGeometry;
    useEarlierGeometry=s.earlierTiming && s.speed==1;
    const float transitTrim=useEarlierGeometry?(.00093f-.00040f*timeFraction):0.f;
    int count=0; centerTarget=1;
    for (size_t i=0;i<4;++i) {
        // The earlier capture's burst interference has another 3 samples
        // of common travel at 48 kHz, with its fourth head held fixed.
        const float trim=useEarlierGeometry?(3.f/48000.f)*(1.f-ratios[i]):0.f;
        distanceTarget[i]=float(normalTicks*((duration-transitTrim)*ratios[i]+trim));
        distanceDrive[i]=distanceTarget[i]*headStep[i];
        if(initial || previousGeometry!=useEarlierGeometry) {
            const float next=useEarlierGeometry?distanceTarget[i]:settledFromAbove(distanceTarget[i],headStep[i]);
            if(!initial) referenceOffset[i]+=distance[i]-next;
            distance[i]=next;
            earlierDistance[i]=next;
        }
        playTarget[i]=s.level[i]*(s.play[i]==2?1.f:s.play[i]==1?127.f/255:0.f);
        fbTarget[i]=s.feedback[i]?-1.f:0.f;
        count+=s.feedback[i];
        // The panel's centre is MIDI 64. The pedal's 7-bit pan values cover
        // even bytes 0..254. 090465..09047D divides the byte by 255 before
        // both square roots. CC127 consequently retains a little left echo.
        const float pan=std::clamp(s.pan[i],-1.f,1.f);
        const float rightPower=(128.f+pan*(pan<0.f?128.f:126.f))/255.f;
        leftTarget[i]=std::sqrt(1.f-rightPower);
        rightTarget[i]=std::sqrt(rightPower);
        if (!s.monoSum && (leftTarget[i]<=.68f || leftTarget[i]>=.76f)) centerTarget=0;
    }
    normTarget=count>1?std::pow(float(count),-.8f):1.f;
    stereoCenterTarget=s.monoSum?0.f:centerTarget;
    speedTarget=s.speed==0?.5f:s.speed==2?2.f:1.f;
    repeatsTarget=s.oscillate?.40f:feedbackTable(s.repeats); mixTarget=s.mix;
    // 0905FD and 09069B: output-level and REPEATS-dependent record-filter tables.
    constexpr float bassHz[]={2,2,2,2,2,2,2,2,10,50,120};
    playbackTarget=echoPlaybackLevel(s.echoLevel);
    // Full Echo Level adds a medium-dependent lift above the CC100
    // reference. Studio's 1 kHz first pass measures another 1.47 dB.
    if(s.echoLevel>200) {
        const float topLift=s.medium==0?.19f:.15f;
        playbackTarget*=1.f+topLift*(s.echoLevel-200)/55.f;
    }
    bassTarget=-std::expm1(-.000065451f*table11(bassHz,s.repeats));
    // Studio Low Cut. Measured relative to the captured zero setting: the
    // first traversal follows 3FFFC9, successive traversals have an extra
    // 120*(1 + x*x) Hz high-pass (090A98..090AC5).
    constexpr float cutCurve[]={30,45,60,80,80,100,130,170,200,240,300};
    const float cut=std::clamp(s.lowCut,0,255)/255.f;
    // 090A54..090A8B and 0B0CE5..0D38 use distinct poles for playback
    // and recirculation in the two magnetic media. Studio includes its
    // zero-position response in the calibrated record/playback path.
    constexpr float drumPlayHz[]={40,60,80,100,120,140,170,200,240,270,300};
    constexpr float tapePlayHz[]={20,20,20,20,20,50,80,100,120,140,140};
    constexpr float drumLoopHz[]={80,80,80,120,140,150,170,200,240,300,1000};
    constexpr float tapeLoopHz[]={50,90,140,170,200,240,270,300,340,400,500};
    feedbackPoleTarget=.9949f;
    if(s.medium==1) {
        // Two feedback poles are already present. The 0 and 88 Low Cut
        // measurements separate their combined slope from the head's first pass.
        const float trim=std::min(1.f,float(s.lowCut)/88.f);
        feedbackPoleTarget=.9949f*std::exp(-.00006545f*42.f*trim);
        repeatsTarget*=1.f+.135f*trim;
        playbackCut.set(0,table11(drumPlayHz,s.lowCut),initial);
        returnCut.set(0,1.6f*table11(drumLoopHz,s.lowCut)+94.f*trim,initial);
    } else if(s.medium==2) {
        playbackCut.set(0,table11(tapePlayHz,s.lowCut),initial);
        // The reference loop already has a high-pass around 78 Hz. Replace
        // that pole with the Tape cutoff relative to this reference.
        returnCut.set(78.f,table11(tapeLoopHz,s.lowCut),initial);
    } else {
        playbackCut.set(24.f,.8f*table11(cutCurve,s.lowCut),initial);
        returnCut.set(120.f,120.f*(1.f+cut*cut),initial);
    }
    gainTarget=std::pow(10.f,s.outputDb/20.f);
    if (initial) {
        play=playTarget; fb=fbTarget; left=leftTarget; right=rightTarget;
        normalization=normTarget; velocity=speedTarget; center=centerTarget; stereoCenter=stereoCenterTarget;
        playbackGain=playbackTarget; bassStep=bassTarget;
        repeats=repeatsTarget; feedbackPole=feedbackPoleTarget; mix=mixTarget; gain=gainTarget; initial=false;
    }
}
float Echo::diffuseLeft(float input) noexcept {
    // 0B106D..0B10A4, 0C01E6. PanelC places this cascade in the left
    // return, with 1.2 gain; when summed both returns take the direct wet bus.
    constexpr std::array<size_t,4> lengths={19,83,89,97};
    size_t base=0;
    for(size_t i=0;i<lengths.size();++i) {
        float& delayed=stereoHistory[base+stereoIndex[i]];
        const float output=.4f*input+delayed;
        delayed=input-.4f*output;
        input=output;
        if(++stereoIndex[i]==lengths[i]) stereoIndex[i]=0;
        base+=lengths[i];
    }
    return 1.2f*input;
}
float Echo::ringRead(int age) const noexcept {
    if (age>valid) return 0;
    int index=write-age;
    if (index<0) index+=ringSize;
    return ring[static_cast<size_t>(index)];
}
void Echo::mediumStep(float recordSample) noexcept {
    // Fixed travel relative to Studio. On Drum, the 200 and 326 ms
    // markers accumulate the same offset on each pass with the motor still.
    const float headOffset=5.f*drumBlend-7.3f*tapeBlend;
    for (size_t i=0;i<4;++i) {
        const float position=std::max(1.f,distance[i]+referenceOffset[i]+headOffset);
        const int age=int(position);
        const float newer=ringRead(age);
        const float sample=newer+(position-float(age))*(ringRead(age+1)-newer);
        auto& h=heads[i]; h[2]=h[1]; h[1]=h[0]; h[0]=sample;
    }
    ring[static_cast<size_t>(write)]=std::clamp(recordSample,-1.f,1.f);
    if (++write==ringSize) write=0;
    if (valid<ringSize) ++valid;
}
void Echo::internalStep(float input) noexcept {
    // Studio calibration separates the converter/input level from feedback
    // reinjection. F01, 48 kHz, Rec Level 64, Echo Level 100 (7-bit MIDI).
    recordGain=follow(recordGain,recordGainTarget,.002f);
    const float stageInput=recordGain*input;
    // Odd-symmetric soft compression calibrated to the strongest 1 kHz probe.
    // Only fresh audio crosses this stage, before recording and before feedback is added.
    const float preamp=stageInput/std::sqrt(1.f+4.8f*stageInput*stageInput);
    const float shapedInput=shapedBus(preamp);
    wearPreemphasis=follow(wearPreemphasis,wearPreemphasisTarget,.002f);
    const float tiltedInput=shapedInput+wearPreemphasis*(shapedInput-wearInputLow);
    wearInputLow=follow(wearInputLow,shapedInput,1.f-relativeInputPole);
    drumBlend=follow(drumBlend,drumTarget,.002f);tapeBlend=follow(tapeBlend,tapeTarget,.002f);
    mediumInputLow=follow(mediumInputLow,tiltedInput,.029f+.0032f*tapeBlend);
    mediumReturnLow=follow(mediumReturnLow,feedbackReturn,drumPole);
    // Drum64 and Tape64 isolate separate first and recirculating traversals.
    // Tape first traversal, calibrated with the open fourth head. Its
    // upper-band lift differs from the colour accumulated on later repeats.
    const float tapeInput=.0834f*tiltedInput-.1217f*mediumInputLow;
    const float writeInput=tiltedInput+drumBlend*(.403f*tiltedInput-.252f*mediumInputLow)+tapeBlend*tapeInput;
    float writeReturn=feedbackReturn+drumBlend*(1.15f*mediumReturnLow-.92f*feedbackReturn);
    writeReturn+=tapeBlend*(.10f*mediumReturnLow);
    // Residual colour on each traversal. The bass-rich and broadband
    // bursts agree on a Drum lift near 270 Hz and a dip near 1.2 kHz.
    // Tape has a small lift in the upper band. The poles run at 96 kHz.
    constexpr std::array<float,3> steps={.008148f,.038509f,.150945f}; // 125, 600, 2500 Hz
    for(size_t k=0;k<steps.size();++k) loopBands[k]=follow(loopBands[k],writeReturn,steps[k]);
    const float body=loopBands[1]-loopBands[0];
    const float presence=loopBands[2]-loopBands[1];
    const float tapeReturn=-.0446f*loopBands[1]+.1376f*presence+.0216f*(writeReturn-loopBands[2]);
    writeReturn+=drumBlend*(.119f*body-.12f*presence)+tapeBlend*tapeReturn;
    // Residual colour on successive Drum passes at 200 and 326 ms. These
    // two 96 kHz band-passes have unity gain at 1150 Hz (Q .8) and 3600 Hz (Q .55).
    const float midBand=drumMid.process(writeReturn,.04488804f,-1.90481560f,.91022392f);
    const float upperBand=drumUpper.process(writeReturn,.17506931f,-1.60427557f,.64986137f);
    writeReturn+=drumBlend*(-.04388228f*midBand+.06470722f*upperBand);
    const float excitation=.30f*(.14f*writeInput-1.055f*writeReturn);
    // 0B0AFB..0B0B25 shapes the combined input and feedback at double
    // rate. The 200/326 ms intermodulation probes calibrate the relative
    // Drum operating levels here and after the recording high-pass.
    const float recordDrive=1.f+8.f*drumBlend;
    const auto phases=upsample(preFir,recordDrive*excitation);
    float recorded=downsample(postFir,phases)/recordDrive;
    recorded=std::clamp(7.f*recorded,-.9999f,.9999f);
    const float saturation=15.5f*tapeBlend;
    recorded/=std::sqrt(1.f+saturation*recorded*recorded);
    envelope=std::max(.000003f,.99973965f*envelope+.00026038f*std::abs(recorded));
    // 0B0B32..0B0B50: raise the recording high-pass corner as the
    // rectified signal builds up. Drum's detector scale is calibrated
    // from the change between the -36 and -18 dBFS multitone returns.
    const float bassEnvelope=envelope*(1.f+7.5f*drumBlend);
    const float w=(5.f+400.f*bassEnvelope)*.00006545f;
    recordLow+=w*(1-.5f*w)*(recorded-recordLow);
    const float high=recorded-recordLow;
    bassStep=follow(bassStep,bassTarget,.0005f);
    recordBass=follow(recordBass,high,bassStep);
    colour=follow(colour,colourTarget,.002f);
    // 0B136F..0B1381 clips and applies another cubic after bass removal.
    // Products generated here enter the head without crossing that filter again.
    const float filtered=high-recordBass;
    constexpr float drumDrive=7.35f;
    const float drumSignal=record::soft(std::clamp(drumDrive*filtered,-1.f,1.f))/(1.5f*drumDrive);
    const float signal=filtered+drumBlend*(drumSignal-filtered);
    lowBody=follow(lowBody,signal,.027f);
    const float driven=shapedBus(signal+colour*(.25f*lowBody-.1f*signal*signal*signal));
    // 0B1374..138E: max(3000,24000-32000*envelope) drives the exponential pole.
    const float cutoff=std::max(3000.f,24000.f-32000.f*envelope);
    const float trebleStep=1.f-std::exp(-.00006545f*cutoff);
    recordTreble=follow(recordTreble,driven,trebleStep);
    const auto staged=upsample(writeFir,wear.process(recordTreble));
    velocity=follow(velocity,speedTarget,.00010f);
    const float motion=motor.advance(velocity);
    const double increment=double(velocity)*motion/4.4;
    for (float v:staged) {
        for(size_t i=0;i<4;++i) {
            referenceOffset[i]*=.9995f;
            if(useEarlierGeometry) {
                earlierDistance[i]+=(distanceTarget[i]-earlierDistance[i])*headStep[i];
                distance[i]=float(earlierDistance[i]);
            } else {
                distance[i]=(1.f-headStep[i])*distance[i]+distanceDrive[i];
            }
        }
        headFilter=.374f*headFilter+.626f*v;
        const double next=mediumPhase+increment;
        if (next>=1.) {
            const float fraction=float((1.-mediumPhase)/increment);
            mediumStep(previousWrite+fraction*(headFilter-previousWrite));
            mediumPhase=next-1.;
        } else mediumPhase=next;
        previousWrite=headFilter;
    }
    const Heads taps=interpolate(heads,float(mediumPhase));
    float sum=0, sumL=0, sumR=0;
    for (size_t i=0;i<4;++i) {
        fb[i]=smoothHeadGain(fb[i],fbTarget[i]);
        play[i]=smoothHeadGain(play[i],playTarget[i]);
        left[i]=smoothHeadGain(left[i],leftTarget[i]);
        right[i]=smoothHeadGain(right[i],rightTarget[i]);
        const float p=taps[i]*play[i];
        sum+=p; sumL+=p*left[i]; sumR+=p*right[i];
    }
    normalization=smoothHeadGain(normalization,normTarget);
    repeats=smoothHeadGain(repeats,repeatsTarget);
    returnCut.advance();
    feedbackPole=follow(feedbackPole,feedbackPoleTarget,.001f);
    // 0B0C7B..0B0C92 clips the weighted heads before the feedback high-pass.
    // Overlapping 331/443/521 Hz notes expose products made on later traversals.
    const float returnDrive=1.f+4.5f*drumBlend;
    const float returnSignal=feedbackStage(taps,fb,normalization*returnDrive)/returnDrive;
    const float filteredReturn=filterFeedback(returnSignal,repeats,feedbackPole,feedbackLow);
    const float loop=returnCut.process(filteredReturn,returnCutLow);
    // 0B0C7B..0B0CF5 returns the head sum through a separate filter path.
    // The coded Drum packets measure another 2.6 internal samples on each
    // recirculation once first-head travel is matched. A first-order all-pass
    // supplies the fraction without progressively dulling the repeats.
    drumReturnFraction=drumReturnDelay[2]+.25f*(drumReturnDelay[1]-drumReturnFraction);
    drumReturnDelay={loop,drumReturnDelay[0],drumReturnDelay[1]};
    feedbackReturn=loop+drumBlend*(drumReturnFraction-loop);
    center=follow(center,centerTarget,.004f);
    // 0B0CCD..0B0CD8 shapes playback after summing the enabled heads.
    // Full and half playback with identical feedback isolate this stage's drive.
    const float playbackDrive=1.f+2.2f*drumBlend;
    const auto playbackBus=[playbackDrive](float value) noexcept {
        return shapedBus(playbackDrive*value)/playbackDrive;
    };
    const float mid=.7f*playbackBus(.666f*sum);
    previousWet=currentWet;
    playbackGain=follow(playbackGain,playbackTarget,.0005f);
    // First arrival has another ~0.43 ms relative to the recirculating period.
    // Place it on playback only, so it does not accumulate around the feedback loop.
    playbackDelay[playbackIndex]={playbackGain*(center*mid+(1-center)*playbackBus(.8f*sumL)),
                playbackGain*(center*mid+(1-center)*playbackBus(.8f*sumR))};
    // N4 first-arrival / direct spectrum, measured on the 828 at 48 kHz.
    // Use the fixed 96 kHz clock and keep the FIR outside the recirculating path.
    constexpr std::array<float,7> response={.4870958f,.2008438f,.1251838f,.0468485f,
                                            -.0063862f,-.0569477f,-.0530901f};
    const size_t read=playbackIndex+playbackDelay.size()-41;
    constexpr size_t mask=63;
    playbackCut.advance();
    for(size_t ch=0;ch<2;++ch) {
        float filtered=response[0]*playbackDelay[read & mask][ch];
        for(size_t j=1;j<response.size();++j)
            filtered+=response[j]*(playbackDelay[(read-j)&mask][ch]+playbackDelay[(read+j)&mask][ch]);
        currentWet[ch]=playbackCut.process(filtered,playbackCutLow[ch]);
    }
    stereoCenter=follow(stereoCenter,stereoCenterTarget,.004f);
    const float decorrelated=diffuseLeft(currentWet[0]);
    currentWet[0]+=stereoCenter*(decorrelated-currentWet[0]);
    playbackIndex=(playbackIndex+1)&mask;
    mix=follow(mix,mixTarget,.002f); gain=follow(gain,gainTarget,.002f);
}
std::array<float,2> Echo::processWet(float input) noexcept {
    input=std::isfinite(input)?std::clamp(input,-1.f,1.f):0;
    double crossing=1.-hostPhase;
    while (crossing<=hostStep) {
        internalStep(previousInput+float(crossing/hostStep)*(input-previousInput));
        crossing+=1.;
    }
    hostPhase=1.+hostStep-crossing;
    previousInput=input;
    return {previousWet[0]+float(hostPhase)*(currentWet[0]-previousWet[0]),
            previousWet[1]+float(hostPhase)*(currentWet[1]-previousWet[1])};
}
}
