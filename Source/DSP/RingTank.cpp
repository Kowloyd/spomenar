#include "RingTank.h"

namespace a90
{
const RingTuning& tuningConcertHall() { static const RingTuning t { 4, 0.19, 0.83, 0.37, 0.67, 0.62, 0.50, 0.50, 6.0, 5.0, 190.0, 0.20, 1.0, 1986, true }; return t; }
const RingTuning& tuningChamber()     { static const RingTuning t { 6, 0.13, 0.36, 0.21, 0.29, 0.58, 0.55, 0.10, 1.5, 3.0, 120.0, 0.30, 1.12, 1995, false }; return t; }

void RingTank::attach (Arena& a, double sr)
{
    fs = sr; coef = 16.0 / (0.06 * 48000.0);
    Rng rng (tune.seed);
    const double m = 76.0 / kSpeedOfSound * 1.22 * fs;
    for (int i = 0; i < tune.sections; ++i)
    {
        Section& s = sec[i];
        for (double& v : s.j) v = 1.0 + 0.2 * rng.bi();
        s.ap1.attach (a, (int) (m * tune.ap1 + 0.004 * fs) + 16);
        s.d1.attach (a, (int) (m * tune.delay1) + 16);
        s.ap2.attach (a, (int) (m * tune.ap2) + 16);
        s.d2.attach (a, (int) (m * tune.delay2 + 0.003 * fs) + 16);
        s.t1.reset(); s.t2.reset(); s.decay.reset(); s.last = 0;
        s.phase = i / (double) tune.sections; s.phase2 = rng.uni(); s.rate = 0.8 + 0.4 * rng.uni();
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kOut; ++k)
            {
                s.tapPos[c][k] = 0.04 + 0.92 * (k + rng.uni()) / kOut;
                s.tapSign[c][k] = rng.uni() > 0.5 ? 1.0 : -1.0;
            }
    }
    contour.attach (a, fs, tune.contourMinMs + 2.0 * tune.contourSizeMs, tune.seed * 5 + 3);
    late.snap (0); early.snap (0); freeze = freeze2 = 0; g1.snap (tune.g1); g2.snap (tune.g2); g1Goal = tune.g1; g2Goal = tune.g2;
}

void RingTank::update (const TankParams& np)
{
    p = np;
    const double u = p.size / kSpeedOfSound * fs;
    double loss = 0;
    for (int i = 0; i < tune.sections; ++i)
    {
        Section& s = sec[i];
        auto len = [&] (double r, int k) { return std::floor (std::max (u * r * s.j[k], 0.0005 * fs)) + i + k; };
        const double a1 = len (tune.ap1, 0), l1 = len (tune.delay1, 1), a2 = len (tune.ap2, 2), l2 = len (tune.delay2, 3);
        s.ap1.setLength (a1); s.t1.setTarget (l1); s.ap2.setLength (a2); s.t2.setTarget (l2);
        s.decay.set (a1 + l1 + a2 + l2, p.midRt, p.lowMult, p.xoverHz, p.rtHcHz, p.infinite, fs);
        loss += s.decay.gMid * s.decay.gMid / tune.sections;
    }
    norm = std::pow (clampd (1.0 - loss, 1e-4, 1.0), 0.36);
    lateLevel = 1.0; earlyLevel = tune.early; depth2 = 0; g1Goal = tune.g1; g2Goal = tune.g2;
    double shape = p.shape, move = p.spin;
    if (tune.concert)
    {
        // Depth walks from the front of the hall (strong onset) to the rear (soft onset, more tail).
        earlyLevel *= 1.9 - 1.8 * p.depth; lateLevel = 0.85 + 0.35 * p.depth; shape = std::min (1.0, shape + 0.25 * std::max (0.0, p.depth - 0.4));
        // Definition thins the late echoes, Diffusion sets how fast density builds up.
        g1Goal *= (0.35 + 0.8 * p.diffusion) * (1.0 - p.definition); g2Goal *= (0.35 + 0.8 * p.diffusion) * (1.0 - p.definition);
        move = p.chorus;                                           // Chorus drives the allpass delays ...
        spinHz = p.spin <= 0.0 ? 0.0 : 0.05 * std::pow (2.0, p.spin * 5.0);     // ... and Spin the long lines, slower
        depth2 = spinHz <= 0.0 ? 0.0 : std::min (0.0006 * fs, 0.0012 * fs / (2.0 * kPi * spinHz)) * p.modScale;
        depth2 = std::min (depth2, 0.0014 * fs);
    }
    contour.set (shape, tune.contourMinMs + p.spread * tune.contourSizeMs * p.size / kRefSize);
    baseHz = move <= 0.0 ? 0.0 : 0.05 * std::pow (2.0, move * 6.0);
    const double maxDev = (std::pow (2.0, tune.maxCents / 1200.0) - 1.0) * fs / (2.0 * kPi * std::max (baseHz, 0.01));
    depth = baseHz <= 0.0 ? 0.0 : std::min ({ tune.modMs * 0.001 * fs, maxDev, 0.0015 * fs }) * p.modScale;
}

