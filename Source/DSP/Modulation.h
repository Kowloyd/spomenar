#pragma once
#include "../Core/Program.h"
#include <atomic>

namespace a90
{
// Values that arrive from MIDI or the host, 0..1.
struct ExternalSources { std::atomic<float> v[(int) Src::Count] {}; };

// Control-rate modulation section, following the Modulation row of the User Guide (3-15 to 3-19):
// 2 LFOs, 3 envelope followers, AR envelope, 2 time switches, latch, delay and sample & hold.
// Every source is 0..1 here (0..127 on the hardware).
class ModulationEngine
{
public:
    void prepare (double tickRate) noexcept;
    void reset() noexcept;
    // `eff` holds the effective raw parameters of the previous tick, `stored` the unpatched ones;
    // peaks are linear input levels.
    void tick (const double* eff, const double* stored, const float* beats, double bpm, double peakL, double peakR, const ExternalSources&) noexcept;
    double value (Src s) const noexcept { return val[(int) s]; }
private:
    double rate (const double* eff, const double* stored, const float* beats, int p, double bpm) const noexcept;
    double source (const double* eff, int p) const noexcept { return val[std::clamp ((int) (eff[p] + 0.5), 0, (int) Src::Count - 1)]; }
    void arEnvelope (const double* eff) noexcept;
    void switches (const double* eff, const double* stored, const float* beats, double bpm) noexcept;
    void latchAndHold (const double* eff) noexcept;

    static constexpr int kDelay = 16384;
    enum class Stage { Idle, Attack, Hold, Release };
    enum class Latch { Waiting, Follow, HeldHigh, HeldHighBack, HeldLow, HeldLowBack, Leaving };
    double tr = 3000, val[(int) Src::Count] {}, phase[2] {}, rnd[2] { 0.5, 0.5 }, follow[3] {}, fast[3] {}, ar = 0, latchOut = 0, held = 0, swPh[2] {};
    Stage stage = Stage::Idle; Latch latch = Latch::Waiting; bool arOver = false, trigOver = false, swOn[2] {}, useSecond = false;
    float hist[kDelay] {}; int hw = 0; Rng rng { 77 };
};
} // namespace a90
