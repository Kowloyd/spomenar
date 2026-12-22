#pragma once
#include "Common.h"

namespace a90
{
struct OnePoleLP
{
    double a = 1.0, z = 0.0;              // a = 1 is a wire
    void setHz (double hz, double fs) noexcept { a = hz >= 0.49 * fs ? 1.0 : 1.0 - std::exp (-2.0 * kPi * hz / fs); }
    double process (double x) noexcept { z += a * (x - z); return z; }
    void reset() noexcept { z = 0.0; }
};

struct DcBlock
{
    double r = 0.9995, x1 = 0, y1 = 0;
    void prepare (double fs) noexcept { r = 1.0 - 2.0 * kPi * 4.0 / fs; }
    double process (double x) noexcept { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0; }
};

// Frequency-dependent loss for one feedback path of `delay` samples.
//   low band : RT = midRt * lowMult below the crossover
//   mid band : RT = midRt
//   RT HC    : frequency where the decay time has fallen to half of midRt
// Because the one-pole response stays inside the unit disc between its real end points,
// |H| <= max(gLow, gMid) <= 1 at every frequency and the loop cannot become unstable.
struct DecayFilter
{
    double gMid = 0, gLow = 0, aLow = 0, pHigh = 0, zl = 0, zh = 0;

    void set (double delay, double midRt, double lowMult, double xoverHz, double rtHcHz, bool infinite, double fs) noexcept
    {
        if (infinite) { gMid = gLow = 1.0; pHigh = 0.0; aLow = 0.0; return; }
        const double k = -3.0 * delay / fs;
        gMid = std::pow (10.0, k / midRt);
        gLow = std::pow (10.0, k / (midRt * lowMult));
        aLow = 1.0 - std::exp (-2.0 * kPi * std::min (xoverHz, 0.45 * fs) / fs);
        if (rtHcHz >= 0.45 * fs || rtHcHz >= 19999.0) { pHigh = 0.0; return; }
        const double G2 = gMid * gMid;             // extra loss at rtHcHz equals the mid loss again
        const double A = 1.0 - G2, B = 1.0 - G2 * std::cos (2.0 * kPi * rtHcHz / fs);
        pHigh = A < 1e-12 ? 0.0 : clampd ((B - std::sqrt (std::max (0.0, B * B - A * A))) / A, 0.0, 0.9999);
    }
    double process (double x) noexcept
    {
        zl += aLow * (x - zl);
        const double y = gMid * x + (gLow - gMid) * zl;
        zh = y + pHigh * (zh - y);
        return zh;
    }
    void reset() noexcept { zl = zh = 0; }
};

// Cross-feed of the opposite channel below Crossover (User Guide 3-21). Positive gain subtracts it,
// which widens the bass; at +1 mono bass is gone, at -1 the bass is mono. BassBoost compensates.
struct SpatialEq
{
    OnePoleLP l, r; Ramp gain, bass;
    void set (double hz, double gainDb, double bassDb, double fs, int n) noexcept
    {
        l.setHz (hz, fs); r.setHz (hz, fs);
        const double g = std::min (1.0, dbToGain (std::abs (gainDb)) - 1.0);
        gain.to (gainDb < 0 ? -g : g, n); bass.to (dbToGain (bassDb) - 1.0, n);
    }
    void process (double& x, double& y) noexcept
    {
        const double a = l.process (x), b = r.process (y), g = gain.next(), k = bass.next();
        const double u = -g * b, v = -g * a;
        x += u + k * (a + u); y += v + k * (b + v);
    }
    void reset() noexcept { l.reset(); r.reset(); }
};
} // namespace a90
