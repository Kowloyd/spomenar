#include "InverseTank.h"

namespace a90
{
void InverseTank::attach (Arena& a, double sr)
{
    fs = sr; Rng rng (seedValue);
    static constexpr double apMs[2][3] { { 3.1, 7.3, 13.7 }, { 3.5, 6.7, 14.9 } };
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 3; ++k) { ap[c][k].attach (a, (int) (0.016 * fs) + 8); ap[c][k].setLength (apMs[c][k] * 0.001 * fs); }
        low[c].attach (a, (int) (1.05 * fs)); mid[c].attach (a, (int) (1.05 * fs));
        split[c].reset(); for (auto& f : hf[c]) f.reset();
        for (int i = 0; i < kTaps; ++i)
        {
            pos[c][i] = i == 0 ? 0.0 : (i + 0.48 * rng.bi()) / kTaps;
            sign[c][i] = rng.uni() > 0.5 ? 1.0 : -1.0;
        }
    }
    span.reset(); dirty = ramping = false; first = true;
}

void InverseTank::update (const TankParams& p)
{
    span.setTarget (std::floor (clampd (p.durationMs * 0.001 * fs, 16.0, low[0].limit() - 4.0)));
    const double warp = std::pow (2.0, 3.0 * (p.shape - 0.5));    // Shape bends the slope
    for (int c = 0; c < 2; ++c)
    {
        split[c].setHz (p.xoverHz, fs);
        // RT HC: treble loss accumulates along the duration.
        for (auto& f : hf[c]) f.setHz (p.rtHcHz >= 19999.0 ? fs : p.rtHcHz * 1.6, fs);
        double el = 0, em = 0;
        auto env = [&] (double db, double x) { const double w = std::pow (x, warp); return dbToGain (db < 0 ? db * w : db * (w - 1.0)); };
        for (int i = 0; i < kTaps; ++i)
        {
            tl[c][i] = env (p.lowSlopeDb, pos[c][i]); tm[c][i] = env (p.midSlopeDb, pos[c][i]);
            el += tl[c][i] * tl[c][i]; em += tm[c][i] * tm[c][i];
        }
        el = 1.0 / std::sqrt (el); em = 1.0 / std::sqrt (em);
        for (int i = 0; i < kTaps; ++i) { tl[c][i] *= el * sign[c][i]; tm[c][i] *= em * sign[c][i]; }
        if (first) for (int i = 0; i < kTaps; ++i) { gl[c][i] = tl[c][i]; gm[c][i] = tm[c][i]; }
    }
    dirty = ! first; first = false;
}

void InverseTank::process (const double* il, const double* ir, double* ol, double* orr, int n)
{
    span.advance (n, 0.02, 0.0, low[0].limit() - 4.0);
    if (dirty || ramping)
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i)
        {
            dl[c][i] = dirty ? (tl[c][i] - gl[c][i]) / n : 0.0;
            dm[c][i] = dirty ? (tm[c][i] - gm[c][i]) / n : 0.0;
        }
        ramping = dirty; dirty = false;
    }
    for (auto& ch : ap) for (auto& a : ch) a.advance (n, 1.0, 0.0);
    const double* in[2] { il, ir }; double* out[2] { ol, orr };

    for (int k = 0; k < n; ++k)
    {
        const double s = span.next();
        for (int c = 0; c < 2; ++c)
        {
            double x = in[c][k];
            for (auto& a : ap[c]) x = a.process (x, 0.55);
            const double lo = split[c].process (x);
            low[c].write (lo); mid[c].write (x - lo);
            if (ramping) for (int i = 0; i < kTaps; ++i) { gl[c][i] += dl[c][i]; gm[c][i] += dm[c][i]; }
            double acc = 0;
            for (int g = kGroups - 1; g >= 0; --g)
            {
                double sum = 0;
                for (int i = g * kPer; i < (g + 1) * kPer; ++i)
                {
                    const int d = (int) (pos[c][i] * s);
                    sum += gl[c][i] * low[c].at (d) + gm[c][i] * mid[c].at (d);
                }
                acc = (g < kGroups - 1 ? hf[c][g].process (acc) : 0.0) + sum;
            }
            out[c][k] = acc;
        }
    }
    span.finish();
    for (auto& ch : ap) for (auto& a : ch) a.finish();
}
} // namespace a90
