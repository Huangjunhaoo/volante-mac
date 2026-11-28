#include "Core.h"
#include "RecordFilters.h"
#include "Echo.h"
#include <iostream>
#include <algorithm>
#include <iomanip>
#include <string>
int main(int argc, char** argv) {
    using namespace volante;
    std::cout<<std::setprecision(9);
    if(argc==2 && std::string(argv[1])=="--drum-profile") {
        float x,phase;
        while(std::cin>>x>>phase) std::cout<<drumMotionProfile(x,phase)<<"\n";
        return 0;
    }
    if (argc==2 && std::string(argv[1])=="--spacing") {
        for (int v=0;v<256;++v) {
            std::cout<<v; for (auto h:spacing(v)) std::cout<<" "<<h;
            std::cout<<" "<<normalTimeSeconds(v)<<"\n";
        }
        return 0;
    }
    if (argc==2 && std::string(argv[1])=="--record-wiper") {
        for(int knob=0;knob<=255;++knob) std::cout<<studioRecordWiper(knob)<<"\n";
        return 0;
    }
    if (argc==2 && std::string(argv[1])=="--record-filter") {
        std::array<float,9> history{}; std::array<float,18> dec{};
        float input;
        while (std::cin>>input) {
            const auto pair=record::upsample(history,input);
            std::cout<<pair[0]<<" "<<pair[1]<<" "<<record::downsample(dec,pair)<<"\n";
        }
        return std::cin.eof()?0:2;
    }
    if (argc==3 && std::string(argv[1])=="--studio-wear") {
        StudioWearFilter wear;
        wear.configure(std::stoi(argv[2]),true);
        float x;
        while(std::cin>>x) std::cout<<wear.process(x)<<"\n";
        return std::cin.eof()?0:2;
    }
    // One state per row: phase, global feedback scale, 4 gains, 4x3 history samples.
    if (argc==2 && std::string(argv[1])=="--kernel") {
        float phase, scale;
        while (std::cin>>phase) {
            Heads gains{}; Histories hist{};
            if (!(std::cin>>scale)) return 2;
            for (float& g:gains) if (!(std::cin>>g)) return 2;
            for (auto& row:hist) for(float& x:row) if (!(std::cin>>x)) return 2;
            auto heads=interpolate(hist,phase);
            for(float h:heads) std::cout<<h<<" ";
            std::cout<<feedbackStage(heads,gains,scale)<<"\n";
        }
        return std::cin.eof() ? 0 : 2;
    }
    if (argc==2 && std::string(argv[1])=="--return-filter") {
        float shaped, repeats, pole, state;
        while (std::cin>>shaped>>repeats>>pole>>state) {
            const float result=filterFeedback(shaped,repeats,pole,state);
            std::cout<<result<<" "<<state<<"\n";
        }
        return std::cin.eof() ? 0 : 2;
    }
    if(argc==2 && std::string(argv[1])=="--monitor-test") {
        for(double rate:{44100.,48000.,96000.}) {
            RoutingMonitor m; m.prepare(rate);
            float l[2048],r[2048]; float* data[]={l,r};
            std::fill_n(l,2048,.5f); std::fill_n(r,2048,-.25f);
            m.process(data,2,2048,false,0);
            if(l[0]!=0||r[2047]!=0) return 1;
            std::fill_n(l,2048,.5f); std::fill_n(r,2048,-.25f);
            m.process(data,2,2048,true,0);
            if(l[2047]!=.5f||r[2047]!=-.25f) return 1;
            m.process(data,2,2048,false,0);
            if(l[0]!=0||r[0]!=0) return 1;
        }
        return 0;
    }
    std::cerr<<"Usage: volante_render --spacing | --kernel | --return-filter | --monitor-test\n";
    return 2;
}
