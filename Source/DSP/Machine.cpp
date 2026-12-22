#include "Machine.h"

namespace a90
{
Machine::Machine()
    : hall (tuningConcertHall()), chamber (tuningChamber()), random (tuningRandomHall()), plate (tuningPlate()),
      ambience (tuningAmbience()), room (tuningRoom()), room2 (tuningRoom2()) {}

void Machine::attach (BlockType t, Arena& a, double sr)
{
    fs = sr; block = t; coef = 16.0 / (0.06 * 48000.0);
    tank = nullptr;
    switch (t)
    {
        case BlockType::None:            return;
        case BlockType::ConcertHall:     tank = &hall; break;
        case BlockType::RandomHall:      tank = &random; break;
        case BlockType::Plate:           tank = &plate; break;
        case BlockType::Ambience:        tank = &ambience; break;
        case BlockType::Chamber:
        case BlockType::SurroundChamber: tank = &chamber; break;
        case BlockType::Room:            tank = &room; break;
        case BlockType::Room2:           tank = &room2; break;
        case BlockType::Inverse:         tank = &inverse; break;
    }
    static constexpr double ms[2][4] { { 4.771, 3.595, 12.73, 9.307 }, { 5.113, 3.271, 11.91, 9.893 } };
    using T = BlockType;
    hasEcho  = t == T::Plate || t == T::Chamber || t == T::Room || t == T::Room2;
    hasDelay = t == T::Plate || t == T::RandomHall;
    hasRefl  = t == T::RandomHall || t == T::Plate || t == T::ConcertHall || t == T::Chamber || t == T::Inverse;
    reflAt   = t == T::Chamber || t == T::ConcertHall ? ReflAt::AfterCut : ReflAt::BeforeCut;
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 4; ++k) { diff[c][k].attach (a, (int) (0.013 * fs) + 8); diff[c][k].setLength (ms[c][k] * 0.001 * fs); }
        if (hasEcho) echo[c].attach (a, (int) (2.45 * fs));
        pre[c].attach (a, (int) (2.05 * fs));
        if (hasRefl) refl[c].attach (a, (int) (2.45 * fs));
        if (hasDelay) dly[c].attach (a, (int) (2.45 * fs));
        dlyT[c].reset(); shelfLp[c].reset();
        echoT[c].reset(); preT[c].reset(); reflT[c].reset(); cut[c].reset(); dc[c].prepare (fs); dc[c].reset(); dlyDc[c].prepare (fs); dlyDc[c].reset();
    }
    tank->attach (a, fs);
    snapNext = true;
}

