#pragma once
#include "Parameters.h"

namespace a90
{
enum class Src : uint8_t
{
    None, Lfo1, Lfo2, EnvL, EnvR, EnvLR, ArEnv, Latch, Sw1, Sw2, Delay, SampleHold,
    Sine1, Cosine1, Square1, Saw1, Pulse1, Triangle1, Random1, Sine2, Cosine2, Square2, Saw2, Pulse2, Triangle2, Random2,
    Sw12, MonoLvl, LeftLvl, RightLvl, On,
    Adjust, Custom1, Custom2, Custom3, Custom4, FootPedal, Foot1, Foot2, ModWheel, PitchBend, Velocity,
    Note, Aftertouch, CcA, CcB, CcC, CcD, Tempo, Count
};
static_assert ((int) Src::Count == kNumSources);
const char* srcName (Src);
Src srcFromName (std::string_view);

// One patch cord. Three break points allow curves such as the Blend cross-fade.
// The destination moves by curve(src) - curve(ref): with src == ref the stored value is untouched,
// so the parameter itself stays editable and automatable while a patch is active.
struct Patch
{
    Src src = Src::None; int dst = -1;
    double lo = 0, mid = 0, hi = 0, ref = 0;    // raw units of dst at src = 0, 0.5, 1
    double curve (double x) const noexcept { return x < 0.5 ? lerp (lo, mid, 2 * x) : lerp (mid, hi, 2 * x - 1); }
    double offset (double x) const noexcept { return curve (x) - curve (ref); }
};
constexpr int kMaxPatches = 16;                  // documented hardware: 10 + ADJUST + 4 custom controls

// Fixed-size and trivially copyable: can be handed to the audio thread without allocating.
struct Sound
{
    int algorithm = 0;
    double raw[kNumParams] {};
    float beats[kNumParams] {};                   // tempo ratio for time parameters, 0 = absolute
    Patch patch[kMaxPatches];
    int numPatches = 0;
    void setDefaults() noexcept { for (int i = 0; i < kNumParams; ++i) { raw[i] = paramTable()[(size_t) i].def; beats[i] = 0; } numPatches = 0; }
    void add (const Patch& p) noexcept { if (numPatches < kMaxPatches) patch[numPatches++] = p; }
};
} // namespace a90