void RingTank::process (const double* il, const double* ir, double* ol, double* orr, int n)
{
    const double want = p.infinite ? 0.0 : depth;
    freeze += (want - freeze) * std::min (1.0, n / (0.08 * fs));
    if (std::abs (freeze - want) < 1e-4) freeze = want;
    const double want2 = p.infinite ? 0.0 : depth2;
    freeze2 += (want2 - freeze2) * std::min (1.0, n / (0.08 * fs));
    if (std::abs (freeze2 - want2) < 1e-4) freeze2 = want2;
    g1.to (g1Goal, n); g2.to (g2Goal, n);
    const int S = tune.sections;
    for (int i = 0; i < S; ++i)
    {
        Section& s = sec[i];
        s.phase += baseHz * s.rate * n / fs; s.phase -= std::floor (s.phase);
        s.ap1.advance (n, coef, freeze > 0.0 ? freeze * (1.0 + std::sin (2.0 * kPi * s.phase)) : 0.0);
        s.ap2.advance (n, coef, 0.0);
        s.t1.advance (n, coef, 0.0, s.d1.limit() - 4.0);
        s.phase2 += spinHz * s.rate * n / fs; s.phase2 -= std::floor (s.phase2);
        s.t2.advance (n, coef, freeze2 > 0.0 ? freeze2 * (1.0 + std::sin (2.0 * kPi * s.phase2)) : 0.0, s.d2.limit() - 4.0);
    }
    contour.begin (n);
    late.to (norm * lateLevel * p.decayLevel * tune.gain / std::sqrt (S * kOut * 0.5), n);
    early.to (earlyLevel * tune.gain, n);
    const double inGain = p.infinite ? 0.0 : std::sqrt (2.0 / S);

    for (int k = 0; k < n; ++k)
    {
        double cl, cr; contour.process (il[k], ir[k], cl, cr);
        const double ga = g1.next(), gb = g2.next();
        double l = 0, r = 0, prev = sec[S - 1].last;
        for (int i = 0; i < S; ++i)
        {
            Section& s = sec[i];
            const double x = prev + inGain * ((i & 1) ? cr : cl) * ((i & 2) ? -1.0 : 1.0);
            prev = s.last;
            const double p1 = s.t1.next(), p2 = s.t2.next();
            const double z1 = s.t1.fractional() ? s.d1.cubic (p1 - 1.0) : s.d1.at ((int) p1 - 1);
            const double z2 = s.t2.fractional() ? s.d2.cubic (p2 - 1.0) : s.d2.at ((int) p2 - 1);
            // Output taps are spread along both delays; linear reads only cost a little treble.
            const bool frac = s.t1.fractional() || s.t2.fractional();
            for (int o = 0; o < kOut; ++o)
            {
                const DelayLine& dl = (o & 1) ? s.d2 : s.d1; const double len = (o & 1) ? p2 : p1;
                const double a = s.tapPos[0][o] * (len - 1.0), b = s.tapPos[1][o] * (len - 1.0);
                l += s.tapSign[0][o] * (frac ? dl.linear (a) : dl.at ((int) a));
                r += s.tapSign[1][o] * (frac ? dl.linear (b) : dl.at ((int) b));
            }
            s.d1.write (s.ap1.process (x, ga));
            s.d2.write (s.ap2.process (s.decay.process (z1), -gb));
            s.last = z2;
        }
        const double lg = late.next(), eg = early.next();
        ol[k] = lg * l + eg * cl; orr[k] = lg * r + eg * cr;
    }
    for (int i = 0; i < S; ++i) { sec[i].ap1.finish(); sec[i].ap2.finish(); sec[i].t1.finish(); sec[i].t2.finish(); }
    contour.end();
}
} // namespace a90
