#include "PresetDrawer.h"
using namespace juce;
using namespace volante;
using namespace panelUI;
namespace {
constexpr int faceWidth=788, faceHeight=464, drawerWidth=268;
constexpr int caseHeight=faceHeight-47;
constexpr float panelScale=.90f;
constexpr std::array<Param,9> knobs{RecLevel,Mechanics,volante::Time,Repeats,EchoLevel,LowCut,Wear,Spacing,Spring};
constexpr std::array<int,9> knobX{78,201,394,591,713,78,201,591,713};
constexpr std::array<const char*,9> knobNames{"REC LEVEL","MECHANICS","TIME","REPEATS","ECHO LEVEL","LOW CUT","WEAR","SPACING","SPRING"};
using SliderLink=AudioProcessorValueTreeState::SliderAttachment;
using ComboLink=AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonLink=AudioProcessorValueTreeState::ButtonAttachment;
void drawMeters(Graphics& g,Processor& p,int y) {
    const float peaks[]={p.inputMeter.load(),p.wetMeter.load(),p.outputMeter.load()};
    const char* legends[]={"IN","WET","OUT"};
    for(int i=0;i<3;++i) {
        const int x=230+100*i;
        drawLegend(g,legends[i],{float(x),float(y+14),32,18},10.5f,quiet,Justification::centredLeft,true,.04f);
        const float db=Decibels::gainToDecibels(peaks[i],-60.f);
        for(int j=0;j<9;++j) {
            g.setColour(db>-55.f+j*6?(j>6?amber:green):Colour(0xff464238));
            g.fillRect(x+32+j*5,y+20,3,8);
        }
    }
}
String valueText(Processor& p,Param id) {
    int v=roundToInt(p.value(id));
    if(id==volante::Time) {
        const float speed=p.value(Speed)==0?2.f:p.value(Speed)==2?.5f:1.f;
        return String(p.timeOverrideMs()>0?roundToInt(p.timeOverrideMs()):roundToInt(1000*speed*normalTimeSeconds(uint8_t(v))))+" ms";
    }
    if(id==Spacing){if(v==0)return "Even";if(v==67||v==68)return "Triplet";if(v==189)return "Golden";if(v==255)return "Silver";}
    return String(roundToInt(v*100.f/255.f))+"%";
}
Image caseFinish() {
    Image im(Image::RGB,faceWidth,caseHeight,true);Image::BitmapData data(im,Image::BitmapData::writeOnly);
    Random rng(438991);
    for(int y=0;y<im.getHeight();++y){
        float brush=(rng.nextFloat()-.5f)*2.8f;
        for(int x=0;x<im.getWidth();++x){
            const float u=float(x)/faceWidth,v=float(y)/caseHeight;
            const float lip=std::exp(-float(y)/6.f)*-54.f+11.f*std::exp(-std::pow((y-20.f)/14.f,2.f))
                           -54.f*std::pow(jmax(0.f,(y-(caseHeight-19.f))/19.f),1.7f);
            const float light=7*u-9*v+7*std::sin(2.6f*u+.5f)+lip+brush*.61f+(rng.nextFloat()-.5f)*7.f;
            data.setPixelColour(x,y,Colour(uint8(volanteBrand::caseColour.getRed()+light),uint8(volanteBrand::caseColour.getGreen()+light),uint8(volanteBrand::caseColour.getBlue()+light*.86f)));
        }
    }
    return im;
}
class SettingsDrawer final:public Component {
public:
    explicit SettingsDrawer(Processor& owner):p(owner) {
        auto label=[this](const String& title) -> Label& {
            auto& l=*labels.add(new Label({},title));l.setFont(FontOptions(12.f));l.setColour(Label::textColourId,quiet);addAndMakeVisible(l);return l;};
        for(size_t i=0;i<numIds.size();++i){
            const auto id=numIds[i];auto& s=nums[i];s.setSliderStyle(Slider::LinearHorizontal);
            s.setTextBoxStyle(Slider::TextBoxRight,false,46,21);s.setTitle(controls[id].name);
            addAndMakeVisible(s);label(controls[id].name);
            sliderLinks.push_back(std::make_unique<SliderLink>(p.state,controls[id].id,s));
            if(id==OutputDb){s.setTextValueSuffix(" dB");s.setNumDecimalPlacesToDisplay(1);}
            else if(id==Mix)s.setTextValueSuffix("%");
            else {s.textFromValueFunction=[](double v){return String(roundToInt(v*100./255))+"%";};
                  s.valueFromTextFunction=[](const String& s){return jlimit(0.,255.,s.getDoubleValue()*2.55);};}
            s.updateText();}
        for(size_t i=0;i<menuIds.size();++i){const auto id=menuIds[i];auto& c=menus[i];c.addItemList(choicesFor(id),1);
            c.setTitle(controls[id].name);addAndMakeVisible(c);label(menuNames[i]);comboLinks.push_back(std::make_unique<ComboLink>(p.state,controls[id].id,c));}
        for(size_t i=0;i<switchIds.size();++i){auto id=switchIds[i];auto& b=switches[i];b.setButtonText(controls[id].name);
            if(id==ClockOn && p.usesHostAudio())b.setButtonText("Host sync");
            addAndMakeVisible(b);buttonLinks.push_back(std::make_unique<ButtonLink>(p.state,controls[id].id,b));}
        for(int i=0;i<4;++i)for(int j=0;j<2;++j){
            auto id=j?Param(Level1+i):Param(Pan1+i*3);auto& s=heads[i*2+j];s.setSliderStyle(Slider::LinearHorizontal);
            s.setTextBoxStyle(Slider::NoTextBox,false,0,0);s.setTitle(controls[id].name);s.setTooltip(controls[id].name);
            s.setDoubleClickReturnValue(true,j?255:0);addAndMakeVisible(s);
            sliderLinks.push_back(std::make_unique<SliderLink>(p.state,controls[id].id,s));}
        for(int i=0;i<3;++i){auto& b=tabs[i];b.setButtonText(StringArray{"Sound","Heads","I/O"}[i]);b.onClick=[this,i]{page=i;layout();};addAndMakeVisible(b);}
        const char* actions[]={"Sound on Sound","Reverse","Pause","Ramp stop","Infinite","Oscillate","Splice","Clear tails","Mute output"};
        for(int i=0;i<9;++i){auto& b=actionsUI[i];b.setButtonText(actions[i]);addAndMakeVisible(b);}
        actionsUI[0].onClick=[this]{p.sos=!p.sos.load();};actionsUI[1].onClick=[this]{p.reverse=!p.reverse.load();};
        actionsUI[2].onClick=[this]{p.pause=!p.pause.load();};actionsUI[3].onClick=[this]{p.brake=!p.brake.load();};
        actionsUI[4].onClick=[this]{p.hold=!p.hold.load();};actionsUI[5].onClick=[this]{p.osc=!p.osc.load();};
        actionsUI[6].onClick=[this]{p.splice();};actionsUI[7].onClick=[this]{p.reset();};actionsUI[8].onClick=[this]{p.muted=!p.muted.load();};
    }
    void sync(){
        const bool values[]={p.sos,p.reverse,p.pause,p.brake,p.hold,p.osc};
        for(int i=0;i<6;++i)actionsUI[i].setToggleState(values[i],dontSendNotification);
        actionsUI[6].setEnabled(p.sos);actionsUI[8].setButtonText(p.muted?"Unmute output":"Mute output");
        for(int i=0;i<4;++i)heads[2*i].setEnabled(p.value(OutputMode)!=0);
        menus[3].setEnabled(p.value(Speed)==1);
    }
    void resized() override {layout();}
    void paint(Graphics& g) override{
        g.fillAll(Colour(0xff292822));g.setColour(Colour(0xff68614d));g.drawVerticalLine(0,0,float(getHeight()));
        drawLegend(g,"Live edit",{15,8,185,27},20,cream,Justification::centredLeft,true);
        if(page==1){drawLegend(g,"PAN",{44,92,87,22},11,quiet);drawLegend(g,"LEVEL",{152,92,85,22},11,quiet);
            for(int i=0;i<4;++i)drawLegend(g,String(i+1),{15,float(120+36*i),20,23},14,cream);}
    }
private:
    Processor& p;int page=0;OwnedArray<Label> labels;
    const std::array<Param,6>numIds{Decay,Ramp,SosRepeats,SosLevel,Mix,OutputDb};
    const std::array<Param,4>menuIds{Input,OutputMode,LineInput,TimingRef};
    const std::array<const char*,4>menuNames{"Input","Output mode","Input headroom","Timing reference"};
    const std::array<Param,6>switchIds{EchoOn,SpringOn,Persist,KillDry,ClockOn,GlobalTime};
    std::array<Slider,6>nums;std::array<Slider,8>heads;std::array<ComboBox,4>menus;
    std::array<ToggleButton,6>switches;std::array<TextButton,3>tabs;std::array<TextButton,9>actionsUI;
    std::vector<std::unique_ptr<SliderLink>>sliderLinks;std::vector<std::unique_ptr<ComboLink>>comboLinks;std::vector<std::unique_ptr<ButtonLink>>buttonLinks;
    void layout(){
        for(auto* c:getChildren())c->setVisible(false);
        for(int i=0;i<3;++i){tabs[i].setVisible(true);tabs[i].setBounds(14+i*80,46,77,25);tabs[i].setToggleState(i==page,dontSendNotification);}
        auto put=[](Component& c,int x,int y,int w,int h){c.setBounds(x,y,w,h);c.setVisible(true);};
        if(page==0){
            for(int i=0;i<4;++i){put(*labels[i],13,87+35*i,110,24);put(nums[i],118,87+35*i,137,24);}
            for(int i=0;i<2;++i)put(switches[i],13+i*122,234,121,24);
            for(int i=0;i<7;++i)put(actionsUI[i],14+(i%2)*122,279+(i/2)*34,116,27);
        }else if(page==1){for(int i=0;i<8;++i)put(heads[i],40+(i%2)*106,119+(i/2)*36,100,25);}
        else{
            if(p.usesHostAudio()) {
                for(int i=1;i<=2;++i){put(*labels[6+i],13,87+(i-1)*34,111,24);put(menus[i],124,87+(i-1)*34,127,25);}
                for(int i=4;i<6;++i){put(*labels[i],13,167+(i-4)*35,89,24);put(nums[i],101,167+(i-4)*35,154,24);}
                for(int i=2;i<4;++i)put(switches[i],13+(i-2)*122,250,121,24);
                put(switches[4],13,287,242,24);
                put(actionsUI[7],14,334,237,28);
            }else{
                for(int i=0;i<4;++i){put(*labels[6+i],13,87+i*34,111,24);put(menus[i],124,87+i*34,127,25);}
                for(int i=4;i<6;++i){put(*labels[i],13,236+(i-4)*35,89,24);put(nums[i],101,236+(i-4)*35,154,24);}
                for(int i=2;i<6;++i)put(switches[i],13+((i-2)%2)*122,316+((i-2)/2)*32,121,24);
                for(int i=7;i<9;++i)put(actionsUI[i],14+(i-7)*122,402,117,28);
            }
        }
        repaint();
    }
};

class PanelSurface final:public Component,private Timer {
public:
    std::function<void(int)> widthChanged;
    explicit PanelSurface(Processor& processor):p(processor),finish(caseFinish()),presets(p),settings(p) {
        setLookAndFeel(&style);
        for(size_t i=0;i<knobs.size();++i){auto id=knobs[i];auto& s=dials[i];s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            s.setRotaryParameters(MathConstants<float>::pi*1.22f,MathConstants<float>::pi*2.78f,true);
            s.setTextBoxStyle(Slider::NoTextBox,false,0,0);s.setTitle(controls[id].name);s.setName(controls[id].name);
            s.setWantsKeyboardFocus(true);s.setDoubleClickReturnValue(true,controls[id].initial);
            addAndMakeVisible(s);links[i]=std::make_unique<SliderLink>(p.state,controls[id].id,s);}
        type.init(p,Medium,{1,2,0},{"drum","tape","studio"},false);
        speed.init(p,Speed,{0,1,2},{"half","normal","double"},true);
        addAndMakeVisible(type);addAndMakeVisible(speed);
        for(int i=0;i<8;++i){auto& b=head[i];const int n=i%4;bool playback=i<4;
            auto id=Param((playback?Play1:Fb1)+3*n);b.setButtonText(controls[id].name);b.setTitle(controls[id].name);
            b.setTooltip(playback?"Click for playback. Hold to switch full / half level.":"Enable or disable this feedback head.");
            b.onClick=[this,id,i,playback]{
                if(head[i].wasHeld())return;
                if(p.saveArmed){p.storeFavorite(i);return;}
                setParam(p,id,p.value(id)>0?0.f:playback?2.f:1.f);sync();};
            if(playback)b.longPress=[this,id]{setParam(p,id,p.value(id)==1?2.f:1.f);sync();};
            addAndMakeVisible(b);}
        for(int i=0;i<3;++i){foot[i].setButtonText(StringArray{"ON","FAVORITE","TAP"}[i]);addAndMakeVisible(foot[i]);}
        foot[0].onClick=[this]{if(foot[0].wasHeld())return;if(p.sos)p.reverse=!p.reverse.load();else setParam(p,Enabled,!p.value(Enabled));sync();};
        foot[0].longPress=[this]{p.hold=!p.hold.load();sync();};
        foot[1].onClick=[this]{if(foot[1].wasHeld())return;if(p.sos)p.pause=!p.pause.load();else p.favoriteTap();sync();};
        foot[1].longPress=[this]{if(!p.sos)p.saveArmed=true;sync();};
        foot[2].onClick=[this]{if(foot[2].wasHeld())return;if(p.saveArmed || !p.sos)p.tap();else p.splice();sync();};
        foot[2].longPress=[this]{if(!p.saveArmed)p.sos=!p.sos.load();sync();};
        foot[0].setTooltip("Effect on / bypass. In SOS, reverse. Hold for infinite.");
        foot[1].setTooltip("Recall favorite / manual. Hold to choose a save destination. In SOS, pause.");
        foot[2].setTooltip("Tap tempo. Hold for Sound on Sound. In SOS, splice.");
        addAndMakeVisible(edit);addAndMakeVisible(library);addChildComponent(settings);addChildComponent(presets);
        edit.onClick=[this]{drawer(view==1?0:1);};library.onClick=[this]{drawer(view==2?0:2);};
        setSize(faceWidth,faceHeight);startTimerHz(20);sync();
    }
    ~PanelSurface() override{stopTimer();setLookAndFeel(nullptr);}
    void resized() override{
        for(size_t i=0;i<knobs.size();++i)dials[i].setBounds(knobX[i]-45,(i<5?84:194)-45,90,90);
        type.setBounds(253,57,88,56);speed.setBounds(456,57,88,56);
        for(int i=0;i<8;++i)head[i].setBounds(284+(i%4)*62,(i<4?173:215)-17,36,34);
        for(int i=0;i<3;++i)foot[i].setBounds(41+302*i,269,102,119);
        edit.setBounds(595,caseHeight+10,76,28);library.setBounds(678,caseHeight+10,94,28);
        presets.setBounds(faceWidth,0,drawerWidth,faceHeight);settings.setBounds(presets.getBounds());
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff23221e));g.drawImageAt(finish,0,0);
        Rectangle<float> plate(26,36,736,227);
        gradient(g,plate,Colour(0xff2f2e30),Colour(0xff201f20));g.fillRoundedRectangle(plate,6);
        g.setColour(Colour(0xaad8cdaf));g.drawRoundedRectangle(plate.expanded(.7f),6.8f,1);
        for(size_t i=0;i<knobs.size();++i)drawLegend(g,knobNames[i],{float(knobX[i]-60),i<5?130.f:242.f,120,17},14,cream,Justification::centred,true,.024f);
        drawLegend(g,"TYPE",{268,40,73,18},13,cream,Justification::centred,true,.055f);
        drawLegend(g,"SPEED",{449,40,73,18},13,cream,Justification::centred,true,.055f);
        // Screen-printed brackets keep the playback and feedback rows visually paired.
        g.setColour(quiet);Path brackets;
        brackets.startNewSubPath(284,163);brackets.quadraticTo(290,152,302,152);brackets.lineTo(362,152);
        brackets.startNewSubPath(426,152);brackets.lineTo(485,152);brackets.quadraticTo(497,152,504,163);
        brackets.startNewSubPath(284,225);brackets.quadraticTo(290,236,302,236);brackets.lineTo(362,236);
        brackets.startNewSubPath(426,236);brackets.lineTo(485,236);brackets.quadraticTo(497,236,504,225);
        g.strokePath(brackets,PathStrokeType(1.3f));
        drawLegend(g,"playback",{361,144,66,16},13,cream,Justification::centred,true);
        drawLegend(g,"feedback",{361,228,66,16},13,cream,Justification::centred,true);
        for(int i=0;i<4;++i)drawLegend(g,String(i+1),{float(286+62*i),186,32,18},14,cream,Justification::centred,true);
        drawLegend(g,"triplet",{522,162,45,15},10.7f,quiet);drawLegend(g,"golden",{617,162,45,15},10.7f,quiet);
        drawLegend(g,"even",{533,222,32,14},10.7f,quiet);drawLegend(g,"silver",{619,222,34,14},10.7f,quiet);
        g.setColour(quiet.withAlpha(.76f));for(int k=0;k<=22;++k){float a=(1.22f+1.56f*k/22)*MathConstants<float>::pi;
            float x=591+44*std::sin(a),y=194-44*std::cos(a);g.fillEllipse(x-.8f,y-.8f,1.6f,1.6f);}
        const int fx[]={92,394,696};const char* alt[]={"reverse","pause","splice"};
        for(int i=0;i<3;++i)drawLegend(g,alt[i],{float(fx[i]-40),303,80,15},11.5f,ink);
        drawLegend(g,String::fromUTF8("hold (∞)"),{42,386,100,15},10,ink);drawLegend(g,"hold (SOS)",{646,386,100,15},10,ink);
        drawLegend(g,"MAGNETIC ECHO",{157,333,166,21},16,ink,Justification::centred,true,.11f);
        drawLegend(g,"M A C H I N E",{171,354,138,17},11.5f,ink);
        volanteBrand::drawWordmark(g,{460,331,177,36},1.5f);
        g.setColour(Colour(0xff68614d));g.drawHorizontalLine(caseHeight,0,float(faceWidth));
        drawLegend(g,readout,{15,caseHeight+10,201,28},13,cream,Justification::centredLeft,true);
        if(!p.usesHostAudio())drawMeters(g,p,caseHeight);
    }
