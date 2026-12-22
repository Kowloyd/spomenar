#include "Engine.h"

namespace a90
{
Engine::Engine()
{
    cur.setDefaults();
    for (int i = 0; i < kNumParams; ++i) { target[(size_t) i] = cur.raw[i]; shown[(size_t) i] = cur.raw[i]; }
    for (auto& m : modShown) m = 0;
    for (auto& b : box) b = cur;
}

void Engine::layout (int al, Machine& a, Machine& b, Arena& arena, double fs)
{
    const auto& info = algorithmTable()[(size_t) al];
    a.attach (info.a, arena, fs); b.attach (info.b, arena, fs);
}

void Engine::prepare (double sampleRate)
{
    if (sampleRate != fs)
    {
        fs = clampd (sampleRate, 8000.0, 384000.0);
        ctl = std::min (kMaxCtl, 16 * std::max (1, (int) std::lround (fs / 48000.0)));
        size_t need = 0;
        for (int al = 0; al < kNumAlgorithms; ++al)      // dry run: how much delay memory is needed?
        {
            Arena measure (nullptr, 0);
            for (auto& d : dry) d.attach (measure, (int) (1.02 * fs));
            dyn.attach (measure, fs);
            layout (al, ma, mb, measure, fs);
            need = std::max (need, measure.size());
        }
        memory.assign (need, 0.0);
    }
    mod.prepare (fs / ctl);
    smoothCoef = 1.0 - std::exp (-ctl / (0.012 * fs));
    reset();
}

void Engine::reset()
{
    if (fs <= 0) return;
    const int mid = boxMid.load (std::memory_order_acquire);
    if (mid & 4) { boxRead = boxMid.exchange (boxRead, std::memory_order_acq_rel) & 3; cur = box[boxRead]; for (int i = 0; i < kNumParams; ++i) target[(size_t) i] = cur.raw[i]; }
    std::fill (memory.begin(), memory.end(), 0.0);
    mod.reset(); spatial.reset();
    Sound s = cur;
    for (int i = 0; i < kNumParams; ++i) s.raw[i] = target[(size_t) i];
    activate (s);
    stage = Stage::Run; fade = 1; untilTick = 0; peakL = peakR = 0;
    fadeR.snap (1); tick();
    // Start every gain at its final value instead of ramping up from zero.
    for (Ramp* r : { &dryG, &wetG, &inLvl, &dlyDry, &dlyWet, &pmDry, &pmWet, &outA, &outB, &wOutM, &wOutS, &wInM, &wInS, &duckG }) r->snap (r->v + r->inc * ctl);
    for (auto& x : route) for (auto& y : x) for (auto& r : y) r.snap (r.v + r.inc * ctl);
    untilTick = 0;
}

void Engine::setSound (const Sound& s)
{
    const std::lock_guard<std::mutex> g (writerLock);
    box[boxWrite] = s;
    if (mixLock.load()) box[boxWrite].raw[pMix] = target[pMix].load();
    boxWrite = boxMid.exchange (boxWrite | 4, std::memory_order_acq_rel) & 3;
}

void Engine::setParam (int p, double raw) noexcept
{
    if (p >= 0 && p < kNumParams) target[(size_t) p].store (clampd (raw, paramTable()[(size_t) p].min, paramTable()[(size_t) p].max), std::memory_order_relaxed);
}

void Engine::activate (const Sound& s)
{
    cur = s;
    cur.algorithm = std::clamp (cur.algorithm, 0, kNumAlgorithms - 1);
    for (int i = 0; i < kNumParams; ++i) smooth[i] = eff[i] = cur.raw[i];
    Arena a (memory.data(), memory.size());
    for (int c = 0; c < 2; ++c) { dry[c].attach (a, (int) (1.02 * fs)); dryT[c].reset(); }
    dyn.attach (a, fs);
    concert = cur.algorithm == 3; ambience = cur.algorithm == 1;
    layout (cur.algorithm, ma, mb, a, fs);
    usedMemory = a.size(); algoShown = cur.algorithm; force = true;
    spatial.reset();
}

// Runs every `ctl` samples: smoothing, modulation, patches, coefficient updates.
void Engine::tick()
{
    // --- click-free program change: fade out, clear in slices, fade in ---
    if ((stage == Stage::Run || stage == Stage::FadeIn) && (boxMid.load (std::memory_order_acquire) & 4)) stage = Stage::FadeOut;
    const double step = ctl / (0.018 * fs);
    if (stage == Stage::FadeOut)
    {
        fade = std::max (0.0, fade - step);
        if (fade <= 0.0 && fadeR.v <= 1e-9)
        {
            boxRead = boxMid.exchange (boxRead, std::memory_order_acq_rel) & 3;
            for (int i = 0; i < kNumParams; ++i) target[(size_t) i].store (box[boxRead].raw[i], std::memory_order_relaxed);
            activate (box[boxRead]);
            clearPos = 0; stage = Stage::Clear;
        }
    }
    else if (stage == Stage::Clear)
    {
        const size_t chunk = (size_t) (8192.0 * ctl / 16), e = std::min (usedMemory, clearPos + chunk);
        std::fill (memory.begin() + (std::ptrdiff_t) clearPos, memory.begin() + (std::ptrdiff_t) e, 0.0);
        clearPos = e;
        if (clearPos >= usedMemory) stage = Stage::FadeIn;
    }
    else if (stage == Stage::FadeIn) { fade = std::min (1.0, fade + step); if (fade >= 1.0) stage = Stage::Run; }
    fadeR.to (fade, ctl);

    // --- parameters ---
    const auto& table = paramTable();
    for (int i = 0; i < kNumParams; ++i)
    {
        const double t = target[(size_t) i].load (std::memory_order_relaxed), d = t - smooth[i];
        smooth[i] = table[(size_t) i].stepped || std::abs (d) < 1e-3 ? t : smooth[i] + d * smoothCoef;
    }
    double bpm = hostBpm.load (std::memory_order_relaxed);
    if (bpm <= 0) bpm = eff[pTempo];      // previous tick, patches included
    bpm = clampd (bpm, 40.0, 400.0);

    // Modulators see last tick's effective values, so LFO rates and depths can be patched too.
    mod.tick (eff, smooth, cur.beats, bpm, peakL, peakR, ext);
    peakL = peakR = 0;
    std::copy (smooth, smooth + kNumParams, eff);
    for (int k = 0; k < cur.numPatches; ++k)
    {
        const Patch& p = cur.patch[k];
        if (p.dst >= 0 && p.dst < kNumParams) eff[p.dst] += p.offset (mod.value (p.src));
    }
    for (int k = 0; k < cur.numPatches; ++k)
        if (const int d = cur.patch[k].dst; d >= 0 && d < kNumParams) eff[d] = clampd (eff[d], table[(size_t) d].min, table[(size_t) d].max);

    // --- machines, only when something they use has changed ---
    auto changed = [&] (int from, int count) { for (int i = from; i < from + count; ++i) if (eff[i] != last[i]) return true; return false; };
    const bool common = force || bpm != lastBpm || changed (pXFreeze, 4) || changed (pRvbOutLvl, pDlyFbkR - pRvbOutLvl + 1);
    Machine::Context cx;
    cx.bpm = bpm; cx.modDepth = eff[pXModDepth] * 0.01; cx.freeze = eff[pXFreeze] >= 0.5; cx.extraPreDelayMs = eff[pXPreDelay]; cx.stored = smooth;
    if (common || changed (pMachineA, kNumMachineParams)) ma.update (eff, cur.beats, pMachineA, cx, force);
    if (common || changed (pMachineB, kNumMachineParams)) mb.update (eff, cur.beats, pMachineB, cx, force);
    if (common || changed (pCompRatio, pExpGain - pCompRatio + 1))
        dyn.set ({ eff[pCompThresh] - 60.0, 1.0 + 0.5 * eff[pCompRatio], eff[pCompGain], 0.1 * eff[pCompLook], 0.1 * std::pow (1000.0, eff[pCompAttack] * 0.01),
                   10.0 * std::pow (200.0, eff[pCompRelease] * 0.01), eff[pExpThresh] - 60.0, 1.0 + 0.5 * eff[pExpRatio], eff[pExpGain] });

    // --- gains ---
    const auto& al = algorithmTable()[(size_t) cur.algorithm];
    const double mx = clampd (eff[pMix] * 0.01, 0.0, 1.0);
    dryG.to (mx >= 1.0 ? 0.0 : std::cos (0.5 * kPi * mx), ctl);
    wetG.to (std::sin (0.5 * kPi * mx), ctl);
    const bool single = al.routing == Routing::Single;
    outA.to (single ? 1.0 : scale::outLevel (eff[A (mOutLvl)]), ctl); outB.to (scale::outLevel (eff[B (mOutLvl)]), ctl);
    inLvl.to (single ? scale::inLevelDb (eff[pInLvl]) : 1.0, ctl);
    auto fadePair = [&] (double wet, Ramp& d, Ramp& w) { d.to (wet >= 1.0 ? 0.0 : std::cos (0.5 * kPi * wet), ctl); w.to (std::sin (0.5 * kPi * wet), ctl); };
    fadePair (ambience ? 1.0 - 0.01 * eff[pDryDlyMix] : 1.0, dlyDry, dlyWet);
    fadePair (concert ? 0.01 * eff[pSpPremix] : 1.0, pmDry, pmWet);
    for (int c = 0; c < 2; ++c)
    {
        const double ms = cur.beats[pDryDly] > 0 ? cur.beats[pDryDly] * 60000.0 / bpm : scale::preDelayMs (eff[pDryDly]);
        dryT[c].setTarget (std::floor (clampd (ms * 0.001 * fs, 1.0, dry[c].limit() - 4.0)));
    }
    auto width = [&] (double deg, Ramp& m, Ramp& s) { const double r = deg * kPi / 180.0; m.to (std::sqrt (2.0) * std::cos (r), ctl); s.to (std::sqrt (2.0) * std::sin (r), ctl); };
    width (single && al.a != BlockType::RandomHall ? eff[pInWidth] : 45.0, wInM, wInS);
    width (single ? eff[pOutWidth] : 45.0, wOutM, wOutS);
    wOutS.to ((wOutS.v + wOutS.inc * ctl) * eff[pXWidth] * 0.01, ctl);
    spatial.set (scale::crossoverHz (eff[pSpCrossover]), concert ? 0.1 * eff[pSpGain] : 0.0, concert ? eff[pSpBass] : 0.0, fs, ctl);
    duckG.to (dbToGain (-eff[pXDuck] * mod.value (Src::EnvLR)), ctl);

    // route[machine][output channel][input channel]
    const int rt = al.routing == Routing::Single ? 2 : (int) (eff[pInRouting] + 0.5);
    for (int m = 0; m < 2; ++m) for (int o = 0; o < 2; ++o) for (int i = 0; i < 2; ++i)
    {
        double g = o == i ? 1.0 : 0.0;
        if (rt < 2) g = (al.routing == Routing::Cascade ? i == rt : i == (rt ^ m)) ? 1.0 : 0.0;
        if (al.routing == Routing::Cascade && m == 1) g = o == i ? 1.0 : 0.0;
        route[m][o][i].to (g, ctl);
    }

    lastBpm = bpm; force = false;
    std::copy (eff, eff + kNumParams, last);
    for (int i = 0; i < kNumParams; ++i) shown[(size_t) i].store (eff[i], std::memory_order_relaxed);
    for (size_t i = 0; i < (size_t) Src::Count; ++i) modShown[i].store ((float) mod.value ((Src) i), std::memory_order_relaxed);
    auto rt60 = [&] (int b) { return ambience ? scale::decaySeconds (eff[b + mMidRt]) : scale::midRtSeconds (eff[b + mMidRt], scale::sizeMetres (eff[b + mSize]), eff[b + mLink] >= 0.5) * std::max (1.0, scale::lowMult (eff[b + mLowRt])); };
    tail.store (std::max (rt60 (pMachineA), al.b == BlockType::None ? 0.0 : rt60 (pMachineB)) + 2.0, std::memory_order_relaxed);
}

void Engine::process (const double* il, const double* ir, double* ol, double* orr, int n)
{
    if (fs <= 0) return;
    const ScopedNoDenormals guard;
    for (int pos = 0; pos < n;)
    {
        if (untilTick == 0) { tick(); untilTick = ctl; }
        const int k = std::min (n - pos, untilTick);
        segment (il + pos, ir + pos, ol + pos, orr + pos, k);
        pos += k; untilTick -= k;
    }
}

void Engine::process (const float* il, const float* ir, float* ol, float* orr, int n)
{
    double a[256], b[256], c[256], d[256];
    for (int pos = 0; pos < n; pos += 256)
    {
        const int k = std::min (256, n - pos);
        for (int i = 0; i < k; ++i) { a[i] = il[pos + i]; b[i] = ir[pos + i]; }
        process (a, b, c, d, k);
        for (int i = 0; i < k; ++i) { ol[pos + i] = (float) c[i]; orr[pos + i] = (float) d[i]; }
    }
}

void Engine::segment (const double* il, const double* ir, double* ol, double* orr, int n)
{
    double l[kMaxCtl], r[kMaxCtl], wl[kMaxCtl], wr[kMaxCtl], ain[2][kMaxCtl], bin[2][kMaxCtl], a[2][kMaxCtl], b[2][kMaxCtl];
    double pil = 0, pir = 0, pol = 0, por = 0;
    for (int s = 0; s < n; ++s)
    {
        l[s] = std::isfinite (il[s]) ? il[s] : 0.0; r[s] = std::isfinite (ir[s]) ? ir[s] : 0.0;
        pil = std::max (pil, std::abs (l[s])); pir = std::max (pir, std::abs (r[s]));
    }
    peakL = std::max (peakL, pil); peakR = std::max (peakR, pir);
    double il2[kMaxCtl], ir2[kMaxCtl];                  // after In Lvl; the external dry path stays untouched
    for (int s = 0; s < n; ++s) { const double g = inLvl.next(); il2[s] = l[s] * g; ir2[s] = r[s] * g; }

    for (int c = 0; c < 2; ++c) dryT[c].advance (n, 16.0 / (0.06 * 48000.0), 0.0, dry[c].limit() - 4.0);
    for (int s = 0; s < n; ++s)
    {
        const double m = 0.5 * (il2[s] + ir2[s]) * wInM.next(), d = 0.5 * (il2[s] - ir2[s]) * wInS.next(), x = m + d, y = m - d;
        for (int o = 0; o < 2; ++o)
        {
            ain[o][s] = route[0][o][0].next() * x + route[0][o][1].next() * y;
            bin[o][s] = route[1][o][0].next() * x + route[1][o][1].next() * y;
        }
    }
    const auto& al = algorithmTable()[(size_t) cur.algorithm];
    if (stage == Stage::Clear)            // memory is being cleared: nothing may touch it
    {
        std::fill (wl, wl + n, 0.0); std::fill (wr, wr + n, 0.0);
        for (int s = 0; s < n; ++s) { outA.next(); outB.next(); }
    }
    else
    {
        ma.process (ain[0], ain[1], a[0], a[1], n);
        if (al.routing == Routing::Cascade) mb.process (a[0], a[1], b[0], b[1], n);
        else                                mb.process (bin[0], bin[1], b[0], b[1], n);
        const double sr = al.routing == Routing::Matrix ? -1.0 : 1.0;    // surround feed is anti-phase
        for (int s = 0; s < n; ++s)
        {
            const double ga = outA.next(), gb = outB.next();
            wl[s] = ga * a[0][s] + gb * b[0][s];
            wr[s] = ga * a[1][s] + sr * gb * b[1][s];
        }
        if (concert) dyn.process (wl, wr, n);
    }

    bool bad = false;
    for (int s = 0; s < n; ++s)
    {
        double x = wl[s], y = wr[s];
        if (concert)                                       // Spatial EQ sits between the dynamics and Out Width
        {
            const double gd = pmDry.next(), gw = pmWet.next();
            x = gw * x + gd * il2[s]; y = gw * y + gd * ir2[s];
            spatial.process (x, y);
        }
        const double m = 0.5 * (x + y) * wOutM.next(), d = 0.5 * (x - y) * wOutS.next();
        x = m + d; y = m - d;
        if (ambience)                                      // internal delayed dry path (DryDly, DryDlyMix)
        {
            const double gd = dlyDry.next(), gw = dlyWet.next(), t0 = dryT[0].next() - 1.0, t1 = dryT[1].next() - 1.0;
            double a0 = 0, b0 = 0;
            if (stage != Stage::Clear) { dry[0].write (il2[s]); dry[1].write (ir2[s]); a0 = dry[0].linear (t0); b0 = dry[1].linear (t1); }
            x = gw * x + gd * a0; y = gw * y + gd * b0;
        }
        const double g = wetG.next() * fadeR.next() * duckG.next(), dg = dryG.next();
        x *= g; y *= g;
        if (! std::isfinite (x) || ! std::isfinite (y) || std::abs (x) > 1e6 || std::abs (y) > 1e6) { bad = true; x = y = 0; }
        ol[s] = dg * l[s] + x; orr[s] = dg * r[s] + y;
        pol = std::max (pol, std::abs (ol[s])); por = std::max (por, std::abs (orr[s]));
    }
    for (auto& t : dryT) t.finish();
    if (bad)   // last line of defence: restart the tanks from silence without allocating
    {
        Sound s = cur; for (int i = 0; i < kNumParams; ++i) s.raw[i] = target[(size_t) i];
        activate (s); clearPos = 0; stage = Stage::Clear; fade = 0; fadeR.snap (0);
    }
    auto meter = [&] (std::atomic<float>& m, double p) { const float o = m.load (std::memory_order_relaxed) * (float) std::exp (-n / (0.3 * fs)); m.store (std::max (o, (float) p), std::memory_order_relaxed); };
    meter (meters.inL, pil); meter (meters.inR, pir); meter (meters.outL, pol); meter (meters.outR, por);
}
} // namespace a90
