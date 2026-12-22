#pragma once
#include "LookAndFeel.h"
#include "PluginProcessor.h"

class Knob;

// The editor talks to the processor only; it never touches DSP objects directly except for
// reading the lock-free meters.
class AtriumEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AtriumEditor (AtriumProcessor&);
    ~AtriumEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void touched (int param);                    // shows a parameter in the display
private:
    enum Tab { tReverb, tEcho, tStereo, tModulation, tPatches, tExtended, kNumTabs };
    class Body; class Display; class Browser; class PatchPanel;
    void timerCallback() override;
    AtriumLook look; juce::Image wood; juce::TooltipWindow tips { this, 700 };
    std::unique_ptr<Body> body;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtriumEditor)
};
