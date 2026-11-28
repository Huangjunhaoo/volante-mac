#pragma once
#include "PanelHardware.h"
namespace panelUI {
class PresetRow final:public TextButton {
public:
    std::function<void()> menu;
    int number=0;String title;bool filled=false,active=false;
    void mouseDown(const MouseEvent& e) override {popup=e.mods.isPopupMenu();if(popup){if(menu)menu();}else TextButton::mouseDown(e);}
    void mouseUp(const MouseEvent& e) override {if(popup){popup=false;return;}TextButton::mouseUp(e);}
    void paintButton(Graphics& g,bool over,bool down) override {
        const auto r=getLocalBounds().toFloat();const bool selected=getToggleState();
        g.setColour(selected?Colour(0xff5c5543):(over||down)?Colour(0xff484338):Colour(0xff38352d));g.fillRoundedRectangle(r,4);
        if(selected){g.setColour(olive);g.fillRoundedRectangle(0,5,3,r.getHeight()-10,1.5f);}
        drawLegend(g,String(number).paddedLeft('0',3),{11,0,32,r.getHeight()},12,quiet,Justification::centredLeft);
        drawLegend(g,filled?title:"+",{50,0,r.getWidth()-70,r.getHeight()},14,cream,filled?Justification::centredLeft:Justification::centredRight,selected);
        if(active)lamp(g,r.getRight()-11,r.getCentreY(),2.8f,green,true);
    }
private:bool popup=false;
};
class PresetDrawer final:public Component {
public:
    explicit PresetDrawer(Processor& processor):p(processor) {
        for(auto* c:std::initializer_list<Component*>{&prev,&next,&load,&save,&name,&channel})addAndMakeVisible(*c);
        prev.onClick=[this]{browse(-1);};next.onClick=[this]{browse(1);};
        prev.setTitle("Previous preset page");next.setTitle("Next preset page");
        for(int i=0;i<8;++i){auto& row=rows[i];addAndMakeVisible(row);
            row.onClick=[this,i]{select(page*8+i);};
            row.menu=[this,i]{context(page*8+i,rows[i]);};}
        name.setInputRestrictions(64);name.setTitle("Preset name");name.setTextToShowWhenEmpty("Preset name",quiet);
        load.onClick=[this]{if(p.hasSlot(selected)){p.recallFavorite(selected);sync(true);}};
        save.onClick=[this]{if(selected<0)return;if(p.saveProgram(selected,name.getText())){
            lastLoaded=p.loaded;select(selected);notice="Saved "+padded(selected);
        }else notice="Could not save";sync();};
        channel.addItemList(volante::choicesFor(volante::MidiChannel),1);channel.setTitle("Preset MIDI channel");
        channelLink=std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"midiChannel",channel);
        sync(true);
    }
    void sync(bool reset=false) {
        const int loaded=p.loaded.load();
        if(reset || loaded!=lastLoaded){lastLoaded=loaded;select(loaded>=0?loaded:p.selected.load());}
        if(revision!=p.bankRevision.load()){revision=p.bankRevision.load();refresh();}
    }
    void resized() override {
        auto r=getLocalBounds().reduced(15,10);r.removeFromTop(34);
        auto nav=r.removeFromTop(25);prev.setBounds(nav.removeFromLeft(32));next.setBounds(nav.removeFromRight(32));
        r.removeFromTop(9);for(auto& row:rows)row.setBounds(r.removeFromTop(30).reduced(0,1));
        r.removeFromTop(8);load.setBounds(r.removeFromTop(28));r.removeFromTop(10);
        name.setBounds(r.removeFromTop(28));r.removeFromTop(5);save.setBounds(r.removeFromTop(28));channel.setBounds(r.removeFromBottom(24).removeFromRight(77));
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff292822));g.setColour(Colour(0xff68614d));g.drawVerticalLine(0,0,float(getHeight()));
        drawLegend(g,"Presets",{15,8,100,27},20,cream,Justification::centredLeft,true);
        drawLegend(g,notice,{115,9,float(getWidth()-129),24},11,quiet,Justification::centredRight);
        drawLegend(g,padded(8*page)+String::fromUTF8("  –  ")+padded(jmin(Processor::slots-1,8*page+7)),{48,44,float(getWidth()-96),25},14,cream);
        drawLegend(g,"MIDI channel",{15,float(getHeight()-35),125,25},13,quiet,Justification::centredLeft);
    }
private:
    Processor& p;std::array<PresetRow,8> rows;
    TextButton prev{"<"},next{">"},load{"Load Selected Slot"},save{"Save to Selected Slot"};
    TextEditor name;ComboBox channel;std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> channelLink;
    int page=0,selected=-1,lastLoaded=-2;unsigned revision=~0u;String notice;
    std::unique_ptr<AlertWindow> dialog;
    static String padded(int n){return String(n).paddedLeft('0',3);}
    void select(int n){
        selected=n;if(n>=0)page=n/8;
        name.setText(p.hasSlot(n)?p.programName(n):String{},false);notice.clear();refresh();
    }
    void browse(int delta){page=jlimit(0,(Processor::slots-1)/8,page+delta);select(-1);}
    void refresh(){
        for(int i=0;i<8;++i){auto& b=rows[i];int n=page*8+i;b.setVisible(n<Processor::slots);if(n>=Processor::slots)continue;
            b.number=n;b.filled=p.hasSlot(n)||n==Processor::manual;b.title=p.programName(n);b.active=n==p.loaded.load();
            b.setButtonText("PC "+padded(n));b.setTitle(b.getButtonText()+" "+(b.filled?b.title:"Empty"));
            b.setToggleState(n==selected,dontSendNotification);b.repaint();}
        prev.setEnabled(page>0);next.setEnabled((page+1)*8<Processor::slots);
        load.setEnabled(p.hasSlot(selected));save.setEnabled(selected>=0 && selected!=Processor::manual);
        name.setEnabled(save.isEnabled());repaint();
    }
    void context(int n,Component& anchor) {
        if(!p.hasSlot(n)||n==Processor::manual)return;
        PopupMenu m;m.addItem(1,"Rename preset...");m.addItem(2,"Delete preset...");
        const auto version=p.bankRevision.load();Component::SafePointer<PresetDrawer> weak(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&anchor),[weak,n,version](int pick){
            if(weak && pick && weak->p.bankRevision==version)weak->ask(n,pick==1,version);});
    }
    void ask(int n,bool renaming,unsigned version) {
        dialog=std::make_unique<AlertWindow>(renaming?"Rename preset":"Delete preset","PC "+padded(n)+"   "+p.programName(n),MessageBoxIconType::NoIcon,this);
        if(renaming){dialog->addTextEditor("name",p.programName(n),"Name");dialog->getTextEditor("name")->setInputRestrictions(64);}
        dialog->addButton(renaming?"Rename":"Delete",1);dialog->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
        Component::SafePointer<PresetDrawer> weak(this);
        dialog->enterModalState(true,ModalCallbackFunction::create([weak,n,renaming,version](int answer){
            if(!weak)return;auto d=std::move(weak->dialog);
            if(!answer || !d)return;
            if(version!=weak->p.bankRevision){weak->notice="Slot changed";weak->refresh();return;}
            bool ok=renaming?weak->p.renameProgram(n,d->getTextEditorContents("name")):weak->p.removeProgram(n);
            weak->lastLoaded=weak->p.loaded;weak->select(n);weak->notice=ok?(renaming?"Renamed":"Deleted"):"Could not update";weak->refresh();
        }));
    }
};
}
