#pragma once
#include "Tank.h"

namespace a90
{
struct RingTuning
{
    int sections;
    double ap1, delay1, ap2, delay2;   // fractions of size / speed of sound
    double g1, g2;
    double modMs, maxCents;
    double contourMinMs, contourSizeMs, early, gain;
    uint32_t seed;
    bool concert;                      // Diffusion, Def, Depth and Chorus act inside the tank
};
const RingTuning& tuningConcertHall();
const RingTuning& tuningChamber();

// Cross-coupled allpass/delay ring. Left feeds the even sections, right the odd ones, and the
// signal travels through all of them, so the channels exchange energy as the tail develops.
// Concert Hall uses few long sections with chorusing; Chamber uses many short ones, nearly still.
class RingTank final : public Tank
{
public:
    explicit RingTank (const RingTuning& t) : tune (t) {}
    void attach (Arena&, double fs) override;
    void update (const TankParams&) override;
    void process (const double*, const double*, double*, double*, int) override;
private:
    static constexpr int kMax = 8, kOut = 3;
    struct Section
    {
        Allpass ap1, ap2; DelayLine d1, d2; GlideTime t1, t2; DecayFilter decay;
        double j[4] {}, phase = 0, phase2 = 0, rate = 1, last = 0, tapPos[2][kOut] {}, tapSign[2][kOut] {};
    };
    const RingTuning& tune;
    TankParams p; Section sec[kMax]; Contour contour;
    double fs = 48000, coef = 0.01, depth = 0, baseHz = 0, depth2 = 0, spinHz = 0, freeze = 0, freeze2 = 0, norm = 1;
    double lateLevel = 1, earlyLevel = 1, g1Goal = 0, g2Goal = 0; Ramp g1, g2;
    Ramp late, early;
};
} // namespace a90
