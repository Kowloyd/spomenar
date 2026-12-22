#include "FdnTank.h"

namespace a90
{
const FdnTuning& tuningRandomHall() { static const FdnTuning t { 0.42, 1.18, 0.22, 0.55, 0.55, 5.0, true,  1, FdnTuning::Kind::Hall, 5.0, 170.0, 0.22, 2.65, 9001 }; return t; }
const FdnTuning& tuningPlate()      { static const FdnTuning t { 0.11, 0.43, 0.34, 0.62, 0.22, 3.0, false, 2, FdnTuning::Kind::Plate, 2.0, 90.0,  0.20, 1.80, 4242 }; return t; }
const FdnTuning& tuningAmbience()   { static const FdnTuning t { 0.30, 0.80, 0.20, 0.50, 0.12, 2.0, true, 2, FdnTuning::Kind::Ambience, 7.0, 150.0, 0.95, 0.72, 777 };  return t; }
const FdnTuning& tuningRoom()       { static const FdnTuning t { 0.26, 0.88, 0.24, 0.52, 0.45, 5.0, true,  2, FdnTuning::Kind::Room,  3.0, 110.0, 0.45, 1.15, 1313 }; return t; }
const FdnTuning& tuningRoom2()      { static const FdnTuning t { 0.24, 0.92, 0.30, 0.58, 0.45, 5.0, true,  2, FdnTuning::Kind::Room,  3.0, 210.0, 0.50, 1.40, 2626 }; return t; }

namespace
{
template <int N> inline void hadamard (double* x) noexcept
{
    for (int h = 1; h < N; h <<= 1)
        for (int i = 0; i < N; i += h << 1)
            for (int j = i; j < i + h; ++j) { const double a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
    const double s = 1.0 / std::sqrt ((double) N);
    for (int i = 0; i < N; ++i) x[i] *= s;
}
}

template <int N>
void FdnTank<N>::attach (Arena& a, double sr)
{
    fs = sr; coef = 16.0 / (0.06 * 48000.0);
    rng = Rng (tune.seed);
    const double maxSec = 76.0 / kSpeedOfSound * tune.maxRatio;
    for (int i = 0; i < N; ++i)
    {
        const double u = (i + 0.35 * rng.bi()) / (N - 1.0);
        ratio[i] = tune.minRatio * std::pow (tune.maxRatio / tune.minRatio, clampd (u, 0.0, 1.0));
        line[i].attach (a, (int) (maxSec * fs + (tune.kind == FdnTuning::Kind::Hall || tune.kind == FdnTuning::Kind::Ambience ? 0.042 : 0.008) * fs) + 8);
        ap[i].attach (a, (int) (maxSec * tune.apRatio * 1.25 * fs) + 16);
        time[i].reset(); decay[i].reset(); z[i] = 0;
        phase[i] = rng.uni(); rate[i] = 0.72 + 0.56 * rng.uni();
        walkA[i] = walkB[i] = 0;
        // Walsh rows give input and output vectors that are mutually orthogonal.
        auto walsh = [] (int row, int col) { int b = row & col, s = 0; while (b) { s ^= b & 1; b >>= 1; } return s ? -1.0 : 1.0; };
        const double n = 1.0 / std::sqrt ((double) N);
        sinL[i] = n * walsh (1, i); sinR[i] = n * walsh (N / 2, i);
        soutL[i] = n * walsh (3, i); soutR[i] = n * walsh (N - 2, i);
    }
    // Shuffle so that length and sign patterns are not correlated.
    for (int i = N - 1; i > 0; --i) std::swap (ratio[i], ratio[(int) (rng.uni() * (i + 1))]);
    contour.attach (a, fs, tune.contourMinMs + 2.0 * tune.contourSizeMs, tune.seed * 7 + 1);
    late.snap (0); early.snap (0); freeze = 0;
}

template <int N>
void FdnTank<N>::update (const TankParams& np)
{
    p = np;
    double meanLoss = 0;
    for (int i = 0; i < N; ++i)
    {
        const double base = p.size / kSpeedOfSound * ratio[i] * fs;
        const double len = std::floor (std::max (base, 0.0011 * fs)) + i;
        const double alen = std::floor (std::max (base * tune.apRatio, 0.0004 * fs)) + (i & 3);
        time[i].setTarget (len);
        ap[i].setLength (alen);
        decay[i].set (len + alen, p.midRt, p.lowMult, p.xoverHz, p.rtHcHz, p.infinite, fs);
        meanLoss += decay[i].gMid * decay[i].gMid / N;
    }
    // Partial compensation: long tails gain level, but much less than their energy does.
    norm = std::pow (clampd (1.0 - meanLoss, 1e-4, 1.0), 0.36);
    using K = FdnTuning::Kind;
    if (tune.kind == K::Plate)          // Attack only touches the first 50 ms, whatever Spread and Size are
        contour.set (0.8 * (1.0 - p.attack), std::min (50.0, 2.0 + (4.0 + 60.0 * p.spread) * p.size / kRefSize));
    else if (tune.kind == K::Ambience)  // no Shape or Spread here: the reflection pattern scales with Size alone
        contour.set (0.30, tune.contourMinMs + tune.contourSizeMs * p.size / kRefSize);
    else
        contour.set (p.shape, tune.contourMinMs + p.spread * tune.contourSizeMs * p.size / kRefSize);
    earlyLevel = tune.kind == K::Plate ? tune.early * (0.4 + 1.6 * p.attack) : tune.early;

    // Spin / Rate set how fast the delays move, Wander / Range how far they may go.
    double excursion = tune.modMs * 0.001 * fs, cents = tune.maxCents;
    if (tune.kind == K::Room) { baseHz = p.rateHz * (0.4 + 1.2 * p.spin); excursion *= 2.0 * p.range; }
    else                      baseHz = p.spin <= 0.0 ? 0.0 : 0.05 * std::pow (2.0, p.spin * 6.0);
    if (tune.kind == K::Hall || tune.kind == K::Ambience) { excursion = p.wanderMs * 0.001 * fs; cents = 4.0 + 14.0 * p.spin * p.spin; }
    if (baseHz <= 0.0) excursion = 0.0;
    const double maxDev = (std::pow (2.0, cents / 1200.0) - 1.0) * fs / (2.0 * kPi * std::max (baseHz, 0.01));
    depth = std::min (excursion, maxDev) * p.modScale;
    depth = std::min (depth, (tune.kind == K::Hall || tune.kind == K::Ambience ? 0.020 : 0.0035) * fs);
}

template <int N>
void FdnTank<N>::process (const double* il, const double* ir, double* ol, double* orr, int n)
{
    // Freeze removes the modulation so that every read becomes an exact integer delay.
    const double wantDepth = p.infinite ? 0.0 : depth;
    freeze += (wantDepth - freeze) * std::min (1.0, n / (0.08 * fs));
    if (std::abs (freeze - wantDepth) < 1e-4) freeze = wantDepth;
    for (int i = 0; i < N; ++i)
    {
        double off = 0;
        if (i % tune.modEvery == 0 && freeze > 0.0)
        {
            phase[i] += baseHz * rate[i] * n / fs;
            if (phase[i] >= 1.0)
            {
                phase[i] -= std::floor (phase[i]);
                walkA[i] = walkB[i]; walkB[i] = rng.bi();
            }
            if (tune.randomWalk) { const double t = 0.5 - 0.5 * std::cos (kPi * phase[i]); off = freeze * (1.0 + lerp (walkA[i], walkB[i], t)); }
            else                 off = freeze * (1.0 + std::sin (2.0 * kPi * phase[i]));
        }
        time[i].advance (n, coef, off, line[i].limit() - 4.0);
        ap[i].advance (n, coef, 0.0);
    }
    contour.begin (n);
    late.to (norm * p.decayLevel * tune.gain, n);
    early.to (earlyLevel * tune.gain, n);
    const double g = tune.apGain, inGain = p.infinite ? 0.0 : 1.0;

    for (int s = 0; s < n; ++s)
    {
        double cl, cr; contour.process (il[s], ir[s], cl, cr);
        double x[N], l = 0, r = 0;
        for (int i = 0; i < N; ++i)
        {
            const double d = time[i].next() - 1.0;
            const double v = time[i].fractional() ? line[i].cubic (d) : line[i].at ((int) d);
            x[i] = decay[i].process (ap[i].process (v, g));
        }
        for (int i = 0; i < N; ++i) { l += soutL[i] * x[i]; r += soutR[i] * x[i]; }
        hadamard<N> (x);
        for (int i = 0; i < N; ++i) line[i].write (x[i] + inGain * (sinL[i] * cl + sinR[i] * cr));
        const double lg = late.next(), eg = early.next();
        ol[s] = lg * l + eg * cl; orr[s] = lg * r + eg * cr;
    }
    for (int i = 0; i < N; ++i) { time[i].finish(); ap[i].finish(); }
    contour.end();
}

template class FdnTank<8>;
template class FdnTank<16>;
} // namespace a90
