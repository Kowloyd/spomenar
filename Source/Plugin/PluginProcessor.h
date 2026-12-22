#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Core/MidiHandler.h"
#include "../Core/Preset.h"
#include "../DSP/Engine.h"

class AtriumProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AtriumProcessor();
    ~AtriumProcessor() override;

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Atrium 90"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- message-thread interface for the editor ---
    void loadPreset (int index);
    a90::Preset snapshot() const;                 // current program including live edits
    void editProgram (const std::function<void (a90::Preset&)>&);   // names, patches, tempo ratios
    juce::RangedAudioParameter* param (int id) const { return params[(size_t) id]; }
    double raw (int id) const { return params[(size_t) id]->convertFrom0to1 (params[(size_t) id]->getValue()); }
    int currentPreset() const { return presetIndex; }
    int revision() const { return changeCount; }  // increases whenever the editor has to rebuild

    a90::Engine engine;
    a90::MidiHandler midi { engine };
    a90::PresetManager library;
    juce::AudioParameterChoice* algorithm = nullptr;
    juce::AudioParameterBool *bypass = nullptr, *mixLock = nullptr;

private:
    void timerCallback() override;
    void applyProgram (const a90::Preset&, bool keepMix);
    void pushParameters (bool force) noexcept;
    template <typename T> void render (juce::AudioBuffer<T>&, juce::MidiBuffer&);
    static std::string userFolder();

    std::array<juce::RangedAudioParameter*, a90::kNumParams> params {};
    std::array<float, a90::kNumParams> pushed {};
    mutable juce::CriticalSection programLock;    // never taken on the audio thread
    a90::Preset program; int presetIndex = -1, changeCount = 0, activeAlgorithm = 0;
    juce::SmoothedValue<float> active { 1.0f }; double position = 0, rate = 48000;
    juce::AudioBuffer<double> dryCopy;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtriumProcessor)
};
