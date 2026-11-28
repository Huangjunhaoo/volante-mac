#pragma once
#include <juce_graphics/juce_graphics.h>

namespace volanteBrand {
inline const juce::Colour caseColour{0xffddc952};
inline const juce::Colour printColour{0xff28271f};

inline void drawWordmark(juce::Graphics& g, juce::Rectangle<float> bounds, float stroke) {
    static const juce::Path lettering=[] {
        juce::Font font(juce::FontOptions("Helvetica Neue",32.f,juce::Font::bold|juce::Font::italic));
        font.setExtraKerningFactor(.09f);
        juce::GlyphArrangement letters;
        letters.addLineOfText(font,"VOLANTE",0,0);
        juce::Path path;
        letters.createPath(path);
        return path;
    }();
    auto word=lettering;
    word.applyTransform(word.getTransformToScaleToFit(bounds,true));
    g.setColour(printColour);
    g.strokePath(word,juce::PathStrokeType(stroke,juce::PathStrokeType::curved));
}
}
