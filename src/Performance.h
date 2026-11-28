#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace volante {
using StereoFrame=std::array<float,2>;

// A fixed amount of tape, expressed in samples at normal motor speed.
// Only prepare allocates; clearing invalidates recorded ranges immediately.
class PerformanceTape {
public:
    void prepare(double rate) {
        sampleRate=rate;
        loop.assign(size_t(std::ceil(rate*32)),{});
        // One maximum head interval for the reader, another for incoming wet audio.
        maxWindow=int(std::ceil(rate*4));
        history.assign(size_t(2*maxWindow)+2,{});
        reset();
    }
    void reset() noexcept {
        length=used=0;clearHistory();
        capturePhase=position=histPosition=0; motor=1; pausedGain=1; state=0;
        previous={};
    }
    void clearHistory() noexcept {
        historyWrite=histCount=window=anchor=0;
        histPosition=0;wasHold=wasReverse=false;playingWindow=false;
    }
    void splice() noexcept {
        if(state==0) {used=0;capturePhase=0;previous={};state=1;}
        else if(state==1) closeLoop();
        else {state=0;length=used=0;position=0;}
    }
    bool atSpeed() const noexcept {return motor>=.99999f;}
    int status() const noexcept {return state;}
    void setMotor(float speed,bool pause,bool ramp,float rampAmount) noexcept {
        speedFactor=speed;
        motorTarget=pause?0.f:1.f;
        if(ramp) {
            const float seconds=1.85f*std::pow(.035f,rampAmount);
            motorStep=float(1./(sampleRate*seconds));
        } else motorStep=1;
    }
    StereoFrame process(StereoFrame wet,float fresh,bool sos,bool reverse,bool hold,
                        float loopGain,float retention,int echoFrames) noexcept {
        motor+=std::clamp(motorTarget-motor,-motorStep,motorStep);
        pausedGain+=std::clamp((motor<.001f?0.f:1.f)-pausedGain,-.01f,.01f);
        const StereoFrame feed={fresh+wet[0],fresh+wet[1]};
        if(!sos && state!=0) {state=0;length=used=0;}
        StereoFrame result=wet;
        if(sos && state==1 && motor>0) {
            const double advance=motor*speedFactor;
            const double next=capturePhase+advance;
            for(double edge=1;edge<=next && state==1;++edge) {
                const float frac=float((edge-capturePhase)/advance);
                for(int ch=0;ch<2;++ch) loop[used][ch]=previous[ch]+frac*(feed[ch]-previous[ch]);
                if(++used==int(loop.size())) closeLoop();
            }
            capturePhase=next-std::floor(next);
        } else if(sos && state==2 && length>0) {
            const int a=int(position),b=a+1==length?0:a+1;
            const float fraction=float(position-a);
            for(int ch=0;ch<2;++ch) result[ch]+=loopGain*pausedGain*(loop[a][ch]+fraction*(loop[b][ch]-loop[a][ch]));
            const double delta=(reverse?-1.:1.)*motor*speedFactor;
            const double next=position+delta;
            const int steps=std::abs(int(std::floor(next))-a);
            if(!hold) {
                for(int j=0;j<steps;++j) {
                    const int at=(a+(reverse?-j:j)+length)%length;
                    for(int ch=0;ch<2;++ch) loop[at][ch]=std::clamp(loop[at][ch]*retention+feed[ch],-1.f,1.f);
                }
            }
            position=next;
            while(position<0) position+=length;
            while(position>=length) position-=length;
        }
        previous=feed;
        // In echo mode use the last head-4 interval for infinite or reverse playback.
        const int capacity=int(history.size());
        if(!sos && (hold || reverse || motor!=1.f)) {
            if(!playingWindow || (hold && !wasHold)) {
                window=std::max(1,std::min({echoFrames,histCount,maxWindow}));
                anchor=historyWrite;
                histPosition=reverse?window-1.:0.;
                playingWindow=true;
            } else if(reverse!=wasReverse) {
                // The next sample follows the playhead in its new direction.
                histPosition+=reverse?-2.*motor:2.*motor;
                histPosition=std::fmod(histPosition,double(window));
                if(histPosition<0) histPosition+=window;
            }
            const int start=(anchor-window+capacity)%capacity;
            const int ix=int(histPosition), a=(start+ix)%capacity,b=(start+(ix+1)%window)%capacity;
            for(int ch=0;ch<2;++ch)
                result[ch]=histCount?pausedGain*(history[a][ch]+float(histPosition-ix)*(history[b][ch]-history[a][ch])):0;
            histPosition+=(reverse?-motor:motor);
            if(histPosition<0 || histPosition>=window) {
                if(hold) histPosition+=histPosition<0?window:-window;
                else playingWindow=false;
            }
        } else playingWindow=false;
        if(!hold && motor>.001f) {
            history[historyWrite]=wet;
            if(++historyWrite==capacity) historyWrite=0;
            histCount=std::min(capacity,histCount+1);
        }
        wasHold=hold; wasReverse=reverse;
        return result;
    }
private:
    void closeLoop() noexcept {length=used;position=0;state=length?2:0;}
    std::vector<StereoFrame> loop,history;
    int state=0,length=0,used=0,historyWrite=0,histCount=0,window=0,maxWindow=0,anchor=0;
    double sampleRate=48000,position=0,capturePhase=0,histPosition=0;
    float motor=1,motorTarget=1,motorStep=1,speedFactor=1,pausedGain=1;
    StereoFrame previous{};
    bool wasHold=false,wasReverse=false,playingWindow=false;
};
}
