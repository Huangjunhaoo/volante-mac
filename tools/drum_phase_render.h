// Offline measurement harness. The live engine uses its own motor.
namespace volante {
struct DrumPhaseBench {
    static void readOffset(Echo& echo,float frames) noexcept {
        // referenceOffset is in medium ticks. Allow for its four .9995 smoothing
        // steps per 48 kHz sample; pilot validation measures residual timing.
        echo.referenceOffset[3]=frames*float(Echo::normalTicks/48000.)*1.00125f;
    }
};
}

void renderDrumPhase(const File& source,const File& target,const File& trace,String mode) {
    const bool panel=mode=="panel-spring";
    const bool reference=mode=="ref",spring=mode=="spring" || panel;
    const bool open=reference || mode=="open" || mode=="stereo-open";
    check(open || spring || mode=="magnetic" || mode=="echo","unknown phase render mode");
    WavAudioFormat format;
    auto input=source.createInputStream();
    check(input!=nullptr,"phase probe input missing");
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(input.release(),true));
    check(reader && reader->sampleRate==48000 && reader->numChannels==2,"phase probe format");
    const int frames=int(reader->lengthInSamples);
    MemoryBlock timing;
    check(reference || (trace.loadFileAsData(timing) && timing.getSize()==sizeof(float)*frames),"phase trace length");
    auto* delays=static_cast<const float*>(timing.getData());
    AudioBuffer<float> result(2,frames);
    check(reader->read(&result,0,frames,0,true,true),"phase probe read");
    volante::Echo echo;echo.prepare(48000);
    volante::EchoSettings cfg;
    cfg.medium=1;cfg.time=0;cfg.speed=1;cfg.wear=128;cfg.recLevel=128;cfg.lowCut=88;
    cfg.repeats=194;cfg.echoLevel=254;cfg.mechanics=0;cfg.monoSum=!spring && mode!="stereo-open" && mode!="magnetic";
    cfg.play={0,0,0,2};cfg.feedback={false,false,false,!open};cfg.level[3]=254.f/255;
    if(!cfg.monoSum)cfg.pan={-1.f,-25.f/64,23.f/63,0.f};
    if(panel) {
        cfg.level[3]=1;
        cfg.echoLevel=255;
        cfg.pan={-1.f,-.39f,.37f,0.f};
    }
    echo.configure(cfg);
    for(int n=0;n<96000;++n)echo.processWet(0);
    volante::SpringTank tank;if(spring)tank.prepare(48000);
    std::array<float,volante::SpringTank::quantum> direct{},send{};
    for(int pos=0;pos<frames;pos+=int(direct.size())) {
        const int count=std::min(int(direct.size()),frames-pos);
        for(int n=0;n<count;++n) {
            if(!reference)volante::DrumPhaseBench::readOffset(echo,delays[pos+n]);
            direct[n]=result.getSample(0,pos+n);
            const auto wet=echo.processWet(direct[n]);send[n]=.5f*(wet[0]+wet[1]);
            for(int ch=0;ch<2;++ch)result.setSample(ch,pos+n,wet[ch]);
        }
        if(spring) {
            tank.process(direct.data(),send.data(),count,142,198,volante::echoPlaybackLevel(cfg.echoLevel),1,128);
            for(int ch=0;ch<2;++ch)result.addFrom(ch,pos,direct.data(),count);
        }
    }
    auto dst=target.createOutputStream();check(dst && dst->setPosition(0) && dst->truncate().wasOk(),"phase output");
    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(dst.get(),48000,2,24,{},0));
    check(bool(writer),"phase writer");dst.release();
    check(writer->writeFromAudioSampleBuffer(result,0,frames),"phase output write");
}

void renderDrumSpringKernels(const File& target) {
    constexpr int frames=3*48000;
    AudioBuffer<float> output(2,frames);
    for(int path=0;path<2;++path) {
        volante::SpringTank tank;tank.prepare(48000);
        std::array<float,volante::SpringTank::quantum> fresh{},heads{};
        for(int pos=-48000;pos<frames;) {
            const int count=std::min<int>(fresh.size(),(pos<0?0:frames)-pos);
            fresh.fill(0);heads.fill(0);
            if(pos==0)(path==0?fresh:heads)[0]=1;
            tank.process(fresh.data(),heads.data(),count,142,198,volante::echoPlaybackLevel(254),1,128);
            if(pos>=0)output.copyFrom(path,pos,fresh.data(),count);
            pos+=count;
        }
    }
    auto dst=target.createOutputStream();check(dst && dst->setPosition(0) && dst->truncate().wasOk(),"kernel output");
    WavAudioFormat fmt;
    std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(dst.get(),48000,2,24,{},0));
    check(bool(writer),"kernel writer");dst.release();check(writer->writeFromAudioSampleBuffer(output,0,frames),"kernel write");
}
