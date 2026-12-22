#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
const juce::Colour graphite { 0xff1b1d1f }, panel { 0xff26292c }, edge { 0xff3a3e42 }, aluminium { 0xffb9bdc0 }, text { 0xffd6d9db },
                   dim { 0xff8d9397 }, amber { 0xffffb000 }, display { 0xff17120a }, extension { 0xff7fb4c4 };
}
// Graphite and brushed aluminium with amber read-outs. Everything is drawn as vectors,
// so it stays sharp at any size and pixel density.
class AtriumLook final : public juce::LookAndFeel_V4
{
public:
    AtriumLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    static void brushed (juce::Graphics&, juce::Rectangle<int>, juce::Colour base);
    static juce::Font font (float height, bool bold = false);
    static juce::Font mono (float height);
};
