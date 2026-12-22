#pragma once
#include "Tank.h"

namespace a90
{
// Per-instrument tuning of the feedback delay network.
struct FdnTuning
{
    double minRatio, maxRatio;     // shortest / longest line, as a fraction of size / speed of sound
    double apRatio, apGain;        // inline allpass length (fraction of its line) and coefficient
    double modMs;                  // peak modulation excursion
    double maxCents;               // cap on pitch deviation caused by the modulation
    bool randomWalk;               // random walk (Random Hall) or free-running sines
    int modEvery;                  // modulate every n-th line
    enum class Kind { Hall, Plate, Ambience, Room } kind;   // which controls drive modulation and contour
    double contourMinMs, contourSizeMs;  // contour span = min + spread * sizeMs * size / kRefSize
    double early;                  // level of the contour that goes straight to the output
    double gain;                   // calibrated output gain
    uint32_t seed;
};
const FdnTuning& tuningRandomHall();
const FdnTuning& tuningPlate();
const FdnTuning& tuningAmbience();
const FdnTuning& tuningRoom();
const FdnTuning& tuningRoom2();

// N-line feedback delay network with an orthonormal Hadamard matrix. Every line carries its
// own inline allpass and frequency-dependent loss.
template <int N>
class FdnTank final : public Tank
{
public:
    explicit FdnTank (const FdnTuning& t) : tune (t) {}
    void attach (Arena&, double fs) override;
    void update (const TankParams&) override;
    void process (const double*, const double*, double*, double*, int) override;
private:
    const FdnTuning& tune;
    TankParams p;
    double fs = 48000, coef = 0.01;
    Contour contour;
    DelayLine line[N]; GlideTime time[N]; Allpass ap[N]; DecayFilter decay[N];
    double ratio[N] {}, phase[N] {}, rate[N] {}, walkA[N] {}, walkB[N] {}, z[N] {};
    double sinL[N] {}, sinR[N] {}, soutL[N] {}, soutR[N] {};
    double earlyLevel = 0, depth = 0, baseHz = 0, freeze = 0, norm = 1; Ramp late, early;
    Rng rng { 1 };
};
extern template class FdnTank<8>;
extern template class FdnTank<16>;
} // namespace a90
