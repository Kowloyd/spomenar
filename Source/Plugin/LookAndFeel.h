#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
const juce::Colour cream { 0xfff1e9d8 }, panel { 0xfffaf5ea }, edge { 0xffcdbfa5 }, heading { 0xff6b5138 }, text { 0xff33291f }, dim { 0xff7d6d59 },
                   accent { 0xff9a4a12 }, knobTop { 0xff5c4636 }, knobBottom { 0xff2a1f17 }, extension { 0xff1f6f78 },
                   lcd { 0xff17120a }, amber { 0xffffb000 };       // the display stays dark with amber characters
constexpr int frame = 34;                                          // width of the wooden frame at 100 %
}
// Cream-white faceplate in a walnut frame. The controls are vectors and the wood is computed for
// the actual pixel size, so everything stays sharp at any scale.
class AtriumLook final : public juce::LookAndFeel_V4
{
public:
    AtriumLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    static void brushed (juce::Graphics&, juce::Rectangle<int>, juce::Colour base);
    static juce::Image woodFrame (int width, int height, int thickness);    // transparent in the middle
    static juce::Font font (float height, bool bold = false);
    static juce::Font mono (float height);
};
