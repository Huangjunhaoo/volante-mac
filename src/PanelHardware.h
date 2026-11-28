#pragma once
#include "Processor.h"
#include "Brand.h"

namespace panelUI {
using namespace juce;
const Colour cream(0xfff1eed7), quiet(0xffc9c5b2), ink(volanteBrand::printColour), charcoal(0xff2c2b26),
    olive(volanteBrand::caseColour), gold(0xffe5c86b), green(0xff18d77e), amber(0xfff2bb55);
inline void drawLegend(Graphics& g,const String& str,Rectangle<float> r,float size,Colour colour,
                 Justification align=Justification::centred,bool bold=false,float tracking=0) {
    Font font(FontOptions("Helvetica Neue",size,bold?Font::bold:Font::plain));
    font.setExtraKerningFactor(tracking);g.setFont(font);g.setColour(colour);g.drawText(str,r,align,true);
}
inline void gradient(Graphics& g,Rectangle<float> r,Colour a,Colour b) {
    g.setGradientFill(ColourGradient(a,r.getTopLeft(),b,r.getBottomRight(),false));
}
inline void disc(Graphics& g,float x,float y,float r,Colour a,Colour b) {
    Rectangle<float> box(x-r,y-r,2*r,2*r);gradient(g,box,a,b);g.fillEllipse(box);
}
inline void lamp(Graphics& g,float x,float y,float r,Colour c,bool on) {
    if(on){g.setGradientFill(ColourGradient(c.withAlpha(.37f),x,y,Colours::transparentBlack,x+r*1.9f,y,true));g.fillEllipse(x-r*2,y-r*2,r*4,r*4);}
    disc(g,x,y,r+1.3f,Colour(0xff070806),Colour(0xff727266));
    disc(g,x,y,r,on?c.brighter(.65f):Colour(0xff777969),on?c.darker(.25f):Colour(0xff383932));
    g.setColour(Colours::white.withAlpha(on?.62f:.21f));g.fillEllipse(x-r*.49f,y-r*.62f,r*.62f,r*.32f);
}
inline Image makeCap() {
    constexpr int size=148;
    Image image(Image::ARGB,size,size,true);Image::BitmapData pixels(image,Image::BitmapData::writeOnly);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x) {
        const float dx=(x+.5f-size*.5f)/(size*.5f),dy=(y+.5f-size*.5f)/(size*.5f);
        const float r=std::sqrt(dx*dx+dy*dy);
        if(r>=1.f)continue;
        const float a=std::atan2(dy,dx);
        const float spun=.55f+.21f*std::cos(2*a+1.25f)+.12f*std::cos(5*a-1.8f);
        const int v=jlimit(0,255,roundToInt(145+103*spun+3*std::sin(r*460)-14*r));
        pixels.setPixelColour(x,y,Colour::fromRGBA(uint8(v),uint8(v),uint8(v-3),uint8(jlimit(0.f,1.f,(1-r)*size*.5f)*255)));
    }
    return image;
}
inline const Image& cap() {static const auto img=makeCap();return img;}
class Style final:public LookAndFeel_V4 {
public:
    Style() {
        setColour(TextButton::buttonColourId,Colour(0xff3c3930));setColour(TextButton::buttonOnColourId,Colour(0xff655c46));
        for(auto id:{TextButton::textColourOffId,TextButton::textColourOnId})setColour(id,cream);
        setColour(Label::textColourId,cream);setColour(ComboBox::textColourId,cream);
        setColour(ComboBox::backgroundColourId,charcoal);setColour(ComboBox::outlineColourId,Colour(0xff726b57));
        setColour(TextEditor::backgroundColourId,Colour(0xff272620));setColour(TextEditor::textColourId,cream);
        setColour(TextEditor::outlineColourId,Colour(0xff726b57));setColour(TextEditor::focusedOutlineColourId,olive);
        setColour(PopupMenu::backgroundColourId,charcoal);setColour(PopupMenu::textColourId,cream);
        setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff655c46));
        setColour(ToggleButton::textColourId,cream);setColour(ToggleButton::tickColourId,gold);
        setColour(Slider::trackColourId,olive);setColour(Slider::thumbColourId,cream);
        setColour(Slider::textBoxTextColourId,cream);setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
        setColour(Slider::backgroundColourId,Colour(0xff4e493d));
    }
    void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float minPos,float maxPos,
                          Slider::SliderStyle type,Slider& slider) override {
        if(type==Slider::LinearHorizontal && slider.getMinimum()<0 && slider.getMaximum()>0) {
            const float zero=x+w*float(slider.valueToProportionOfLength(0));
            const float cy=y+h*.5f;
            g.setColour(cream.withAlpha(slider.isEnabled()?.7f:.3f));
            g.fillRect(zero-.65f,cy-9.f,1.3f,18.f);
        }
        LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,minPos,maxPos,type,slider);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider&) override {
        const float r=jmin(w,h)*.457f,cx=x+w*.5f,cy=y+h*.5f;
        g.setColour(Colours::black.withAlpha(.43f));g.fillEllipse(cx-r+1,cy-r+3,2*r,2*r);
        disc(g,cx,cy,r,Colour(0xff6f7068),Colour(0xff060705));
        disc(g,cx,cy,r*.95f,Colour(0xff41423f),Colour(0xff10110f));
        Path grip;
        for(int j=0;j<=160;++j){
            const float a=j*MathConstants<float>::twoPi/160.f;
            const float rad=r*(.85f+.065f*std::cos(8.f*a+.35f));
            const float px=cx+rad*std::sin(a),py=cy-rad*std::cos(a);
            if(j==0)grip.startNewSubPath(px,py);else grip.lineTo(px,py);
        }
        grip.closeSubPath();
        gradient(g,{cx-r,cy-r,2*r,2*r},Colour(0xff55545a),Colour(0xff08090a));g.fillPath(grip);
        g.setColour(Colour(0xff121215));g.strokePath(grip,PathStrokeType(1.4f));
        const auto angle=start+(end-start)*pos;
        Path mark;mark.addRoundedRectangle(-r*.064f,-r*.97f,r*.128f,r*.57f,1);
        g.setColour(cream);g.fillPath(mark,AffineTransform::rotation(angle).translated(cx,cy));
        disc(g,cx,cy,r*.575f,Colour(0xff161815),Colour(0xff979991));
        g.drawImage(cap(),Rectangle<float>(cx-r*.545f,cy-r*.545f,r*1.09f,r*1.09f));
    }
};
inline void setParam(Processor& p,volante::Param id,float value) {
    auto* q=p.state.getParameter(volante::controls[id].id);q->beginChangeGesture();
    q->setValueNotifyingHost(q->convertTo0to1(value));q->endChangeGesture();
}
class PressButton:public TextButton,private Timer {
public:
    std::function<void()> longPress;
    void mouseDown(const MouseEvent& e) override {held=false;TextButton::mouseDown(e);if(longPress)startTimer(650);}
    void mouseExit(const MouseEvent& e) override {stopTimer();TextButton::mouseExit(e);}
    void mouseUp(const MouseEvent& e) override {stopTimer();TextButton::mouseUp(e);held=false;}
    bool wasHeld()const{return held;}
private:
    bool held=false;
    void timerCallback() override {stopTimer();if(isDown() && longPress){held=true;longPress();}}
};
struct HeadButton final:PressButton {
    int state=0;
    void paintButton(Graphics& g,bool,bool) override {
        auto c=getLocalBounds().toFloat().getCentre();
        lamp(g,c.x,c.y,9.f,state==1?amber:green,state!=0);
    }
};
struct FootButton final:PressButton {
    bool lit=false;Colour light=green;
    void paintButton(Graphics& g,bool,bool down) override {
        const float cx=getWidth()*.5f,cy=81.f+(down?1.5f:0);
        drawLegend(g,getButtonText(),{0,0,float(getWidth()),22},16,ink,Justification::centred,true,.13f);
        lamp(g,cx,26,5.2f,light,lit);
        g.setColour(Colour(0x450c1009));g.fillEllipse(cx-32,cy-27,68,65);
        Path nut;nut.addPolygon({cx,cy},6,33.8f,.26f);
        gradient(g,{cx-31,cy-34,62,68},Colour(0xfffbf5de),Colour(0xff67685d));g.fillPath(nut);
        g.setColour(Colour(0xff67685b));g.strokePath(nut,PathStrokeType(1.4f));
        disc(g,cx,cy,29.5f,Colour(0xff555750),Colour(0xfff2eed6));
        disc(g,cx,cy-1,27.8f,Colour(0xfff8f4df),Colour(0xff686a60));
        disc(g,cx,cy-2,24.4f,Colour(0xff6d6d61),Colour(0xfff9f8e4));
        disc(g,cx,cy-2,21.8f,Colour(0xfff1efdc),Colour(0xff555953));
        disc(g,cx,cy-2.8f,19.8f,Colour(0xffd7d6ce),Colour(0xff797b79));
    }
};
class Selector final:public Component {
public:
    void init(Processor& p,volante::Param id,std::array<int,3> map,StringArray choices,bool leverOnLeft) {
        state=&p;param=id;values=map;left=leverOnLeft;
        parameter=p.state.getParameter(volante::controls[id].id);
        for(int i=0;i<3;++i){
            auto& b=items[i];
            b.setButtonText(choices[i]);b.setTitle(String(volante::controls[id].name)+" "+choices[i]);
            bindHit(b,[this,i]{choose(i);});
        }
        lever.setTitle(volante::controls[id].name);
        bindHit(lever,[this]{choose((currentIndex()+1)%3);});
    }
    ~Selector() override {endDrag();}
    void resized() override {
        const int x=left?30:0;lever.setBounds(left?0:getWidth()-29,6,29,45);
        for(int i=0;i<3;++i)items[i].setBounds(x,4+i*15,getWidth()-29,16);
    }
    void paint(Graphics& g) override {
        const int selected=roundToInt(state->value(param));
        const float cx=left?14.f:getWidth()-14.f,cy=27.f;
        Path nut;nut.addPolygon({cx,cy},6,12.2f);
        gradient(g,{cx-12,cy-12,24,24},cream,Colour(0xff656960));g.fillPath(nut);
        disc(g,cx,cy,8.1f,Colour(0xff22251f),Colour(0xff686c61));
        const float position=dragging?leverPosition:float(currentIndex());
        const float tip=cy+(position-1.f)*10.f;
        g.setColour(Colour(0xff383b35));g.drawLine(cx,cy+2,cx,tip+2,7);
        g.setColour(Colour(0xffc1c5b8));g.drawLine(cx,cy,cx,tip,5.7f);
        disc(g,cx,tip,4.8f,Colours::white,Colour(0xff73796e));
        for(int i=0;i<3;++i) {
            auto& b=items[i];drawLegend(g,b.getButtonText(),b.getBounds().toFloat(),12.6f,values[i]==selected?cream:quiet,left?Justification::centredLeft:Justification::centredRight,values[i]==selected);
        }
    }
private:
    struct Hit final:TextButton {
        Selector* owner=nullptr;
        void paintButton(Graphics&,bool,bool) override {}
        void mouseDown(const MouseEvent& e) override {
            if(e.mods.isLeftButtonDown())owner->startDrag();
            TextButton::mouseDown(e);
        }
        void mouseDrag(const MouseEvent& e) override {
            if(e.mods.isLeftButtonDown())owner->moveDrag(e.getDistanceFromDragStartY());
            TextButton::mouseDrag(e);
        }
        void mouseUp(const MouseEvent& e) override {
            // JUCE dispatches a normal click synchronously on release. Keep the
            // drag flag until that dispatch finishes to avoid a second step.
            owner->moveDrag(e.getDistanceFromDragStartY());
            TextButton::mouseUp(e);
            owner->endDrag();
        }
    };
    void bindHit(Hit& hit,std::function<void()> click) {
        hit.owner=this;hit.setMouseCursor(MouseCursor::UpDownResizeCursor);
        hit.setTooltip("Drag up or down, or click to select.");
        hit.onClick=[this,click=std::move(click)]{if(!dragging)click();};
        addAndMakeVisible(hit);
    }
    int currentIndex() const {
        const int value=roundToInt(state->value(param));
        return value==values[0]?0:value==values[1]?1:2;
    }
    void choose(int i) {setParam(*state,param,float(values[i]));repaint();}
    void startDrag() {
        endDrag();
        leverPosition=float(currentIndex());
        lastDragDistance=0;
        pressed=true;
    }
    void moveDrag(int dy) {
        if(!pressed || (!dragging && std::abs(dy)<4))return;
        if(!dragging){parameter->beginChangeGesture();dragging=true;}
        // Clamp at the physical stops, so reversing the mouse takes effect
        // immediately even after it has travelled past the end of the lever.
        leverPosition=jlimit(0.f,2.f,leverPosition+float(dy-lastDragDistance)/15.f);
        lastDragDistance=dy;
        const int current=currentIndex();
        if(std::abs(leverPosition-float(current))>=.57f){
            const int next=roundToInt(leverPosition);
            parameter->setValueNotifyingHost(parameter->convertTo0to1(float(values[next])));
        }
        repaint();
    }
    void endDrag() {
        if(dragging)parameter->endChangeGesture();
        dragging=false;pressed=false;repaint();
    }
    std::array<Hit,3> items;Hit lever;
    Processor* state=nullptr;RangedAudioParameter* parameter=nullptr;
    volante::Param param=volante::Medium;std::array<int,3>values{};
    bool left=false,pressed=false,dragging=false;int lastDragDistance=0;float leverPosition=0;
};
}