private:
    void drawer(int n){view=n;settings.setVisible(n==1);presets.setVisible(n==2);if(n==2)presets.sync(true);
        edit.setToggleState(n==1,dontSendNotification);library.setToggleState(n==2,dontSendNotification);
        setSize(faceWidth+(n?drawerWidth:0),faceHeight);
        if(widthChanged)widthChanged(getWidth());
        sync();}
    void timerCallback() override{sync();}
    void sync(){
        for(int i=0;i<8;++i){const int state=roundToInt(p.value(Param((i<4?Play1:Fb1)+(i%4)*3)));
            head[i].state=i<4?state:state*2;head[i].setToggleState(state!=0,dontSendNotification);head[i].repaint();}
        foot[0].lit=p.value(Enabled)>.5f;foot[0].light=p.sos&&p.reverse?amber:green;
        foot[1].lit=p.saveArmed?(Time::getMillisecondCounter()/250)%2:(p.sos?p.pause.load():p.loaded>=0);
        auto ms=p.timeOverrideMs()>0?p.timeOverrideMs():normalTimeSeconds(uint8_t(p.value(volante::Time)))*1000*(p.value(Speed)==0?2.:p.value(Speed)==2?.5:1.);
        foot[2].lit=p.sos?p.sosState!=0:std::fmod(Time::getMillisecondCounterHiRes(),jmax(60.,ms))<jlimit(35.,95.,ms*.16);
        foot[2].light=p.sos?amber:Colour(0xffec7467);
        for(auto& b:foot)b.repaint();type.repaint();speed.repaint();
        if(view==1)settings.sync();if(view==2)presets.sync();
        String next=p.loaded<0?"Manual":p.programName(p.loaded)+(p.programEdited()?" *":"");
        if(p.sos)next=p.sosState==1?"SOS  /  recording":p.sosState==2?"SOS  /  playback":"SOS  /  ready";
        if(p.saveArmed)next="Select a favorite slot";
        for(size_t i=0;i<knobs.size();++i){auto v=valueText(p,knobs[i]);String desc=String(controls[knobs[i]].name)+"   "+v;dials[i].setTooltip(desc);
            if(dials[i].isMouseOverOrDragging()||dials[i].hasKeyboardFocus(false))next=desc;}
        readout=next;repaint(0,caseHeight,faceWidth,47);
    }
    Processor& p;Style style;Image finish;TooltipWindow tooltip{this,600};
    std::array<Slider,9>dials;std::array<std::unique_ptr<SliderLink>,9>links;
    Selector type,speed;std::array<HeadButton,8>head;std::array<FootButton,3>foot;
    TextButton edit{"Live edit"},library{"Presets"};PresetDrawer presets;SettingsDrawer settings;int view=0;String readout;
};
class Editor final:public AudioProcessorEditor,private Timer {
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),processor(p),surface(p),
        topBarHeight(p.usesHostAudio()?roundToInt(47*panelScale):0) {
        addAndMakeVisible(surface);
        surface.setTransform(AffineTransform::scale(panelScale).translated(0,float(topBarHeight)));
        surface.widthChanged=[this](int w){setSize(roundToInt(w*panelScale),topBarHeight+roundToInt(faceHeight*panelScale));};
        surface.widthChanged(surface.getWidth());
        if(topBarHeight)startTimerHz(20);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff23221e));
        if(topBarHeight) {
            Graphics::ScopedSaveState save(g);
            g.addTransform(AffineTransform::scale(panelScale));
            drawMeters(g,processor,0);
        }
    }
private:
    void timerCallback() override {repaint(0,0,getWidth(),topBarHeight);}
    Processor& processor;
    PanelSurface surface;
    const int topBarHeight;
};

}
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
