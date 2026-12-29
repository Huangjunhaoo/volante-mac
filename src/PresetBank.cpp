#include "Processor.h"
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
using namespace juce;
using namespace volante;
namespace {
struct BankFileLock {
    explicit BankFileLock(File folder)
        : fd(::open(folder.getChildFile(".write-lock").getFullPathName().toRawUTF8(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600)) {}
    bool acquire() const{return fd>=0 && ::flock(fd,LOCK_EX|LOCK_NB)==0;}
    ~BankFileLock(){if(fd>=0)::close(fd);}
    const int fd;
};
File programFolder() {
    auto root=SystemStats::getEnvironmentVariable("VOLANTE_TEST_LIBRARY",{});
    if(root.isNotEmpty()) return File(root);
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Application Support/Volante/Programs");
}
String defaultName(int slot) {
    static const char* defaults[]={"Studio","Drum","Tape","Four heads"};
    if(slot==Processor::manual)return "Manual";
    return isPositiveAndBelow(slot,4)?String(defaults[slot]):"Preset "+String(slot);
}
bool libraryEnabled(const Processor& p) {
    return p.wrapperType==AudioProcessor::wrapperType_Standalone || p.wrapperType==AudioProcessor::wrapperType_AudioUnit ||
           SystemStats::getEnvironmentVariable("VOLANTE_TEST_LIBRARY",{}).isNotEmpty();
}
}

void Processor::seedAuditionSlots() {
    // The released 0.2.13 guitar audition states, expressed in the panel's native units.
    for(int slot:{4,5}) {
        if(hasSlot(slot))continue;
        auto& patch=patches[slot];
        const bool drum=slot==4;
        for(int i=0;i<Count;++i)patch.v[i]=controls[i].initial;
        patch.v[Medium]=drum?1.f:2.f;patch.v[volante::Time]=drum?0.f:62.f;
        patch.v[Repeats]=drum?194.f:132.f;patch.v[LowCut]=drum?88.f:89.f;
        patch.v[Wear]=128;patch.v[Mechanics]=193;patch.v[Spring]=142;patch.v[Decay]=198;
        patch.v[EchoLevel]=255;patch.v[Mix]=43;patch.v[OutputMode]=1;patch.v[Ramp]=156;
        patch.v[Play1]=0;patch.v[Play2]=0;patch.v[Play3]=0;
        patch.v[Pan1]=-1;patch.v[Pan2]=-.39f;patch.v[Pan3]=.37f;
        titles[slot]=drum?"Drum 200 ms":"Tape Stereo Spring";
        patch.withRouting=true;patch.valid=true;
    }
}
void Processor::seedWarmTape() {
    constexpr int slot=6;
    if(hasSlot(slot))return;
    auto& patch=patches[slot];
    for(int i=0;i<Count;++i) patch.v[i]=controls[i].initial;
    // Nixie v2, Volante 04 "Middle In". Its stored time is the full
    // four-head span at the selected speed, independently of the Time knob.
    patch.v[Medium]=2;
    patch.v[Speed]=0;
    patch.v[volante::Time]=129;
    patch.v[TapMs]=335;
    patch.v[RecLevel]=132;
    patch.v[Mechanics]=4;
    patch.v[Repeats]=159;
    patch.v[EchoLevel]=114;
    patch.v[LowCut]=1;
    patch.v[Wear]=4;
    patch.v[Spacing]=0;
    patch.v[Spring]=27;
    patch.v[Decay]=44;
    patch.v[Ramp]=127;
    patch.v[SosRepeats]=255;
    patch.v[SosLevel]=255;
    // Half playback already applies 127/255 in the echo engine.
    patch.v[Play1]=1;
    patch.v[Play3]=1;
    patch.v[Level2]=254;
    patch.v[Fb1]=1;
    patch.v[Fb3]=1;
    patch.v[Fb4]=0;
    patch.v[OutputMode]=0;
    // Match the energy of the first four arrivals relative to the direct
    // signal on the 828 return. Wet mix is a software-only control.
    patch.v[Mix]=45;
    patch.withRouting=true;
    titles[slot]="Warm Tape";
    patch.valid=true;
}
String Processor::programName(int slot) const {
    if(!isPositiveAndBelow(slot,slots))return {};
    const ScopedLock guard(libraryLock);
    return titles[slot].isNotEmpty()?titles[slot]:defaultName(slot);
}
ValueTree Processor::patchTree(int slot) const {
    ValueTree out("Patch");out.setProperty("slot",slot,nullptr);
    out.setProperty("name",titles[slot],nullptr);
    out.setProperty("withRouting",patches[slot].withRouting.load(),nullptr);
    for(int i=0;i<Count;++i)out.setProperty(controls[i].id,patches[slot].v[i].load(),nullptr);
    return out;
}
void Processor::restorePatch(ValueTree patch) {
    const int slot=int(patch.getProperty("slot",-1));
    if(!patch.hasType("Patch") || !isPositiveAndBelow(slot,slots))return;
    auto& p=patches[slot];
    if(bool(patch.getProperty("deleted",false))) {p.valid=false;titles[slot].clear();return;}
    if(!patch.hasProperty("medium"))return;
    for(int i=0;i<Count;++i)p.v[i]=jlimit(controls[i].low,controls[i].high,float(patch.getProperty(controls[i].id,controls[i].initial)));
    titles[slot]=patch.getProperty("name").toString().substring(0,64);
    p.withRouting=bool(patch.getProperty("withRouting",false));p.valid=true;
}
bool Processor::writeProgram(int slot,ValueTree patch,bool checkVersion) {
    if(!libraryEnabled(*this))return true;
    auto folder=programFolder();
    if(folder.createDirectory().failed())return false;
    const auto file=folder.getChildFile(String(slot).paddedLeft('0',3)+".xml");
    BankFileLock lock(folder);
    if(!lock.acquire())return false;
    if(checkVersion) {
        auto current=parseXML(file);
        if((!current && file.existsAsFile()) || (current?current->getStringAttribute("revision"):String{})!=fileVersions[slot]) {
            if(current){restorePatch(ValueTree::fromXml(*current));fileVersions[slot]=current->getStringAttribute("revision");++bankRevision;}
            return false;
        }
    }
    const auto version=Uuid().toString();
    patch.setProperty("revision",version,nullptr);
    TemporaryFile temp(file);
    auto xml=patch.createXml();
    if(!xml || !xml->writeTo(temp.getFile()) || !temp.overwriteTargetFileWithTemporary())return false;
    fileVersions[slot]=version;return true;
}
void Processor::readLibrary() {
    if(!libraryEnabled(*this))return;
    fileVersions.fill({});
    for(const auto& file:programFolder().findChildFiles(File::findFiles,false,"*.xml")) {
        if(file.getSize()>65536)continue;
        if(auto xml=parseXML(file)) {
            auto patch=ValueTree::fromXml(*xml);
            const int slot=int(patch.getProperty("slot",-1));
            if(isPositiveAndBelow(slot,slots) && slot!=manual && file.getFileNameWithoutExtension()==String(slot).paddedLeft('0',3)) {
                restorePatch(patch);fileVersions[slot]=patch.getProperty("revision").toString();
            }
        }
    }
}
// Called only with libraryLock held, outside processBlock. Retain a failed
// write as the original snapshot. A later save to the same slot wins.
void Processor::stageProgramWrites() {
    for(int slot=0;slot<slots;++slot) {
        auto& s=savedSlots[slot];
        for(auto* buffer:{&s.midi,&s.panel}) {
            const auto ticket=buffer->ticket.load();
            if(ticket<=s.consumed)continue;
            ValueTree next("Patch");
            next.setProperty("slot",slot,nullptr);
            next.setProperty("name",titles[slot],nullptr);
            next.setProperty("withRouting",buffer->withRouting.load(),nullptr);
            for(int i=0;i<Count;++i)next.setProperty(controls[i].id,buffer->values[i].load(),nullptr);
            if(buffer->ticket.load()!=ticket) {pendingLibraryWrite=true;continue;}
            s.queued=std::move(next);
            s.consumed=ticket;
        }
    }
}
void Processor::flushProgramWrites() {
    if(!pendingLibraryWrite.exchange(false))return;
    const ScopedLock guard(libraryLock);
    stageProgramWrites();
    for(int slot=0;slot<slots;++slot) {
        auto& snapshot=savedSlots[slot].queued;
        if(!snapshot.isValid())continue;
        if(writeProgram(slot,snapshot))snapshot=ValueTree();
        else pendingLibraryWrite=true;
    }
}
bool Processor::saveProgram(int slot,const String& name) {
    if(!isPositiveAndBelow(slot,slots) || slot==manual)return false;
    const ScopedLock guard(libraryLock);
    const auto before=serial.load();
    auto next=patchTree(slot);
    for(int i=0;i<Count;++i)next.setProperty(controls[i].id,value(Param(i)),nullptr);
    next.setProperty("name",name.trim().isEmpty()?defaultName(slot):name.trim().substring(0,64),nullptr);
    next.setProperty("withRouting",true,nullptr);
    if(!writeProgram(slot,next))return false;
    savedSlots[slot].consumed=before;savedSlots[slot].queued=ValueTree();
    if(loaded<0)captureManual(true);
    restorePatch(next);selected=slot;loaded=slot;++bankRevision;
    updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}
bool Processor::renameProgram(int slot,const String& name) {
    if(!hasSlot(slot) || slot==manual || name.trim().isEmpty())return false;
    const ScopedLock guard(libraryLock);
    const auto before=serial.load();
    auto next=patchTree(slot);next.setProperty("name",name.trim().substring(0,64),nullptr);
    if(!writeProgram(slot,next,true))return false;
    savedSlots[slot].consumed=before;savedSlots[slot].queued=ValueTree();
    titles[slot]=next["name"].toString();++bankRevision;
    updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));return true;
}
bool Processor::removeProgram(int slot) {
    if(!hasSlot(slot) || slot==manual)return false;
    const ScopedLock guard(libraryLock);
    const auto before=serial.load();
    ValueTree empty("Patch");empty.setProperty("slot",slot,nullptr);empty.setProperty("deleted",true,nullptr);
    if(libraryEnabled(*this)) {
        // Keep a recoverable snapshot, including when the source is an old embedded favorite.
        auto backups=programFolder().getChildFile("Deleted Presets");
        if(backups.createDirectory().failed())return false;
        auto archive=backups.getNonexistentChildFile(String(slot).paddedLeft('0',3)+" "+File::createLegalFileName(programName(slot)),".xml");
        auto xml=patchTree(slot).createXml();
        if(!xml || !xml->writeTo(archive))return false;
    }
    if(!writeProgram(slot,empty,true))return false;
    savedSlots[slot].consumed=before;savedSlots[slot].queued=ValueTree();
    restorePatch(empty);if(loaded==slot)loaded=-1;++bankRevision;
    updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));return true;
}
bool Processor::programEdited() const {
    const int slot=loaded;
    if(!hasSlot(slot))return false;
    const auto& p=patches[slot];
    for(int i=0;i<Count;++i) {
        if(value(GlobalTime) && (i==volante::Time || i==TapMs))continue;
        if(i==Input || i==OutputDb || i==TimingRef || i==LineInput || i==KillDry || i==Persist ||
           i==GlobalTime || i==Enabled || i==MidiChannel || (!p.withRouting && (i==Mix || i==OutputMode)))continue;
        if(std::abs(p.v[i].load()-value(Param(i)))>.0001f)return true;
    }
    return false;
}
