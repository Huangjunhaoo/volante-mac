#include "../src/Processor.h"
#include <iostream>
#include <dlfcn.h>
using namespace juce;
namespace {
auto beginCount=reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT,"hs_begin"));
auto endCount=reinterpret_cast<size_t(*)(size_t*)>(dlsym(RTLD_DEFAULT,"hs_end"));
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void edit(Processor& p,const char* key,float value){
    auto* param=p.state.getParameter(key);
    param->setValueNotifyingHost(param->convertTo0to1(value));
}
void program(Processor& p,int slot,bool save=false){
    AudioBuffer<float> data(2,128);data.clear();MidiBuffer midi;
    midi.addEvent(MidiMessage::programChange(1,slot),19);
    p.saveArmed=save;
    if(save&&beginCount&&endCount)beginCount();
    p.processBlock(data,midi);
    if(save&&beginCount&&endCount){size_t bytes=0;check(endCount(&bytes)==0,"allocation during MIDI save");}
}
}
int main() {
    try {
        const auto root=SystemStats::getEnvironmentVariable("VOLANTE_TEST_LIBRARY",{});
        check(root.isNotEmpty() && File::isAbsolutePath(root) && !File(root).exists(),"set VOLANTE_TEST_LIBRARY to a new absolute test directory");
        ScopedJuceInitialiser_GUI init;
        for(auto wrapper:{AudioProcessor::wrapperType_AudioUnit,AudioProcessor::wrapperType_Standalone}){
            auto folder=File(root).getChildFile(wrapper==AudioProcessor::wrapperType_AudioUnit?"au":"standalone");
            setenv("VOLANTE_TEST_LIBRARY",folder.getFullPathName().toRawUTF8(),1);
            AudioProcessor::setTypeOfNextNewPlugin(wrapper);
            {
                auto processor=std::make_unique<Processor>();auto& p=*processor;
                p.setPlayConfigDetails(2,2,48000,128);p.prepareToPlay(48000,128);
                edit(p,"mix",80);edit(p,"outputMode",1);edit(p,"time",120);
                program(p,0);program(p,6);program(p,127);
                check(p.value(volante::Time)==120 && p.value(volante::OutputMode)==1 && p.value(volante::Mix)==80,"manual routing");
                edit(p,"globalTime",1);program(p,6);
                check(!p.programEdited() && p.value(volante::Time)==120,"Global Time false dirty flag");
                edit(p,"wear",21);check(p.programEdited(),"ignored a real edit");
                program(p,6);edit(p,"globalTime",0);check(p.programEdited(),"ignored a local time edit");
                program(p,127);
                check(p.saveProgram(22,"Test A"),"initial save");
                MemoryBlock earlier;p.getStateInformation(earlier);
                check(p.renameProgram(22,String::fromUTF8("测试 B")),"rename");
                edit(p,"time",201);program(p,22,true);
                edit(p,"time",202);program(p,22,true);
                edit(p,"time",203);program(p,23,true);
                p.setStateInformation(earlier.getData(),int(earlier.getSize()));
                edit(p,"time",204);program(p,24,true);
                edit(p,"time",205);check(p.saveProgram(24,"Later edit"),"later save");
                edit(p,"time",206);program(p,25,true);check(p.removeProgram(25),"delete");
                edit(p,"time",207);p.storeFavorite(26);
                edit(p,"time",208);program(p,26,true);
                edit(p,"time",209);program(p,27,true);
                edit(p,"time",210);p.storeFavorite(27);
                p.releaseResources();
            }
            for(int i=22;i<=27;++i) {
                auto patch=parseXML(folder.getChildFile(String(i).paddedLeft('0',3)+".xml"));check(patch!=nullptr,"slot missing");
                if(i==25){check(patch->getBoolAttribute("deleted"),"delete overwritten");continue;}
                const int expected[]={202,203,205,0,208,210};
                check(patch->getIntAttribute("time")==expected[i-22],"wrong delayed contents");
                if(i==22)check(patch->getStringAttribute("name")==String::fromUTF8("测试 B"),"restored project replaced title");
            }
            std::cout<<(wrapper==AudioProcessor::wrapperType_AudioUnit?"AU":"Standalone")<<" PASS manual, Global Time, actual edits, saves, title, replacement and deletion\n";
        }
        if(beginCount&&endCount)std::cout<<"PASS no observed malloc/calloc/realloc during MIDI save blocks\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
