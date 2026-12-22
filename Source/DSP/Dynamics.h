#pragma once
#include "DelayLine.h"

namespace a90
{
// Post-reverb compressor / expander of Concert Hall. Both curves are computed at the same time.
// The compressor works upwards: below its threshold it raises the gain, by at most Gain dB.
// The expander lowers the gain below its own threshold, by at most Gain dB.
class Dynamics
{
public:
    struct Settings { double compT = -10, compR = 1, compGain = 12, lookMs = 1, attackMs = 1, releaseMs = 240, expT = -50, expR = 1, expGain = 40; };
    void attach (Arena& a, double sampleRate) noexcept { fs = sampleRate; for (auto& d : line) d.attach (a, (int) (0.011 * fs) + 8); look.reset(); env = 0; gain = goal = 1; }
    void reset() noexcept { env = 0; gain = goal = 1; look.reset(); }
    void set (const Settings& s) noexcept
    {
        p = s; look.setTarget (1.0 + std::floor (s.lookMs * 0.001 * fs));
        up = 1.0 - std::exp (-1.0 / (s.attackMs * 0.001 * fs)); down = 1.0 - std::exp (-1.0 / (s.releaseMs * 0.001 * fs));
    }
    void process (double* l, double* r, int n) noexcept
    {
        look.advance (n, 0.02, 0.0, line[0].limit() - 4.0);
        for (int s = 0; s < n; ++s)
        {
            const double x = std::max (std::abs (l[s]), std::abs (r[s]));
            env += (x - env) * (x > env ? up : down);
            if ((s & 7) == 0)
            {
                const double db = 20.0 * std::log10 (env + 1e-7); double g = 0;
                if (db < p.compT) g += std::min (p.compGain, (p.compT - db) * (1.0 - 1.0 / p.compR));
                if (db < p.expT)  g -= std::min (p.expGain, (p.expT - db) * (p.expR - 1.0));
                goal = g == 0.0 ? 1.0 : dbToGain (g);
            }
            gain += (goal - gain) * smooth();
            line[0].write (l[s]); line[1].write (r[s]);
            const double d = look.next() - 1.0;
            l[s] = gain * line[0].linear (d); r[s] = gain * line[1].linear (d);
        }
        look.finish();
    }
private:
    double smooth() const noexcept { return 1000.0 / fs; }      // 1 ms, removes zipper noise from the gain curve
    DelayLine line[2]; GlideTime look; Settings p;
    double fs = 48000, env = 0, gain = 1, goal = 1, up = 1, down = 1;
};
} // namespace a90