void Machine::update (const double* raw, const float* beats, int base, const Context& cx, bool force)
{
    if (tank == nullptr) return;
    const double* m = raw + base; const float* bt = beats + base;
    auto time = [&] (int id, double master)      // samples
    {
        const double ms = bt[id] > 0 ? bt[id] * 60000.0 / cx.bpm + (cx.stored ? 2.0 * (m[id] - cx.stored[base + id]) : 0.0) : 2.0 * m[id];
        return ms * 0.01 * master * 0.001 * fs;
    };
    const bool single = block == BlockType::RandomHall || block == BlockType::Ambience || block == BlockType::Plate || block == BlockType::ConcertHall;
    inGoal = single ? 1.0 : scale::inLevel (m[mInLvl]);              // single algorithms: In Lvl is applied by Engine
    rvbGoal = single ? scale::stepLevel (raw[pRvbOutLvl]) : block == BlockType::Chamber ? scale::outLevel (m[mRvbOut]) : 1.0;
    diffGoal = 0.0072 * clampd (m[mDiffusion], 0.0, 100.0);
    const double hc = scale::highCutHz (m[mHighCut]);
    cutGoal = hc >= 0.49 * fs ? 1.0 : 1.0 - std::exp (-2 * kPi * hc / fs);
    for (int c = 0; c < 2; ++c)
    {
        if (hasEcho)
        {
            echoT[c].setTarget (std::floor (clampd (time (mEchoDlyL + c, m[mEchoMstrDly]), 1.0, echo[c].limit() - 4.0) + 0.5));
            fbkGoal[c] = scale::feedback (m[mEchoFbkL + c]) * clampd (m[mEchoMstrFbk] * 0.01, 0.0, 1.0);
        }
        if (hasDelay)
        {
            const int id = c ? pDlyR : pDlyL;
            const double ms = (beats[id] > 0 ? beats[id] * 60000.0 / cx.bpm + (cx.stored ? 2.0 * (raw[id] - cx.stored[id]) : 0.0) : 2.0 * raw[id]) * 0.01 * raw[pDlyMstrDly];
            dlyT[c].setTarget (std::floor (clampd (ms * 0.001 * fs, 1.0, dly[c].limit() - 4.0) + 0.5));
            dlyFbkGoal[c] = clampd (raw[c ? pDlyFbkR : pDlyFbkL] * 0.01, -1.0, 1.0) * 0.97 * clampd (raw[pDlyMstrFbk] * 0.01, 0.0, 1.0);
            dlyLvlGoal[c] = scale::level (raw[c ? pDlyLvlR : pDlyLvlL]) * clampd (raw[pDlyMstrLvl] * 0.01, 0.0, 1.0);
        }
        const double preMs = bt[mPreDelay] > 0 ? bt[mPreDelay] * 60000.0 / cx.bpm + (cx.stored ? scale::preDelayMs (m[mPreDelay] - cx.stored[base + mPreDelay]) : 0.0) : scale::preDelayMs (m[mPreDelay]);
        preT[c].setTarget (std::floor (clampd (preMs * 0.001 * fs + cx.extraPreDelayMs * 0.001 * fs, 1.0, pre[c].limit() - 4.0) + 0.5));
        if (hasRefl)
        {
            reflT[c].setTarget (std::floor (clampd (time (mReflDlyL + c, m[mReflMstrDly]), 1.0, refl[c].limit() - 4.0) + 0.5));
            reflGoal[c] = scale::level (m[mReflLvlL + c]) * clampd (m[mReflMstrLvl] * 0.01, 0.0, 1.0);
        }
    }
    TankParams t;
    t.size = scale::sizeMetres (clampd (m[mSize], 0.0, 144.0));
    t.midRt = scale::midRtSeconds (m[mMidRt], t.size, m[mLink] >= 0.5);
    t.lowMult = scale::lowMult (m[mLowRt]);
    t.xoverHz = scale::crossoverHz (m[mCrossover]);
    t.rtHcHz = scale::rtHcHz (m[mRtHC]);
    t.shape = clampd (m[mShape] / 255.0, 0.0, 1.0); t.spread = clampd (m[mSpread] / 255.0, 0.0, 1.0);
    t.spin = clampd (m[mSpin] / 50.0, 0.0, 1.0); t.range = clampd (m[mRange] / 31.0, 0.0, 1.0); t.rateHz = scale::rateHz (m[mRate]);
    if (block == BlockType::Ambience) { t.midRt = scale::decaySeconds (m[mMidRt]); t.lowMult = 1.0; t.xoverHz = 500; t.rtHcHz = 7000; }
    t.wanderMs = 0.2 * raw[pWander]; t.attack = raw[pAttack] * 0.01; t.definition = clampd (raw[pDef] * 0.01, 0.0, 0.99);
    t.depth = raw[pDepth] * 0.01; t.chorus = raw[pChorus] * 0.02; t.diffusion = m[mDiffusion] * 0.01;
    shelfGoal = scale::stepLevel (raw[pShelf]); shelfHzGoal = scale::rtHcHz (m[mRtHC]);
    t.lowSlopeDb = 3.0 * (m[mLowSlope] - 16.0); t.midSlopeDb = 3.0 * (m[mMidSlope] - 16.0);
    t.durationMs = scale::durationMs (clampd (m[mDuration], 0.0, 112.0));
    t.modScale = cx.modDepth; t.decayLevel = block == BlockType::Ambience ? scale::stepLevel (raw[pDecayLvl]) : 1.0;
    t.infinite = cx.freeze || ((block == BlockType::Room2 || block == BlockType::Room) && m[mInfinite] >= 0.5);
    if (force || ! (t == last)) { last = t; tank->update (t); }
    if (snapNext)
    {
        inG.snap (inGoal); rvbG.snap (rvbGoal); diffG.snap (diffGoal); shelfG.snap (shelfGoal);
        for (int c = 0; c < 2; ++c) { echoG[c].snap (fbkGoal[c]); reflG[c].snap (reflGoal[c]); dlyFbk[c].snap (dlyFbkGoal[c]); dlyLvl[c].snap (dlyLvlGoal[c]); shelfLp[c].setHz (shelfHzGoal, fs); cut[c].a = cutGoal; }
        snapNext = false;
    }
}

