#pragma once
#include "Tank.h"

namespace a90
{
// Non-recirculating reverb: a dense tapped delay whose envelope is drawn by Low Slope and Mid
// Slope and which simply ends after Duration. Nothing feeds back, so it cannot ring on.
class InverseTank final : public Tank
{
public:
    explicit InverseTank (uint32_t seed = 555) : seedValue (seed) {}
    void attach (Arena&, double fs) override;
    void update (const TankParams&) override;
    void process (const double*, const double*, double*, double*, int) override;
private:
    static constexpr int kGroups = 4, kPer = 18, kTaps = kGroups * kPer;
    uint32_t seedValue; double fs = 48000;
    Allpass ap[2][3]; OnePoleLP split[2], hf[2][kGroups - 1];
    DelayLine low[2], mid[2]; GlideTime span;
    double pos[2][kTaps] {}, sign[2][kTaps] {};
    double gl[2][kTaps] {}, gm[2][kTaps] {}, tl[2][kTaps] {}, tm[2][kTaps] {}, dl[2][kTaps] {}, dm[2][kTaps] {};
    bool dirty = false, ramping = false, first = true;
};
} // namespace a90
