#pragma once
#include "Dynamics.h"
#include "Machine.h"
#include "Modulation.h"
#include <atomic>
#include <memory>
#include <mutex>

namespace a90
{
// Complete effect: routing, two machines, modulation, dry delay, dynamics, width and mix.
//
// Threads: prepare() and reset() must not run at the same time as process(). setSound(),
// setParam() and the meters are safe at any time. process() never allocates, locks or does I/O.
class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void reset();

    void setSound (const Sound&);                       // preset or algorithm change, click-free
    void setParam (int param, double raw) noexcept;     // 0..max as in the parameter table
    double getParam (int param) const noexcept { return target[(size_t) param].load (std::memory_order_relaxed); }
    double effective (int param) const noexcept { return shown[(size_t) param].load (std::memory_order_relaxed); }
    void setMixLock (bool b) noexcept { mixLock.store (b); }
    void setHostTempo (double bpm) noexcept { hostBpm.store (bpm); }   // 0 = use the Tempo parameter
    ExternalSources& external() noexcept { return ext; }

    void process (const double* inL, const double* inR, double* outL, double* outR, int numSamples);
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

    int algorithm() const noexcept { return algoShown.load(); }
    int latencySamples() const noexcept { return 0; }
    double tailSeconds() const noexcept { return tail.load(); }
    size_t memoryBytes() const noexcept { return memory.size() * sizeof (double); }
    struct Meters { std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 }; } meters;
    double modValue (Src s) const noexcept { return modShown[(size_t) s].load (std::memory_order_relaxed); }

private:
    enum class Stage { Run, FadeOut, Clear, FadeIn };
    void tick();
    void activate (const Sound&);
    void segment (const double*, const double*, double*, double*, int);
    static void layout (int algorithm, Machine&, Machine&, Arena&, double fs);

    static constexpr int kMaxCtl = 128;
    double fs = 0; int ctl = 16, untilTick = 0;
    std::vector<double> memory; size_t usedMemory = 0, clearPos = 0;
    Machine ma, mb; ModulationEngine mod; ExternalSources ext;
    Dynamics dyn; SpatialEq spatial; DelayLine dry[2]; GlideTime dryT[2]; bool concert = false, ambience = false;

    Sound cur; double smooth[kNumParams] {}, eff[kNumParams] {}, last[kNumParams] {}; double lastBpm = 0; bool force = true;
    std::array<std::atomic<double>, kNumParams> target, shown; std::array<std::atomic<float>, (size_t) Src::Count> modShown;

    // Triple buffer from the message thread to the audio thread.
    Sound box[3]; std::atomic<int> boxMid { 1 }; int boxWrite = 0, boxRead = 2; std::mutex writerLock;

    Stage stage = Stage::Run; double fade = 1; Ramp fadeR, dryG, wetG, inLvl, dlyDry, dlyWet, pmDry, pmWet, outA, outB, route[2][2][2], wOutM, wOutS, wInM, wInS, duckG;
    double peakL = 0, peakR = 0, smoothCoef = 0.1;
    std::atomic<double> hostBpm { 0 }, tail { 2 }; std::atomic<bool> mixLock { false }; std::atomic<int> algoShown { 0 };
};
} // namespace a90
