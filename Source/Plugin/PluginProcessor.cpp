#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace a90;

AtriumProcessor::AtriumProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      library (userFolder())
{
    juce::StringArray names;
    for (const auto& a : algorithmTable()) names.add (a.name);
    addParameter (algorithm = new juce::AudioParameterChoice (juce::ParameterID { "algorithm", 1 }, "Algorithm", names, 0));
    addParameter (bypass = new juce::AudioParameterBool (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    addParameter (mixLock = new juce::AudioParameterBool (juce::ParameterID { "mixlock", 1 }, "Mix Lock", false));
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& p = paramTable()[(size_t) i];
        const float lo = (float) p.min;
        auto attributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([i] (float v, int) { return juce::String (paramText (i, v)); });
        auto* q = new juce::AudioParameterFloat (juce::ParameterID { juce::String (p.id), 1 }, juce::String (p.name), juce::NormalisableRange<float> (lo, (float) p.max, p.stepped && i != pTempo ? 1.0f : 0.0f), (float) p.def, attributes);
        addParameter (q); params[(size_t) i] = q;
    }
    loadPreset (0);
    startTimerHz (30);
}
AtriumProcessor::~AtriumProcessor() { stopTimer(); }

std::string AtriumProcessor::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
       #if JUCE_MAC
        .getChildFile ("Application Support")
       #endif
        .getChildFile ("Atrium 90").getChildFile ("Presets").getFullPathName().toStdString();
}

bool AtriumProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void AtriumProcessor::prepareToPlay (double sr, int block)
{
    rate = sr; position = 0;
    dryCopy.setSize (2, juce::jmax (1, block));
    engine.prepare (sr);
    pushParameters (true);
    engine.reset();
    active.reset (sr, 0.02); active.setCurrentAndTargetValue (bypass->get() ? 0.0f : 1.0f);
    setLatencySamples (engine.latencySamples());
}
void AtriumProcessor::reset() { engine.reset(); }

void AtriumProcessor::pushParameters (bool force) noexcept
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const float v = params[(size_t) i]->getValue();
        if (force || v != pushed[(size_t) i]) { pushed[(size_t) i] = v; engine.setParam (i, params[(size_t) i]->convertFrom0to1 (v)); }
    }
}

template <typename T>
void AtriumProcessor::render (juce::AudioBuffer<T>& buffer, juce::MidiBuffer& messages)
{
    const juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;
    pushParameters (false);
    engine.setMixLock (mixLock->get());

    double bpm = 0;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
            if (const auto b = pos->getBpm()) bpm = *b;
    const double clock = midi.clockTempo();
    engine.setHostTempo (clock > 0 ? clock : bpm);

    if (getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    active.setTargetValue (bypass->get() ? 0.0f : 1.0f);

    // MIDI is applied at its exact position; the block is also split to fit dryCopy.
    auto it = messages.cbegin(); const auto end = messages.cend();
    for (int start = 0; start < n;)
    {
        while (it != end && (*it).samplePosition <= start) { const auto m = *it; midi.handle (m.data, m.numBytes, position + m.samplePosition, rate); ++it; }
        int len = juce::jmin (n - start, dryCopy.getNumSamples());
        if (it != end) len = juce::jmin (len, juce::jmax (1, (*it).samplePosition - start));
        double *a = dryCopy.getWritePointer (0), *b = dryCopy.getWritePointer (1);
        T *l = buffer.getWritePointer (0, start), *r = buffer.getWritePointer (1, start);
        for (int i = 0; i < len; ++i) { a[i] = l[i]; b[i] = r[i]; }
        engine.process (l, r, l, r, len);
        if (active.isSmoothing() || active.getTargetValue() < 1.0f)
            for (int i = 0; i < len; ++i) { const double g = active.getNextValue(); l[i] = (T) (g * l[i] + (1 - g) * a[i]); r[i] = (T) (g * r[i] + (1 - g) * b[i]); }
        start += len;
    }
    for (; it != end; ++it) { const auto m = *it; midi.handle (m.data, m.numBytes, position + m.samplePosition, rate); }
    position += n;
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}
void AtriumProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)  { render (b, m); }
void AtriumProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { render (b, m); }

