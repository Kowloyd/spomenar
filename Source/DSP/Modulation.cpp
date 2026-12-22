#include "Modulation.h"

namespace a90
{
void ModulationEngine::prepare (double r) noexcept { tr = r; reset(); }
void ModulationEngine::reset() noexcept
{
    for (double& v : val) v = 0;
    for (float& h : hist) h = 0;
    for (int i = 0; i < 3; ++i) follow[i] = fast[i] = 0;
    for (int i = 0; i < 2; ++i) { phase[i] = swPh[i] = 0; rnd[i] = 0.5; swOn[i] = false; }
    ar = latchOut = held = 0; stage = Stage::Idle; latch = Latch::Waiting;
    arOver = trigOver = useSecond = false; hw = 0; rng = Rng (77);
}
double ModulationEngine::rate (const double* e, const double* st, const float* b, int p, double bpm) const noexcept
{   // a tempo-locked rate can still be bent by a patch or macro
    if (b[p] <= 0) return scale::lfoHz (e[p]);
    return bpm / 60.0 / b[p] * (st[p] > 0 ? e[p] / st[p] : 1.0);
}

void ModulationEngine::tick (const double* e, const double* st, const float* b, double bpm, double pl, double pr, const ExternalSources& x) noexcept
{
    // --- sources that come from outside ---
    val[(int) Src::Adjust] = e[pAdjust] * 0.01;
    for (int i = 0; i < 4; ++i) val[(int) Src::Custom1 + i] = e[pCustom1 + i] * 0.01;
    for (int i = (int) Src::FootPedal; i <= (int) Src::CcD; ++i)
        val[i] += (x.v[i].load (std::memory_order_relaxed) - val[i]) * std::min (1.0, 1.0 / (0.01 * tr));
    val[(int) Src::Tempo] = clampd ((bpm - 40.0) / 360.0, 0.0, 1.0);
    val[(int) Src::On] = 1.0;

    // --- LFOs: all seven shapes run from one phase; "LFO" is the selected shape scaled by Depth ---
    static constexpr int lr[2] { pLfo1Rate, pLfo2Rate }, ls[2] { pLfo1Shape, pLfo2Shape }, lw[2] { pLfo1PWidth, pLfo2PWidth }, ld[2] { pLfo1Depth, pLfo2Depth };
    const double slew = std::min (1.0, 1.0 / (0.0015 * tr));       // keeps square edges click-free
    for (int i = 0; i < 2; ++i)
    {
        double& ph = phase[i];
        ph += rate (e, st, b, lr[i], bpm) / tr;
        if (ph >= 1.0) { ph -= std::floor (ph); rnd[i] = rng.uni(); }
        const double shapes[7] { 0.5 + 0.5 * std::sin (2 * kPi * ph), 0.5 + 0.5 * std::cos (2 * kPi * ph), ph < 0.5 ? 1.0 : 0.0, ph,
                                 ph < (e[lw[i]] + 1) * 0.01 ? 1.0 : 0.0, ph < 0.5 ? 2 * ph : 2 - 2 * ph, rnd[i] };
        double* s = val + (int) (i ? Src::Sine2 : Src::Sine1);
        for (int k = 0; k < 7; ++k) s[k] += (shapes[k] - s[k]) * slew;
        const double w = s[std::clamp ((int) (e[ls[i]] + 0.5), 0, 6)];
        val[(int) (i ? Src::Lfo2 : Src::Lfo1)] = 0.5 + (w - 0.5) * e[ld[i]] * 0.01;
    }

    // --- input levels and envelope followers, -60..0 dBFS mapped to 0..1 ---
    const double in[3] { pl, pr, std::max (pl, pr) };
    static constexpr int rel[3] { pEnvL, pEnvR, pEnvLR };
    static constexpr Src es[3] { Src::EnvL, Src::EnvR, Src::EnvLR }, fs[3] { Src::LeftLvl, Src::RightLvl, Src::MonoLvl };
    auto db = [] (double v) { return v < 1e-4 ? 0.0 : clampd ((20 * std::log10 (v) + 60.0) / 60.0, 0.0, 1.0); };
    for (int i = 0; i < 3; ++i)
    {
        auto run = [&] (double& f, double t) { f += (in[i] - f) * (1.0 - std::exp (-1.0 / ((in[i] > f ? 0.002 : t) * tr))); };
        run (follow[i], scale::envSeconds (e[rel[i]])); run (fast[i], 0.04);
        val[(int) es[i]] = db (follow[i]); val[(int) fs[i]] = db (fast[i]);
    }

    arEnvelope (e);
    switches (e, st, b, bpm);
    latchAndHold (e);

    hist[hw] = (float) source (e, pModDlySrc);
    const double sec = b[pModDelay] > 0 ? b[pModDelay] * 60.0 / bpm : e[pModDelay] * 0.02;
    val[(int) Src::Delay] = hist[(hw - std::min ((int) (sec * tr), kDelay - 1)) & (kDelay - 1)];
    hw = (hw + 1) & (kDelay - 1);
}

void ModulationEngine::arEnvelope (const double* e) noexcept
{
    const int mode = (int) (e[pArMode] + 0.5);                      // Off, One Shot, Retrigger, Repeat
    const bool over = source (e, pArTSrc) * 127.0 >= e[pArTLvl], edge = over && ! arOver; arOver = over;
    const double up = 1.0 / (scale::envSeconds (e[pArAttack]) * tr), dn = 1.0 / (scale::envSeconds (e[pArRelease]) * tr);
    if (mode == 0) { ar = std::max (0.0, ar - dn); stage = Stage::Idle; }
    else if (mode == 2)                                             // follows the threshold at any moment
        ar = over ? std::min (1.0, ar + up) : std::max (0.0, ar - dn);
    else
    {
        if (stage == Stage::Idle && (mode == 1 ? edge : over)) stage = Stage::Attack;
        if (stage == Stage::Attack)       { ar += up; if (ar >= 1.0) { ar = 1.0; stage = mode == 3 ? Stage::Release : Stage::Hold; } }
        else if (stage == Stage::Hold)    { if (! over) stage = Stage::Release; }
        else if (stage == Stage::Release) { ar -= dn; if (ar <= 0.0) { ar = 0.0; stage = Stage::Idle; } }
    }
    val[(int) Src::ArEnv] = ar;
}

void ModulationEngine::switches (const double* e, const double* st, const float* b, double bpm) noexcept
{
    static constexpr int sm[2] { pSw1Mode, pSw2Mode }, sr[2] { pSw1Rate, pSw2Rate }, sp[2] { pSw1PWidth, pSw2PWidth }, ts[2] { pSw1TSrc, pSw2TSrc }, tl[2] { pSw1TLvl, pSw2TLvl };
    bool fell = false;
    for (int i = 0; i < 2; ++i)
    {
        const int mode = (int) (e[sm[i]] + 0.5);                    // Off, Switch, Ramp
        const bool run = mode > 0 && source (e, ts[i]) * 127.0 >= e[tl[i]];
        double out = 0;
        if (! run) swPh[i] = 0;
        else
        {
            const double w = (e[sp[i]] + 1) * 0.01;
            out = mode == 1 ? (swPh[i] < w ? 1.0 : 0.0) : (swPh[i] < w ? swPh[i] / w : (1.0 - swPh[i]) / (1.0 - w));
            swPh[i] += rate (e, st, b, sr[i], bpm) / tr; swPh[i] -= std::floor (swPh[i]);
        }
        const bool on = run && swPh[i] < (e[sp[i]] + 1) * 0.01;
        if (swOn[i] && ! on && (i == 1) == useSecond) fell = true;
        swOn[i] = on;
        double& v = val[(int) (i ? Src::Sw2 : Src::Sw1)];
        v += (out - v) * std::min (1.0, 1.0 / (0.004 * tr));
    }
    if (fell) useSecond = ! useSecond;                              // Sw 1&2 alternates on the falling edge
    val[(int) Src::Sw12] = val[(int) (useSecond ? Src::Sw2 : Src::Sw1)];
}

void ModulationEngine::latchAndHold (const double* e) noexcept
{
    // The output follows the source between Low and High. Reaching a limit holds it there until
    // the source has passed the same limit twice. Low = 0 or High = 127 disables that side.
    const double s = source (e, pLatchSrc) * 127.0, hi = e[pLatchHigh], lo = e[pLatchLow];
    const bool above = hi < 127.0 && s >= hi, below = lo > 0.0 && s <= lo;
    switch (latch)
    {
        case Latch::Waiting:      if (! above && ! below) latch = Latch::Follow; break;
        case Latch::Follow:       if (above) { latchOut = hi; latch = Latch::HeldHigh; } else if (below) { latchOut = lo; latch = Latch::HeldLow; } else latchOut = s; break;
        case Latch::HeldHigh:     if (! above) latch = Latch::HeldHighBack; break;
        case Latch::HeldHighBack: if (above) { latchOut = lo; latch = Latch::Leaving; } break;
        case Latch::HeldLow:      if (! below) latch = Latch::HeldLowBack; break;
        case Latch::HeldLowBack:  if (below) { latchOut = hi; latch = Latch::Leaving; } break;
        case Latch::Leaving:      if (! above && ! below) latch = Latch::Follow; break;
    }
    val[(int) Src::Latch] = latchOut / 127.0;

    const bool over = source (e, pShTrig) * 127.0 > e[pShTLvl];
    if (over && ! trigOver) held = source (e, pShSrc);
    trigOver = over; val[(int) Src::SampleHold] = held;
}
} // namespace a90