void Machine::process (const double* il, const double* ir, double* ol, double* orr, int n)
{
    if (tank == nullptr) { std::fill (ol, ol + n, 0.0); std::fill (orr, orr + n, 0.0); return; }
    constexpr int kMaxSeg = 128;      // Engine::kMaxCtl
    double tl[kMaxSeg] {}, tr[kMaxSeg] {}, rf[2][kMaxSeg];
    const double* in[2] { il, ir }; double* tin[2] { tl, tr }; double* out[2] { ol, orr };
    inG.to (inGoal, n); rvbG.to (rvbGoal, n); diffG.to (diffGoal, n); shelfG.to (shelfGoal, n);
    const double shelfA = shelfHzGoal >= 0.49 * fs ? 1.0 : 1.0 - std::exp (-2 * kPi * shelfHzGoal / fs);
    for (int c = 0; c < 2; ++c)
    {
        for (auto& a : diff[c]) a.advance (n, 1.0, 0.0);
        echoG[c].to (fbkGoal[c], n); reflG[c].to (reflGoal[c], n);
        cut[c].a += (cutGoal - cut[c].a) * std::min (1.0, n / (0.01 * fs));
        if (hasEcho) echoT[c].advance (n, coef, 0.0, echo[c].limit() - 4.0);
        preT[c].advance (n, coef, 0.0, pre[c].limit() - 4.0);
        if (hasDelay) { dlyT[c].advance (n, coef, 0.0, dly[c].limit() - 4.0); dlyFbk[c].to (dlyFbkGoal[c], n); dlyLvl[c].to (dlyLvlGoal[c], n); }
        shelfLp[c].a += (shelfA - shelfLp[c].a) * std::min (1.0, n / (0.01 * fs));
        if (hasRefl) reflT[c].advance (n, coef, 0.0, refl[c].limit() - 4.0);
    }
    for (int s = 0; s < n; ++s)
    {
        const double g = inG.next(), dg = diffG.next();
        for (int c = 0; c < 2; ++c)
        {
            double x = in[c][s] * g;
            if (hasEcho)
            {
                const double d = echoT[c].next() - 1.0;
                x += echoG[c].next() * (echoT[c].fractional() ? echo[c].cubic (d) : echo[c].at ((int) d));
            }
            const double undiffused = x;
            x = diff[c][0].process (x, dg); x = diff[c][1].process (x, dg);
            x = diff[c][2].process (x, dg * 0.84); x = diff[c][3].process (x, dg * 0.84);
            if (hasEcho) echo[c].write (dc[c].process (x));
            pre[c].write (x);
            const double pd = preT[c].next() - 1.0;
            const double p = preT[c].fractional() ? pre[c].cubic (pd) : pre[c].at ((int) pd);
            tin[c][s] = p;
            double side = 0;
            if (hasRefl)
            {
                refl[c].write (block == BlockType::Inverse ? p : block == BlockType::ConcertHall ? undiffused : x);
                const double rd = reflT[c].next() - 1.0;
                side = reflG[c].next() * (reflT[c].fractional() ? refl[c].cubic (rd) : refl[c].at ((int) rd));
            }
            if (hasDelay)
            {
                const double d = dlyT[c].next() - 1.0, y = dlyT[c].fractional() ? dly[c].cubic (d) : dly[c].at ((int) d);
                dly[c].write (dlyDc[c].process ((block == BlockType::Plate ? undiffused : x) + dlyFbk[c].next() * y));
                side += dlyLvl[c].next() * y;
            }
            rf[c][s] = side;
        }
    }
    tank->process (tl, tr, ol, orr, n);
    for (int s = 0; s < n; ++s)
    {
        const double rg = rvbG.next(), sg = shelfG.next();
        for (int c = 0; c < 2; ++c)
        {
            double y = out[c][s] * rg;
            if (reflAt == ReflAt::BeforeCut) y += rf[c][s];
            if (block == BlockType::RandomHall) y = shelfLp[c].process (y) + sg * y;
            y = cut[c].process (y);
            if (reflAt == ReflAt::AfterCut) y += rf[c][s];
            out[c][s] = y;
        }
        if (block == BlockType::SurroundChamber) ol[s] = orr[s] = 0.70710678 * (ol[s] + orr[s]);
    }
    for (int c = 0; c < 2; ++c)
    {
        for (auto& a : diff[c]) a.finish();
        echoT[c].finish(); preT[c].finish(); reflT[c].finish(); dlyT[c].finish();
    }
}
} // namespace a90