// ---------------------------------------------------------------------------------------------
void AtriumProcessor::applyProgram (const Preset& p, bool keepMix)
{
    Preset q = p;
    if (keepMix) q.sound.raw[pMix] = raw (pMix);
    { const juce::ScopedLock sl (programLock); program = q; activeAlgorithm = q.sound.algorithm; }
    engine.setSound (q.sound);
    algorithm->setValueNotifyingHost (algorithm->convertTo0to1 ((float) q.sound.algorithm));
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i]->setValueNotifyingHost (params[(size_t) i]->convertTo0to1 ((float) q.sound.raw[i]));
    ++changeCount;
}
void AtriumProcessor::loadPreset (int i)
{
    if (i < 0 || i >= (int) library.all().size()) return;
    presetIndex = i;
    applyProgram (library.all()[(size_t) i], mixLock->get());
}
Preset AtriumProcessor::snapshot() const
{
    const juce::ScopedLock sl (programLock); Preset p = program;
    p.sound.algorithm = algorithm->getIndex();
    for (int i = 0; i < kNumParams; ++i) p.sound.raw[i] = raw (i);
    return p;
}
void AtriumProcessor::editProgram (const std::function<void (Preset&)>& f)
{
    Preset p = snapshot(); f (p);
    { const juce::ScopedLock sl (programLock); program = p; }
    engine.setSound (p.sound); ++changeCount;
}
void AtriumProcessor::timerCallback()
{
    if (const int pc = midi.takeProgramChange(); pc >= 0) loadPreset ((pc >> 7) * 50 + (pc & 127));
    for (int p = midi.takeMovedParam(); p >= 0; p = midi.takeMovedParam())
        params[(size_t) p]->setValueNotifyingHost (params[(size_t) p]->convertTo0to1 ((float) engine.getParam (p)));
    if (algorithm->getIndex() != activeAlgorithm)        // changed by the user or by automation
    {
        Preset p = snapshot(); activeAlgorithm = p.sound.algorithm;
        int n = 0;                                       // drop patches to parameters that no longer exist
        for (int i = 0; i < p.sound.numPatches; ++i) if (algorithmHasParam (p.sound.algorithm, p.sound.patch[i].dst)) p.sound.patch[n++] = p.sound.patch[i];
        p.sound.numPatches = n;
        { const juce::ScopedLock sl (programLock); program = p; }
        engine.setSound (p.sound); ++changeCount;
    }
}

// The state is the readable preset format plus a few plug-in level lines.
void AtriumProcessor::getStateInformation (juce::MemoryBlock& out)
{
    std::string t = serialise (snapshot());
    for (int cc = 0; cc < 128; ++cc) if (const int p = midi.mapped (cc); p >= 0) t += "cc." + std::to_string (cc) + "=" + paramTable()[(size_t) p].id + "\n";
    t += std::string ("state.mixlock=") + juce::String (static_cast<juce::AudioProcessorParameter*> (mixLock)->getValue()).toStdString() + "\nstate.bypass=" + juce::String (static_cast<juce::AudioProcessorParameter*> (bypass)->getValue()).toStdString() + "\n";
    if (presetIndex >= 0 && presetIndex < (int) library.all().size()) t += "state.preset=" + library.all()[(size_t) presetIndex].uid() + "\n";
    out.replaceAll (t.data(), t.size());
}
void AtriumProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0) return;
    const std::string t (static_cast<const char*> (data), (size_t) size);
    Preset p; if (! parsePreset (t, p)) return;
    for (int cc = 0; cc < 128; ++cc) midi.mapController (cc, -1);
    presetIndex = -1;
    for (const auto& line : juce::StringArray::fromLines (juce::String::fromUTF8 (t.data(), (int) t.size())))
    {
        const auto k = line.upToFirstOccurrenceOf ("=", false, false), v = line.fromFirstOccurrenceOf ("=", false, false);
        if (k.startsWith ("cc.")) midi.mapController (k.substring (3).getIntValue(), findParam (v.toStdString()));
        else if (k == "state.mixlock") mixLock->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v.getFloatValue()));
        else if (k == "state.bypass") bypass->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v.getFloatValue()));
        else if (k == "state.preset") presetIndex = library.find (v.toStdString());
    }
    engine.setMixLock (false);
    applyProgram (p, false);
}
juce::AudioProcessorEditor* AtriumProcessor::createEditor() { return new AtriumEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AtriumProcessor(); }
