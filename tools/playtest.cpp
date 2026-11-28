#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <stdexcept>
#include <chrono>
using namespace juce;
using Changes=std::map<String,float>;
struct Audio { std::vector<float> left,right; };
void require(bool value,const std::string& what) { if (!value) throw std::runtime_error(what); }
void set(AudioProcessor& processor,const Changes& values) {
    for (auto& [name,value]:values) {
        bool found=false;
        for (auto* p:processor.getParameters())
            if (auto* rp=dynamic_cast<RangedAudioParameter*>(p); rp && rp->paramID==name) {
                rp->setValueNotifyingHost(rp->convertTo0to1(value)); found=true; break;
            }
        require(found,"unknown parameter "+name.toStdString());
    }
}
Audio render(const std::vector<float>& x,int rate,int block,const Changes& values,bool rightOnly=false,int inputs=2,
             std::function<void(AudioProcessor&,int)> automation={}) {
    std::unique_ptr<AudioProcessor> p(createPluginFilter());
    p->setPlayConfigDetails(inputs,2,rate,block); set(*p,values); p->prepareToPlay(rate,block);
    Audio result; result.left.resize(x.size()); result.right.resize(x.size());
    MidiBuffer midi; AudioBuffer<float> scratch(2,block);
    for (int offset=0;offset<(int)x.size();offset+=block) {
        const int n=std::min(block,int(x.size())-offset);
        AudioBuffer<float> b(scratch.getArrayOfWritePointers(),2,n); b.clear();
        b.copyFrom(rightOnly?1:0,0,x.data()+offset,n);
        if (automation) automation(*p,offset);
        p->processBlock(b,midi);
        for (int c=0;c<2;++c) {
            const float* data=b.getReadPointer(c);
            auto& dst=c?result.right:result.left;
            for (int i=0;i<n;++i) {
                require(std::isfinite(data[i]) && std::abs(data[i])<=1,"invalid output");
                dst[offset+i]=data[i];
            }
        }
    }
    p->releaseResources();
    return result;
}
std::pair<float,int> peak(const std::vector<float>& v,int from,int to) {
    std::pair<float,int> r{0,from};
    for (int i=from;i<std::min(int(v.size()),to);++i)
        if (std::abs(v[i])>r.first) r={std::abs(v[i]),i};
    return r;
}
float db(float v) {return Decibels::gainToDecibels(v,-150.f);}
void saveWav(const File& file,const Audio& data) {
    WavAudioFormat fmt;
    std::unique_ptr<OutputStream> out=file.createOutputStream();
    require(bool(out) && out->setPosition(0),"open WAV output");
    auto* fileStream=dynamic_cast<FileOutputStream*>(out.get());
    require(fileStream && fileStream->truncate().wasOk(),"truncate WAV");
    std::unique_ptr<AudioFormatWriter> wr(fmt.createWriterFor(out.get(),48000,2,24,{},0));
    require(bool(wr),"WAV writer"); out.release();
    const float* channels[]={data.left.data(),data.right.data()};
    require(wr->writeFromFloatArrays(channels,2,(int)data.left.size()),"write WAV");
}
int main(int argc,char** argv) {
    try {
        require(argc==3,"usage: volante_playtest absolute-di.wav absolute-demo.wav");
        ScopedJuceInitialiser_GUI init;
        const Changes baseline={{"mix",100},{"outputDb",0},{"time",0},{"repeats",220},
            {"fb1",0},{"fb2",0},{"fb3",0},{"fb4",0}};
        for (int rate:{44100,48000,96000}) {
            for (int test=0;test<4;++test) {
                const int space[]={0,68,189,255};
                const float ratios[][4]={{.25f,.50f,.75f,1},{.166f,.333f,.666f,1},
                                        {.236f,.381f,.618f,1},{.414f,.643f,.801f,1}};
                const int speed=test%3;
                const float seconds=.2f*(speed==0?2:speed==1?1:.5f);
                auto c=baseline; c["spacing"]=float(space[test]); c["speed"]=float(speed);
                std::vector<float> x(int(rate*(seconds+.15f))); x[0]=.1f;
                const auto a=render(x,rate,127+test,c);
                require(peak(a.left,0,int(rate*seconds*ratios[test][0]) - int(.001f*rate)).first==0,"wet predelay");
                std::cout<<rate<<" Hz spacing "<<space[test]<<" speed "<<speed<<" peak times (ms)";
                for (int h=0;h<4;++h) {
                    const int predicted=roundToInt(rate*seconds*ratios[test][h]);
                    const auto [pk,at]=peak(a.left,predicted-int(.001f*rate),predicted+int(.0015f*rate));
                    require(pk>.002f && std::abs(at-predicted)<.001f*rate,"head missing/mistimed");
                    std::cout<<" "<<1000.*at/rate;
                }
                std::cout<<"\n";
                require(peak(a.left,int(rate*(seconds+.12f)),x.size()).first<.000001f,"tails with feedback off");
            }
        }
        auto c=baseline; c["play1"]=c["play2"]=c["play3"]=0;
        std::vector<float> pulse(96000); pulse[0]=.1f;
        const auto off=render(pulse,48000,64,c);
        c["fb4"]=1; const auto loop=render(pulse,48000,512,c);
        std::cout<<"Head 4 alone, feedback off/on (dBFS)\n";
        float prev=1;
        for (int i=1;i<=6;++i) {
            // N4 / N4b: normal-speed fourth-head recirculation is about
            // 200.3 ms, with a separate ~0.45 ms to the first playback.
            const int expected=roundToInt((i*.2003+.00045)*48000);
            const auto a=peak(off.left,expected-65,expected+300).first;
            const auto b=peak(loop.left,expected-65,expected+300).first;
            std::cout<<i<<" "<<db(a)<<" "<<db(b)<<"\n";
            require(b>1.e-6f && b<prev,"missing or growing feedback"); prev=b;
            if (i>1) require(a<1.e-7f,"open loop phantom repeat");
        }
        require(peak(loop.left,0,9500).first==0,"hidden playback heads leaked");
        for(int rate:{44100,48000,96000}) {
            auto low=c,high=c; low["recLevel"]=0; high["recLevel"]=255;
            const auto quiet=render(pulse,rate,128,low),loud=render(pulse,rate,128,high);
            const auto arrival=[rate](const Audio& y){return peak(y.left,int(.196*rate),int(.205*rate)).first;};
            require(arrival(loud)>3.6f*arrival(quiet),"Rec level did not drive the recording");
            const auto moving=render(pulse,rate,128,low,false,2,[](auto& p,int n){
                if(n==2048) set(p,{{"recLevel",255}});
            });
            require(moving.left==quiet.left && moving.right==quiet.right,"Rec level changed an existing tail");
            low["mix"]=high["mix"]=0;
            require(render(pulse,rate,128,low).left==render(pulse,rate,128,high).left,"Rec level changed dry guitar");
        }
        {
            std::unique_ptr<AudioProcessor> proc(createPluginFilter());
            set(*proc,{{"recLevel",255},{"wear",73}});
            MemoryBlock memory; proc->getStateInformation(memory);
            auto legacy=AudioProcessor::getXmlFromBinary(memory.getData(),int(memory.getSize()));
            require(legacy!=nullptr,"read legacy preset fixture");
            for(auto* child:legacy->getChildIterator())
                if(child->getStringAttribute("id")=="recLevel"){legacy->removeChildElement(child,true);break;}
            AudioProcessor::copyXmlToBinary(*legacy,memory);
            proc->setStateInformation(memory.getData(),int(memory.getSize()));
            for(auto* p:proc->getParameters()) if(auto* rp=dynamic_cast<RangedAudioParameter*>(p)){
                if(rp->paramID=="recLevel") require(rp->convertFrom0to1(rp->getValue())==128,"legacy Rec level default");
                if(rp->paramID=="wear") require(rp->convertFrom0to1(rp->getValue())==73,"legacy Wear state");
            }
        }
        std::cout<<"Rec level: dry and existing tails preserved at three rates, old settings restored\n";
        auto earlier=c; earlier["timingReference"]=1;
        const auto earlierLoop=render(pulse,48000,128,earlier);
        require(std::abs(peak(earlierLoop.left,9500,9700).second-9585)<=5,"earlier fourth head");
        auto cut=c; cut["lowCut"]=255;
        const auto filtered=render(pulse,48000,128,cut);
        require(filtered.left!=loop.left,"Low Cut did not reach the audio processor");
        auto worn=c; worn["wear"]=255;
        const auto dark=render(pulse,48000,128,worn);
        const float first=peak(dark.left,9500,9800).first;
        require(first>.0003f && first<.85f*peak(loop.left,9500,9800).first,"Wear did not darken the first impulse");
        for(int rate:{44100,48000,96000}) {
            auto initial=worn; initial["wear"]=0;
            const auto sweep=render(pulse,rate,128,initial,false,2,[](auto& p,int n){
                if(n==256) set(p,{{"wear",255}});
                if(n==24576) set(p,{{"wear",0}});
            });
            require(peak(sweep.left,int(.195*rate),int(.209*rate)).first>.0001f,"missing echo after Wear automation");
        }
        const auto cleared=render(pulse,48000,64,c,false,2,[](auto& p,int n){if(n==12032) p.reset();});
        require(peak(cleared.left,12032,pulse.size()).first==0,"clear left stale samples on medium");
        c["play4"]=0; c["play1"]=2; c["pan1"]=-1; c["outputMode"]=1;
        const auto hidden=render(pulse,48000,128,c,true);
        require(peak(hidden.left,11880,12140).first>.001f,"hidden head feedback lost");
        require(peak(hidden.right,0,pulse.size()).first==0,"pan left leakage");
        auto hardRight=c;hardRight["pan1"]=1;
        const auto rightHead=render(pulse,48000,128,hardRight);
        const float separation=db(peak(rightHead.right,2320,2510).first/
                                  peak(rightHead.left,2320,2510).first);
        require(std::abs(separation-24.05f)<.15f,"right-end head separation");
        auto summed=c; summed["outputMode"]=0;
        const auto centered=render(pulse,48000,128,summed);
        require(centered.left==centered.right && peak(centered.right,2320,2510).first>.001f,"Mono Sum dropped a panned head");
        auto middle=c; middle["pan1"]=0;
        const auto stereo=render(pulse,48000,128,middle);
        require(stereo.left!=stereo.right && peak(stereo.right,2320,2510).first>.001f,
                "center stereo playback lost its left all-pass path");
        c["play1"]=1; const auto half=render(pulse,48000,127,c);
        const float ratio=peak(half.left,2320,2510).first/peak(hidden.left,2320,2510).first;
        require(ratio>.48f && ratio<.52f,"half head level"); std::cout<<"Half/full "<<ratio<<"\n";
        c["play1"]=2;
        const auto mono=render(pulse,48000,31,c,false,1);
        require(mono.left==hidden.left,"mono, right input, block partition equivalence");
        c["repeats"]=0;
        const auto zero=render(pulse,48000,512,c);
        c["fb4"]=0;
        const auto disconnected=render(pulse,48000,512,c);
        require(zero.left==disconnected.left && zero.right==disconnected.right,"zero repeats recirculated");
        // At 2 Hz the isolated recording filter retains a tiny impulse tail even when the feedback cable is open.
        c["repeats"]=220; c["fb4"]=1; c["echoLevel"]=0;
        const auto silentPlayback=render(pulse,48000,128,c);
        require(peak(silentPlayback.left,0,pulse.size()).first==0,"Echo Level zero left an audible wet signal");
        const auto reopened=render(pulse,48000,128,c,false,2,[](auto& p,int n){
            if(n==8448) set(p,{{"echoLevel",200}});
        });
        require(peak(reopened.left,11880,12200).first>.0002f,"muting echo level erased the feedback loop");
        // Exercise ring wrap, all four returns, moving transport, hot guitar, and nonfinite input.
        std::vector<float> stress(48000*12);
        for (size_t i=0;i<stress.size();++i) stress[i]=float(.88*std::sin(i*.057)+.14*std::sin(i*.191));
        stress[128]=NAN; stress[129]=INFINITY;
        auto stressSettings=baseline;
        for (int h=1;h<=4;++h) stressSettings["fb"+String(h)]=1;
        stressSettings["repeats"]=255;
        const auto begin=std::chrono::steady_clock::now();
        render(stress,48000,128,stressSettings,false,2,[](auto& p,int n) {
            if (n%3072==0) set(p,{{"speed",float(n/3072%3)},{"time",float(n/83%256)},{"spacing",float(n/43%256)},
                                  {"recLevel",float(n/47%256)},{"lowCut",float(n/101%256)},{"wear",float(n/59%256)},{"timingReference",float(n/3072%2)}});
        });
        const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
        std::cout<<"12 s stress plus validation, wall "<<elapsed<<" s\n";
        WavAudioFormat fmt;
        auto stream=File(argv[1]).createInputStream();
        require(stream!=nullptr,"DI source");
        std::unique_ptr<AudioFormatReader> reader(fmt.createReaderFor(stream.release(),true));
        require(reader && reader->sampleRate==48000 && reader->lengthInSamples>=480000,"48k guitar DI");
        const int n=int(reader->lengthInSamples);
        AudioBuffer<float> dry(1,n); require(reader->read(&dry,0,n,0,true,false),"read guitar DI");
        std::vector<float> x(dry.getReadPointer(0),dry.getReadPointer(0)+n); x.resize(n+48000*2);
        const auto demo=render(x,48000,512,{});
        const auto dryOnly=render(x,48000,512,{{"mix",0}});
        const auto wetOnly=render(x,48000,512,{{"mix",100}});
        const auto noFeedback=render(x,48000,512,{{"fb4",0}});
        int last=n-1; while (last>0 && x[last]==0) --last;
        const int tail=last+int(.65f*48000);
        const auto tailPk=peak(demo.left,tail,tail+24000).first;
        const auto noFbPk=peak(noFeedback.left,tail,tail+24000).first;
        require(tailPk>.00001f && tailPk>20*noFbPk,"default guitar tail needs recirculation");
        require(peak(dryOnly.left,last+1,x.size()).first==0,"dry only tail");
        float null=0;
        for (size_t i=0;i<x.size();++i)
            null=std::max(null,std::abs(demo.left[i]-(.48f*dryOnly.left[i]+.52f*wetOnly.left[i])));
        require(null<1.e-6f,"default dry/wet reconstruction");
        std::cout<<"Default guitar output: input ends at "<<last/48000.<<" s; mix peak "<<db(peak(demo.left,0,x.size()).first)
                 <<" dBFS; tail from "<<tail/48000.<<" s: with feedback "<<db(tailPk)<<" dBFS, without "<<db(noFbPk)
                 <<" dBFS; dry/wet null peak "<<null<<"\n";
        saveWav(File(argv[2]),demo);
        std::cout<<"PASS\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<"\n"; return 1; }
}
