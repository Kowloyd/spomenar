#include "Tank.h"

namespace a90
{
void Contour::attach (Arena& a, double sr, double maxMs, uint32_t seed)
{
    fs = sr;
    for (auto& l : line) l.attach (a, (int) (maxMs * 0.001 * fs) + 8);
    Rng rng (seed);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < kTaps; ++i)
        {
            pos[c][i] = i == 0 ? 0.0 : (i + 0.42 * rng.bi()) / kTaps;       // jittered grid: no flutter
            sign[c][i] = i == 0 || rng.uni() > 0.45 ? 1.0 : -1.0;
            g[c][i] = inc[c][i] = goal[c][i] = 0.0;
        }
    span.reset(); dirty = ramping = false; first = true;
}

void Contour::set (double shape, double spanMs)
{
    span.setTarget (std::floor (clampd (spanMs * 0.001 * fs, 8.0, line[0].limit() - 4.0)));
    const double k = lerp (-7.0, 5.0, shape);
    for (int c = 0; c < 2; ++c)
    {
        double e = 0;
        for (int i = 0; i < kTaps; ++i) { goal[c][i] = std::exp (k < 0 ? k * pos[c][i] : k * (pos[c][i] - 1.0)); e += goal[c][i] * goal[c][i]; }
        const double norm = 1.0 / std::sqrt (e);
        for (int i = 0; i < kTaps; ++i) goal[c][i] *= norm * sign[c][i];
    }
    if (first) { for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i) g[c][i] = goal[c][i]; first = false; }
    else dirty = true;
}

void Contour::begin (int n) noexcept
{
    span.advance (n, 0.02, 0.0, line[0].limit() - 4.0);
    if (dirty || ramping)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kTaps; ++i) inc[c][i] = dirty ? (goal[c][i] - g[c][i]) / n : 0.0;
        ramping = dirty; dirty = false;
    }
}

void Contour::process (double l, double r, double& ol, double& orr) noexcept
{
    line[0].write (l); line[1].write (r);
    const double s = span.next();
    double out[2] { 0, 0 };
    if (ramping) for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i) g[c][i] += inc[c][i];
    if (span.fractional())
        for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i) out[c] += g[c][i] * line[c].linear (pos[c][i] * s);
    else
        for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i) out[c] += g[c][i] * line[c].at ((int) (pos[c][i] * s));
    ol = out[0]; orr = out[1];
}
} // namespace a90
