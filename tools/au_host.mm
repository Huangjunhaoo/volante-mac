#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
struct Input {const float* data;unsigned begin;bool rightOnly=false;};
static OSStatus beat(void* ctx,Float64* ppq,Float64* bpm){
    auto pos=static_cast<Input*>(ctx)->begin;
    if(ppq)*ppq=pos/24000.; if(bpm)*bpm=getenv("VOLANTE_TEMPO_CHANGE") && pos>=48000?150.:120.;return 0;
}
static OSStatus meter(void* ctx,UInt32* next,Float32* num,UInt32* den,Float64* bar){
    unsigned pos=static_cast<Input*>(ctx)->begin;
    if(next)*next=(24000-pos%24000)%24000;if(num)*num=3;if(den)*den=4;
    if(bar)*bar=3.*(pos/72000);return 0;
}
static OSStatus transport(void* ctx,Boolean* playing,Boolean* change,Float64* position,Boolean* cycle,Float64* start,Float64* end){
    unsigned pos=static_cast<Input*>(ctx)->begin;if(playing)*playing=pos<96000;
    if(change)*change=pos==0||pos==96000;if(position)*position=pos;if(cycle)*cycle=false;if(start)*start=0;if(end)*end=0;return 0;
}
OSStatus pull(void* arg,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 n,AudioBufferList* dest){
    auto&a=*static_cast<Input*>(arg);
    for(unsigned c=0;c<dest->mNumberBuffers;++c){auto *p=static_cast<float*>(dest->mBuffers[c].mData);if(a.rightOnly&&c==0)std::fill_n(p,n,0.f);else std::copy_n(a.data+a.begin,n,p);}return noErr;
}
static void need(OSStatus s,const char*name){if(s){fprintf(stderr,"%s: %d\n",name,int(s));exit(1);}}
int main(int argc,char**argv){@autoreleasepool{
    auto d=AudioComponentDescription{'aumf','VlE1','ChCk',0,0};
    NSString* plugin=@(getenv("VOLANTE_COMPONENT"));
    NSBundle* bundle=[NSBundle bundleWithPath:plugin];
    if(![bundle load])return 2;
    NSDictionary* spec=[bundle.infoDictionary[@"AudioComponents"] firstObject];
    CFBundleRef cf=CFBundleGetBundleWithIdentifier((__bridge CFStringRef)bundle.bundleIdentifier);
    auto factory=(AudioComponentFactoryFunction)CFBundleGetFunctionPointerForName(cf,(__bridge CFStringRef)spec[@"factoryFunction"]);
    if(!factory)return 2;
    auto c=AudioComponentRegister(&d,(__bridge CFStringRef)spec[@"name"],[spec[@"version"] unsignedIntValue],factory);
    if(!c)return 2;
    AudioUnit au=nullptr;need(AudioComponentInstanceNew(c,&au),"instantiate");
    const int sr=getenv("VOLANTE_HOST_RATE")?atoi(getenv("VOLANTE_HOST_RATE")):48000;
    const int bs=getenv("VOLANTE_HOST_BLOCK")?atoi(getenv("VOLANTE_HOST_BLOCK")):128;
    if(sr<44100||sr>96000||bs<16||bs>2048)return 10;
    UInt32 maxSlice=bs; need(AudioUnitSetProperty(au,kAudioUnitProperty_MaximumFramesPerSlice,0,0,&maxSlice,sizeof(maxSlice)),"max slice");
    auto fmt=AudioStreamBasicDescription{Float64(sr),kAudioFormatLinearPCM,kAudioFormatFlagIsFloat|kAudioFormatFlagIsNonInterleaved|kAudioFormatFlagsNativeEndian|kAudioFormatFlagIsPacked,4,1,4,UInt32(getenv("VOLANTE_CHANNELS")?atoi(getenv("VOLANTE_CHANNELS")):2),32,0};
    for(auto scope:{kAudioUnitScope_Input,kAudioUnitScope_Output}) {
        auto busFormat=fmt;
        if(scope==kAudioUnitScope_Input && getenv("VOLANTE_INPUT_CHANNELS"))
            busFormat.mChannelsPerFrame=UInt32(atoi(getenv("VOLANTE_INPUT_CHANNELS")));
        need(AudioUnitSetProperty(au,kAudioUnitProperty_StreamFormat,scope,0,&busFormat,sizeof(busFormat)),"format");
    }
    UInt32 bytes=0;need(AudioUnitGetPropertyInfo(au,kAudioUnitProperty_ParameterList,0,0,&bytes,nullptr),"parameter list");
    std::vector<AudioUnitParameterID> ids(bytes/4);need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterList,0,0,ids.data(),&bytes),"parameter IDs");
    std::vector<bool> matched(argc);AudioUnitParameterID mixID=0;
    for(auto id:ids){AudioUnitParameterInfo info{};bytes=sizeof(info);need(AudioUnitGetProperty(au,kAudioUnitProperty_ParameterInfo,0,id,&info,&bytes),"param");
        NSString *name=info.cfNameString?(__bridge NSString*)info.cfNameString:@(info.name);
        if([name isEqual:@"Wet mix"])mixID=id;
        for(int i=1;i+1<argc;i+=2){if([name isEqual:@(argv[i])]){
            float norm=atof(argv[i+1]);need(AudioUnitSetParameter(au,id,0,0,info.minValue+(info.maxValue-info.minValue)*norm,0),"set");matched[i]=true;}}
        if(info.cfNameString&&(info.flags&kAudioUnitParameterFlag_CFNameRelease))CFRelease(info.cfNameString);
    }
    for(int i=1;i+1<argc;i+=2)if(!matched[i]){fprintf(stderr,"missing parameter %s\n",argv[i]);exit(3);}
    if(getenv("VOLANTE_VERIFY_STATE")) {
        AudioUnitParameterValue original=0, restored=0, independent=0;
        need(AudioUnitGetParameter(au,mixID,0,0,&original),"read initial MIX");
        CFPropertyListRef state=nullptr; bytes=sizeof(state);
        need(AudioUnitGetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,&bytes),"保存 state");
        AudioUnit au2=nullptr; need(AudioComponentInstanceNew(c,&au2),"instantiate second");
        need(AudioUnitGetParameter(au2,mixID,0,0,&independent),"read second MIX");
        need(AudioUnitSetParameter(au,mixID,0,0,0,0),"set first MIX temporarily");
        need(AudioUnitGetParameter(au2,mixID,0,0,&restored),"read independent MIX");
        if(restored!=independent||original==0)return 8;
        need(AudioUnitSetProperty(au2,kAudioUnitProperty_ClassInfo,0,0,&state,sizeof(state)),"reload state in second");
        need(AudioUnitGetParameter(au2,mixID,0,0,&restored),"read restored second MIX");
        if(std::abs(original-restored)>1e-6)return 9;
        need(AudioUnitSetProperty(au,kAudioUnitProperty_ClassInfo,0,0,&state,sizeof(state)),"restore first");
        fprintf(stderr,"Two instances: independent mutation and state reload passed (mix %.6f -> %.6f)\n",original,restored);
        CFRelease(state); AudioComponentInstanceDispose(au2);
    }
    std::vector<float> input;float tmp[512];size_t read;
    while((read=fread(tmp,4,512,stdin)))input.insert(input.end(),tmp,tmp+read);
    if(input.empty())input.resize(128);
    Input source{input.data(),0,getenv("VOLANTE_RIGHT_ONLY")!=nullptr};AURenderCallbackStruct cb{pull,&source};need(AudioUnitSetProperty(au,kAudioUnitProperty_SetRenderCallback,1,0,&cb,sizeof(cb)),"input callback");
    if(getenv("VOLANTE_BEAT_CHECK")){
        HostCallbackInfo host{};host.hostUserData=&source;host.beatAndTempoProc=beat;host.musicalTimeLocationProc=meter;host.transportStateProc=transport;
        need(AudioUnitSetProperty(au,kAudioUnitProperty_HostCallbacks,0,0,&host,sizeof(host)),"test host clock");
    }
    need(AudioUnitInitialize(au),"initialize");
    if(getenv("VOLANTE_BYPASS")){UInt32 bypass=1;need(AudioUnitSetProperty(au,kAudioUnitProperty_BypassEffect,0,0,&bypass,sizeof(bypass)),"host bypass");}
    bool pc=getenv("VOLANTE_PC_CHECK")!=nullptr;if(pc)need(MusicDeviceMIDIEvent(au,0xc0,6,0,0),"PC006");
    struct Out {UInt32 count;AudioBuffer bufs[2];};
    for(unsigned pos=0;pos<input.size();pos+=bs){
        source.begin=pos;unsigned n=std::min(size_t(bs),input.size()-pos);float left[2048]{},right[2048]{},inter[4096];
        Out output{fmt.mChannelsPerFrame,{{1,UInt32(n*4),left},{1,UInt32(n*4),right}}};AudioTimeStamp ts{};ts.mSampleTime=pos;ts.mFlags=kAudioTimeStampSampleTimeValid;AudioUnitRenderActionFlags flags=0;
        need(AudioUnitRender(au,&flags,&ts,0,n,(AudioBufferList*)&output),"render");
        for(unsigned i=0;i<n;++i){inter[2*i]=left[i];inter[2*i+1]=fmt.mChannelsPerFrame==1?left[i]:right[i];}fwrite(inter,4,n*2,stdout);
    }
    if(pc){[[NSRunLoop currentRunLoop]runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.2]];
        float mix=0;need(AudioUnitGetParameter(au,mixID,0,0,&mix),"read PC result");
        if(std::abs(mix-.45f)>.0001 && std::abs(mix-45.f)>.01){fprintf(stderr,"PC mix %f\n",mix);return 4;}
        fprintf(stderr,"AU MIDI PC006 recalled successfully, with no editor\n");
    }
    AudioUnitUninitialize(au);AudioComponentInstanceDispose(au);fprintf(stderr,"%zu host parameters, %zu frames offline\n",ids.size(),input.size());
}}
