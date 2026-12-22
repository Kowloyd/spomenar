#include "Parameters.h"
#include <cstdio>
#include <initializer_list>

namespace a90
{
namespace
{
std::array<ParamInfo, kNumParams> build()
{
    std::array<ParamInfo, kNumParams> t;
    using O = Origin;
    auto set = [&] (int i, const char* id, const char* name, const char* row, int max, double def,
                    bool stepped = false, bool tempo = false, O o = O::Documented)
    { t[(size_t) i] = { id, name, row, max, 0, def, stepped, tempo, o }; };

    set (pMix, "Mix", "Mix", "Controls", 100, 30);
    set (pInRouting, "InRouting", "In Routing", "Controls", 2, 2, true);
    set (pLfo1Rate, "LFO1.Rate", "LFO1 Rate", "LFO1", 1000, 60, false, true);
    set (pLfo1Shape, "LFO1.Shape", "LFO1 Shape", "LFO1", 6, 0, true);
    set (pLfo1PWidth, "LFO1.PWidth", "LFO1 P Width", "LFO1", 98, 49);
    set (pLfo1Depth, "LFO1.Depth", "LFO1 Depth", "LFO1", 100, 100);
    set (pLfo2Rate, "LFO2.Rate", "LFO2 Rate", "LFO2", 1000, 100, false, true);
    set (pLfo2Shape, "LFO2.Shape", "LFO2 Shape", "LFO2", 6, 0, true);
    set (pLfo2PWidth, "LFO2.PWidth", "LFO2 P Width", "LFO2", 98, 49);
    set (pLfo2Depth, "LFO2.Depth", "LFO2 Depth", "LFO2", 100, 100);
    set (pEnvL, "Follow.EnvL", "Env L", "Follow", 500, 85);
    set (pEnvR, "Follow.EnvR", "Env R", "Follow", 500, 85);
    set (pEnvLR, "Follow.EnvLR", "Env L+R", "Follow", 500, 85);
    set (pArAttack, "AR.Attack", "AR Attack", "AR Env", 500, 28);
    set (pArRelease, "AR.Release", "AR Release", "AR Env", 500, 113);
    set (pArMode, "AR.Mode", "AR Mode", "AR Env", 3, 0, true);
    set (pSw1Mode, "Sw1.Mode", "Sw 1 Mode", "Sw 1", 2, 0, true);
    set (pSw1Rate, "Sw1.Rate", "Sw 1 Rate", "Sw 1", 1000, 194, false, true);
    set (pSw1PWidth, "Sw1.PWidth", "Sw 1 P Width", "Sw 1", 98, 49);
    set (pSw2Mode, "Sw2.Mode", "Sw 2 Mode", "Sw 2", 2, 0, true);
    set (pSw2Rate, "Sw2.Rate", "Sw 2 Rate", "Sw 2", 1000, 194, false, true);
    set (pSw2PWidth, "Sw2.PWidth", "Sw 2 P Width", "Sw 2", 98, 49);
    set (pModDelay, "ModDelay.DlyTime", "Mod DlyTime", "Mod Delay", 250, 0, false, true);

    auto src = [&] (int i, const char* id, const char* name, const char* row, const char* def)
    { set (i, id, name, row, (int) kNumSources - 1, sourceIndex (def), true, false, O::NamedOnly); };
    auto num = [&] (int i, const char* id, const char* name, const char* row, int max, double def, bool tempo = false, int min = 0)
    { set (i, id, name, row, max, def, false, tempo, O::NamedOnly); t[(size_t) i].min = min; };
    src (pArTSrc, "AR.TSrc", "AR T Src", "AR Env", "MonoLvl");          num (pArTLvl, "AR.TLvl", "AR T Lvl", "AR Env", 127, 70);
    src (pSw1TSrc, "Sw1.TSrc", "Sw 1 T Src", "Sw 1", "On");             num (pSw1TLvl, "Sw1.TLvl", "Sw 1 T Lvl", "Sw 1", 127, 64);
    src (pSw2TSrc, "Sw2.TSrc", "Sw 2 T Src", "Sw 2", "On");             num (pSw2TLvl, "Sw2.TLvl", "Sw 2 T Lvl", "Sw 2", 127, 64);
    src (pLatchSrc, "Latch.Src", "Latch Src", "Latch", "Foot1");
    num (pLatchHigh, "Latch.High", "Latch High", "Latch", 127, 64);     num (pLatchLow, "Latch.Low", "Latch Low", "Latch", 127, 0);
    src (pModDlySrc, "ModDelay.Src", "Mod Dly Src", "Mod Delay", "LFO1");
    src (pShSrc, "SHold.Src", "S&H Src", "S&Hold", "Sine1");            src (pShTrig, "SHold.Trig", "S&H Trigger", "S&Hold", "MonoLvl");
    num (pShTLvl, "SHold.TLvl", "S&H T Lvl", "S&Hold", 127, 90);

    num (pInLvl, "InLvl", "In Lvl", "Controls:A", 80, 74);              num (pRvbOutLvl, "RvbOutLvl", "RvbOutLvl", "Controls:A", 25, 25);
    num (pInWidth, "InWidth", "In Width", "Controls:A", 360, 45, false, -360);
    num (pOutWidth, "OutWidth", "Out Width", "Controls:A", 360, 45, false, -360);
    num (pShelf, "Shelf", "Shelf", "Time:A", 25, 13);                   num (pDecayLvl, "DecayLvl", "Decay Lvl", "Time:A", 25, 25);
    num (pDryDly, "DryDly", "DryDly", "Time:A", 465, 0, true);          num (pDryDlyMix, "DryDlyMix", "DryDlyMix", "Time:A", 100, 0);
    num (pAttack, "Attack", "Attack", "Design:A", 100, 80);             num (pDef, "Def", "Def", "Design:A", 99, 0);
    num (pDepth, "Depth", "Depth", "Design:A", 100, 40);                num (pChorus, "Chorus", "Chorus", "Design:A", 50, 18);
    num (pWander, "Wander", "Wander", "Design:A", 100, 40);
    num (pDlyMstrDly, "Delay.MstrDly", "Dly Mstr", "Delay:A", 200, 100); num (pDlyMstrLvl, "Delay.MstrLvl", "Dly MstrLvl", "Delay:A", 100, 100);
    num (pDlyMstrFbk, "Delay.MstrFbk", "Dly MstrFbk", "Delay:A", 100, 100);
    num (pDlyL, "Delay.DlyL", "Delay L", "Delay:A", 600, 0, true);        num (pDlyLvlL, "Delay.LvlL", "Dly Lvl L", "Delay:A", 15, 0);
    num (pDlyFbkL, "Delay.FbkL", "Dly Fbk L", "Delay:A", 100, 0, false, -100);
    num (pDlyR, "Delay.DlyR", "Delay R", "Delay:A", 600, 0, true);        num (pDlyLvlR, "Delay.LvlR", "Dly Lvl R", "Delay:A", 15, 0);
    num (pDlyFbkR, "Delay.FbkR", "Dly Fbk R", "Delay:A", 100, 0, false, -100);
    num (pCompRatio, "Comp.Ratio", "Comp Ratio", "Compress", 20, 0);         num (pCompThresh, "Comp.Thresh", "Comp Thresh", "Compress", 60, 50);
    num (pCompGain, "Comp.Gain", "Comp Gain", "Compress", 36, 12);           num (pCompLook, "Comp.LookAhead", "LookAhead", "Compress", 100, 10);
    num (pCompAttack, "Comp.Attack", "Comp Attack", "Compress", 100, 20);    num (pCompRelease, "Comp.Release", "Comp Release", "Compress", 100, 60);
    num (pExpRatio, "Exp.Ratio", "Exp Ratio", "Expand", 20, 0);         num (pExpThresh, "Exp.Thresh", "Exp Thresh", "Expand", 60, 10);
    num (pExpGain, "Exp.Gain", "Exp Gain", "Expand", 80, 40);
    num (pSpPremix, "SpEQ.Premix", "SpEQ Premix", "Spatial EQ", 100, 100);   num (pSpCrossover, "SpEQ.Crossover", "SpEQ X-over", "Spatial EQ", 60, 24);
    num (pSpGain, "SpEQ.Gain", "SpEQ Gain", "Spatial EQ", 60, 0, false, -60); num (pSpBass, "SpEQ.BassBoost", "BassBoost", "Spatial EQ", 12, 0, false, -12);

    set (pAdjust, "Adjust", "ADJUST", "Custom", 100, 50);
    set (pCustom1, "Custom1", "Custom 1", "Custom", 100, 50);
    set (pCustom2, "Custom2", "Custom 2", "Custom", 100, 50);
    set (pCustom3, "Custom3", "Custom 3", "Custom", 100, 50);
    set (pCustom4, "Custom4", "Custom 4", "Custom", 100, 50);
    set (pTempo, "Tempo", "Tempo", "Tempo", 400, 120, true); t[pTempo].min = 40;

    set (pXFreeze, "X.Freeze", "Freeze", "Extended", 1, 0, true, false, O::Extension);
    set (pXPreDelay, "X.PreDelay", "Extra Pre Delay", "Extended", 1000, 0, false, false, O::Extension);
    set (pXWidth, "X.Width", "Wet Width", "Extended", 200, 100, false, false, O::Extension);
    set (pXModDepth, "X.ModDepth", "Mod Depth", "Extended", 400, 100, false, false, O::Extension);
    set (pXDuck, "X.Duck", "Ducking", "Extended", 24, 0, false, false, O::Extension);

    for (int b = 0; b < 2; ++b)
    {
        const std::string pre = b ? "B." : "A.";
        auto m = [&] (int i, const char* id, const char* name, const char* row, int max, double def, bool stepped = false, bool tempo = false)
        { t[(size_t) (pMachineA + b * kNumMachineParams + i)] = { pre + id, pre.substr (0, 1) + " " + name, std::string (row) + ":" + pre[0], max, 0, def, stepped, tempo, O::Documented }; };
        m (mInLvl, "InLvl", "In Lvl", "Controls", 15, 9.262);           // 0 dB
        m (mOutLvl, "OutLvl", "Out Lvl", "Controls", 15, 15);
        m (mLowRt, "LowRt", "Low Rt", "Time", 9, 5);
        m (mMidRt, "MidRt", "Mid Rt", "Time", 63, 26);
        m (mCrossover, "Crossover", "Crossover", "Time", 60, 25);
        m (mRtHC, "RtHC", "Rt HC", "Time", 48, 36);
        m (mPreDelay, "PreDelay", "Pre Delay", "Time", 465, 10, false, true);
        m (mInfinite, "Infinite", "Infinite", "Time", 1, 0, true);
        m (mSize, "Size", "Size", "Design", 144, 60);
        m (mDiffusion, "Diffusion", "Diffusion", "Design", 100, 80);
        m (mShape, "Shape", "Shape", "Design", 255, 70);
        m (mSpread, "Spread", "Spread", "Design", 255, 80);
        m (mSpin, "Spin", "Spin", "Design", 50, 24);
        m (mLink, "Link", "Link", "Design", 1, 0, true);
        m (mHighCut, "HighCut", "High Cut", "Design", 15, 13.3);
        m (mRvbOut, "RvbOut", "Rvb Out", "Design", 15, 15);
        m (mRange, "Range", "Range", "Design", 31, 12);
        m (mRate, "Rate", "Rate", "Design", 5, 2);
        m (mEchoMstrDly, "Echo.MstrDly", "Echo Mstr Dly", "Echo", 200, 100);
        m (mEchoDlyL, "Echo.DlyL", "Echo Dly L", "Echo", 600, 0, false, true);
        m (mEchoDlyR, "Echo.DlyR", "Echo Dly R", "Echo", 600, 0, false, true);
        m (mEchoMstrFbk, "Echo.MstrFbk", "Echo Mstr Fbk", "Echo", 100, 100);
        m (mEchoFbkL, "Echo.FbkL", "Echo Fbk L", "Echo", 30, 15);
        m (mEchoFbkR, "Echo.FbkR", "Echo Fbk R", "Echo", 30, 15);
        m (mReflMstrDly, "Reflect.MstrDly", "Refl Mstr Dly", "Reflect", 200, 100);
        m (mReflMstrLvl, "Reflect.MstrLvl", "Refl Mstr Lvl", "Reflect", 100, 100);
        m (mReflDlyL, "Reflect.DlyL", "Refl Dly L", "Reflect", 600, 10, false, true);
        m (mReflDlyR, "Reflect.DlyR", "Refl Dly R", "Reflect", 600, 14, false, true);
        m (mReflLvlL, "Reflect.LvlL", "Refl Lvl L", "Reflect", 15, 0);
        m (mReflLvlR, "Reflect.LvlR", "Refl Lvl R", "Reflect", 15, 0);
        m (mLowSlope, "LowSlope", "Low Slope", "Time", 32, 16);
        m (mMidSlope, "MidSlope", "Mid Slope", "Time", 32, 16);
        m (mDuration, "Duration", "Duration", "Design", 112, 25);
    }
    return t;
}

// Parameter order inside each documented block (Param # list of the MIDI document).
const std::vector<int> kChamber { mSize, mSpin, mRtHC, mLowRt, mCrossover, mMidRt, mDiffusion, mPreDelay, mSpread, mShape, mLink, mRvbOut,
    mEchoDlyL, mEchoDlyR, mEchoFbkL, mEchoFbkR, mReflDlyL, mReflDlyR, mReflLvlL, mReflLvlR, mInLvl, mEchoMstrDly, mEchoMstrFbk, mReflMstrLvl, mReflMstrDly };
const std::vector<int> kRoom2 { mSpin, mSize, mRange, mRate, mRtHC, mLowRt, mCrossover, mMidRt, mDiffusion, mPreDelay, mSpread, mShape, mLink,
    mEchoDlyL, mEchoDlyR, mEchoFbkL, mEchoFbkR, mInfinite, mInLvl, mEchoMstrDly, mEchoMstrFbk };
const std::vector<int> kInverse { mLowSlope, mMidSlope, mCrossover, mRtHC, mPreDelay, mReflDlyL, mReflDlyR, mReflLvlL, mReflLvlR, mDuration, mDiffusion, -1,
    mShape, mInLvl, mReflMstrLvl, mReflMstrDly };
const std::vector<int> kSurround { mSize, mSpin, mRtHC, mLowRt, mCrossover, mMidRt, mDiffusion, mPreDelay, mSpread, mShape, mLink, mInLvl };

const std::vector<int>& blockOrder (BlockType b)
{
    switch (b)
    {
        case BlockType::Room:
        case BlockType::Room2:           return kRoom2;
        case BlockType::Inverse:         return kInverse;
        case BlockType::SurroundChamber: return kSurround;
        default:                         return kChamber;
    }
}
std::array<std::vector<int>, kNumAlgorithms> buildLists()
{
    std::array<std::vector<int>, kNumAlgorithms> out;
    for (int i = 0; i < kNumAlgorithms; ++i)
    {
        const auto& al = algorithmTable()[(size_t) i]; auto& v = out[(size_t) i];
        auto add = [&] (std::initializer_list<int> l) { v.insert (v.end(), l); };
        for (int k = pMix; k <= pModDelay; ++k) v.push_back (k);
        const std::initializer_list<int> reflect { A (mReflMstrDly), A (mReflMstrLvl), A (mReflDlyL), A (mReflLvlL), A (mReflDlyR), A (mReflLvlR) };
        const std::initializer_list<int> delay { pDlyMstrDly, pDlyMstrLvl, pDlyMstrFbk, pDlyL, pDlyLvlL, pDlyFbkL, pDlyR, pDlyLvlR, pDlyFbkR };
        switch (al.a)      // edit matrices of the User Guide, pages 3-3 to 3-6
        {
            case BlockType::RandomHall:
                add ({ pInLvl, pRvbOutLvl, pOutWidth, A (mLowRt), A (mMidRt), A (mCrossover), A (mRtHC), A (mPreDelay), pShelf,
                       A (mSize), A (mDiffusion), A (mShape), A (mSpread), A (mSpin), pWander, A (mLink), A (mHighCut) });
                add (reflect); add (delay); break;
            case BlockType::Ambience:
                add ({ pInLvl, pInWidth, pRvbOutLvl, pOutWidth, A (mMidRt), pDecayLvl, A (mPreDelay), pDryDly, pDryDlyMix,
                       A (mSize), A (mDiffusion), A (mSpin), pWander, A (mHighCut) }); break;
            case BlockType::Plate:
                add ({ pInLvl, pInWidth, pRvbOutLvl, pOutWidth, A (mLowRt), A (mMidRt), A (mCrossover), A (mRtHC), A (mPreDelay),
                       A (mSize), A (mDiffusion), pAttack, A (mSpread), A (mSpin), A (mLink), A (mHighCut) });
                add (reflect); add ({ A (mEchoMstrDly), A (mEchoMstrFbk), A (mEchoDlyL), A (mEchoFbkL), A (mEchoDlyR), A (mEchoFbkR) }); add (delay); break;
            case BlockType::ConcertHall:
                add ({ pInLvl, pInWidth, pRvbOutLvl, pOutWidth, A (mLowRt), A (mMidRt), A (mCrossover), A (mRtHC), A (mPreDelay),
                       A (mSize), A (mDiffusion), A (mShape), A (mSpread), pDef, pDepth, A (mSpin), pChorus, A (mLink), A (mHighCut) });
                add (reflect); for (int k = pCompRatio; k <= pSpBass; ++k) v.push_back (k); break;
            default:                                                          // Chamber/Room and the Dual Rvb algorithms
                add ({ -1, -1, A (mOutLvl), B (mOutLvl), pInRouting, A (mHighCut), B (mHighCut) });   // 16h, 17h: not active
                for (int m : blockOrder (al.a)) v.push_back (m < 0 ? -1 : A (m));
                for (int m : blockOrder (al.b)) v.push_back (m < 0 ? -1 : B (m));
                break;
        }
        for (int k = pArTSrc; k <= pShTLvl; ++k) v.push_back (k);
        for (int k = pAdjust; k <= pXDuck; ++k) v.push_back (k);
    }
    return out;
}
}

const std::array<ParamInfo, kNumParams>& paramTable() { static const auto t = build(); return t; }
int findParam (std::string_view id)
{
    for (int i = 0; i < kNumParams; ++i) if (paramTable()[(size_t) i].id == id) return i;
    return -1;
}
const std::array<AlgorithmInfo, kNumAlgorithms>& algorithmTable()
{
    using R = Routing; using T = BlockType;
    static const std::array<AlgorithmInfo, kNumAlgorithms> t { {
        { 0, "Random Hall", "RHall", R::Single, T::RandomHall, T::None, true },
        { 1, "Ambience", "Ambi", R::Single, T::Ambience, T::None, true },
        { 2, "Rich Plate", "Plate", R::Single, T::Plate, T::None, true },
        { 3, "Concert Hall", "CHall", R::Single, T::ConcertHall, T::None, true },
        { 4, "Chamber/Room", "Chmb/Rm", R::Split, T::Chamber, T::Room, true },
        { 5, "Chamber/Chamber", "Chmb/Chmb", R::Split, T::Chamber, T::Chamber, false },
        { 6, "Chamber>Room2", "Chmb>Rm2", R::Cascade, T::Chamber, T::Room2, false },
        { 7, "Chamber/Inverse", "Chmb/Inv", R::Split, T::Chamber, T::Inverse, false },
        { 8, "Inverse/Inverse", "Inv/Inv", R::Split, T::Inverse, T::Inverse, false },
        { 9, "Inverse/Room2", "Inv/Rm2", R::Split, T::Inverse, T::Room2, false },
        { 10, "Room2/Room2", "Rm2/Rm2", R::Split, T::Room2, T::Room2, false },
        { 11, "Inverse>Chamber", "Inv>Chmb", R::Cascade, T::Inverse, T::Chamber, false },
        { 12, "Room2>Chamber", "Rm2>Chmb", R::Cascade, T::Room2, T::Chamber, false },
        { 13, "Inverse>Room2", "Inv>Rm2", R::Cascade, T::Inverse, T::Room2, false },
        { 14, "Matrix Chamber", "MatrixChmb", R::Matrix, T::Chamber, T::SurroundChamber, false } } };
    return t;
}
const std::vector<int>& algorithmParams (int a)
{
    static const auto lists = buildLists();
    return lists[(size_t) std::clamp (a, 0, kNumAlgorithms - 1)];
}
bool algorithmHasParam (int a, int p) { const auto& v = algorithmParams (a); return std::find (v.begin(), v.end(), p) != v.end(); }
int algorithmParamMax (int a, int p)
{
    const auto& al = algorithmTable()[(size_t) a];
    if ((al.a == BlockType::Inverse && (p == A (mReflDlyL) || p == A (mReflDlyR)))
     || (al.b == BlockType::Inverse && (p == B (mReflDlyL) || p == B (mReflDlyR)))) return 400;
    return paramTable()[(size_t) p].max;
}

namespace scale
{
namespace { double steps (double r, double top, double bottom, double n) { return r <= 0 ? 0.0 : std::min (r, 1.0) * dbToGain (lerp (bottom, top, (std::max (r, 1.0) - 1.0) / (n - 1.0))); } }
double level (double r)       { return r <= 0 ? 0.0 : std::min (r, 1.0) * dbToGain (r >= 5 ? -3.0 * (15.0 - r) : -30.0 - 13.75 * (5.0 - std::max (r, 1.0))); }
double outLevel (double r)    { return steps (r, 0.0, -24.0, 15.0); }
double inLevel (double r)     { return steps (r, 5.0, -7.2, 15.0); }
double inLevelDb (double r)   { return steps (r, 6.0, -73.0, 80.0); }
double stepLevel (double r)   { return steps (r, 0.0, -24.0, 25.0); }
double decaySeconds (double r){ return 0.05 * std::pow (200.0, r / 63.0); }
double preDelayMs (double r)  { return r * 1000.0 / 465.0; }
double highCutHz (double r)   { return r >= 14.999 ? 1e6 : 100.0 * std::pow (200.0, r / 15.0); }
double rtHcHz (double r)      { return r >= 47.999 ? 1e6 : 100.0 * std::pow (200.0, r / 48.0); }
double crossoverHz (double r) { return 50.0 * std::pow (2.0, r / 7.5); }
double sizeMetres (double r)  { return 4.0 + 0.5 * r; }
double lowMult (double r)
{
    static constexpr double t[] { 0.2, 0.4, 0.6, 0.8, 1.0, 1.2, 1.5, 2.0, 3.0, 4.0, 4.0 };
    const int i = (int) clampd (r, 0.0, 9.0);
    return lerp (t[i], t[i + 1], clampd (r, 0.0, 9.0) - i);
}
double midRtSeconds (double r, double size, bool link)
{   // 0.292 s .. 32.49 s are the two end points quoted in the preset documentation.
    const double t = 0.292 * std::pow (32.49 / 0.292, r / 63.0);
    return clampd (link ? t * size / kRefSize : t, 0.02, 70.0);
}
double midRtRaw (double s, double size, bool link)
{ return clampd (63.0 * std::log ((link ? s * kRefSize / size : s) / 0.292) / std::log (32.49 / 0.292), 0.0, 63.0); }
double lfoHz (double r)      { return 0.01 * r; }
double envSeconds (double r) { return std::max (0.001, 10.0 * r * r / 250000.0); }
double feedback (double r)   { return clampd ((r - 15.0) / 15.0, -1.0, 1.0) * 0.97; }
double durationMs (double r) { return 20.0 + 980.0 * r / 112.0; }
double rateHz (double r)     { return 0.1 * std::pow (2.0, r); }
}

std::string paramName (int p, int alg)
{
    if (p == A (mMidRt) && alg >= 0 && algorithmTable()[(size_t) alg].a == BlockType::Ambience) return "A Decay";
    return paramTable()[(size_t) p].name;
}
std::string paramText (int p, double r, const double* all, int alg)
{
    char b[48]; auto f = [&] (const char* fmt, double v) { std::snprintf (b, sizeof b, fmt, v); return std::string (b); };
    auto hz = [&] (double v) { return v > 1e5 ? std::string ("Flat") : v >= 1000 ? f ("%.2f kHz", v / 1000) : f ("%.0f Hz", v); };
    auto gain = [&] (double g) { const double d = 20.0 * std::log10 (std::max (g, 1e-7)); return g <= 0 ? std::string ("Off") : f ("%.1f dB", std::abs (d) < 0.05 ? 0.0 : d); };
    static const char* shapes[] { "Sine", "Cosine", "Square", "Sawtooth", "Pulse", "Triangle", "Random" };
    static const char* arModes[] { "Off", "One Shot", "Retrigger", "Repeat" };
    static const char* swModes[] { "Off", "Switch", "Ramp" };
    static const char* routes[] { "Mono Split / Left", "RevMono / Right", "Stereo" };
    switch (p)
    {
        case pMix: case pLfo1Depth: case pLfo2Depth: case pXWidth: case pXModDepth:
        case pAdjust: case pCustom1: case pCustom2: case pCustom3: case pCustom4: return f ("%.0f %%", r);
        case pLfo1Rate: case pLfo2Rate: case pSw1Rate: case pSw2Rate: return f ("%.2f Hz", scale::lfoHz (r));
        case pLfo1Shape: case pLfo2Shape: return shapes[std::clamp ((int) (r + 0.5), 0, 6)];
        case pLfo1PWidth: case pLfo2PWidth: case pSw1PWidth: case pSw2PWidth: return f ("%.0f %%", r + 1);
        case pEnvL: case pEnvR: case pEnvLR: case pArAttack: case pArRelease: return f ("%.3f s", scale::envSeconds (r));
        case pArMode: return arModes[std::clamp ((int) (r + 0.5), 0, 3)];
        case pSw1Mode: case pSw2Mode: return swModes[std::clamp ((int) (r + 0.5), 0, 2)];
        case pModDelay: return f ("%.2f s", r * 0.02);
        case pInRouting: return routes[std::clamp ((int) (r + 0.5), 0, 2)];
        case pInWidth: case pOutWidth: return f ("%.0f deg", r);
        case pInLvl: return gain (scale::inLevelDb (r));
        case pRvbOutLvl: case pShelf: case pDecayLvl: return gain (scale::stepLevel (r));
        case pDryDly: return f ("%.0f ms", scale::preDelayMs (r));
        case pDlyL: case pDlyR: return f ("%.0f ms", r * 2);
        case pDlyLvlL: case pDlyLvlR: return gain (scale::level (r));
        case pDlyFbkL: case pDlyFbkR: return f ("%+.0f %%", r);
        case pDryDlyMix: case pSpPremix: case pAttack: case pDef: case pDepth: case pDlyMstrDly: case pDlyMstrLvl: case pDlyMstrFbk: return f ("%.0f %%", r);
        case pWander: return f ("%.1f ms", r * 0.2);
        case pCompLook: return f ("%.1f ms", r * 0.1);
        case pCompAttack: return f ("%.1f ms", 0.1 * std::pow (1000.0, r * 0.01));
        case pCompRelease: return f ("%.0f ms", 10.0 * std::pow (200.0, r * 0.01));
        case pCompGain: case pXDuck: return f ("%.1f dB", r);
        case pExpGain: return f ("%.1f dB", r > 0 ? -r : 0.0);
        case pSpGain: return f ("%+.1f dB", r * 0.1);
        case pSpBass: return f ("%+.1f dB", r);
        case pSpCrossover: return hz (scale::crossoverHz (r));
        case pArTSrc: case pSw1TSrc: case pSw2TSrc: case pLatchSrc: case pModDlySrc: case pShSrc: case pShTrig: return sourceName ((int) (r + 0.5));
        case pCompThresh: case pExpThresh: return f ("%.0f dB", r - 60);
        case pCompRatio: case pExpRatio: return f ("%.1f:1", 1 + r * 0.5);
        case pTempo: return f ("%.1f BPM", std::max (40.0, r));
        case pXFreeze: return r >= 0.5 ? "On" : "Off";
        case pXPreDelay: return f ("%.0f ms", r);
        default: break;
    }
    const bool isB = p >= pMachineB; const int base = isB ? pMachineB : pMachineA;
    switch (p - base)
    {
        case mInLvl: return gain (scale::inLevel (r));
        case mOutLvl: case mRvbOut: return gain (scale::outLevel (r));
        case mReflLvlL: case mReflLvlR: return gain (scale::level (r));
        case mLowRt: return f ("%.2f x", scale::lowMult (r));
        case mMidRt: if (alg >= 0 && ! isB && algorithmTable()[(size_t) alg].a == BlockType::Ambience) return f ("%.2f s", scale::decaySeconds (r));
            return f ("%.2f s", scale::midRtSeconds (r, all ? scale::sizeMetres (all[base + mSize]) : kRefSize, all && all[base + mLink] >= 0.5));
        case mCrossover: return hz (scale::crossoverHz (r));
        case mRtHC: return hz (scale::rtHcHz (r));
        case mHighCut: return hz (scale::highCutHz (r));
        case mPreDelay: return f ("%.0f ms", scale::preDelayMs (r));
        case mEchoDlyL: case mEchoDlyR: case mReflDlyL: case mReflDlyR: return f ("%.0f ms", r * 2);
        case mSize: return f ("%.1f m", scale::sizeMetres (r));
        case mInfinite: case mLink: return r >= 0.5 ? "On" : "Off";
        case mRate: return f ("%.1f Hz", scale::rateHz (r));
        case mEchoFbkL: case mEchoFbkR: return f ("%+.0f %%", 100 * scale::feedback (r));
        case mLowSlope: case mMidSlope: return f ("%+.1f", r - 16);
        case mDuration: return f ("%.0f ms", scale::durationMs (r));
        case mEchoMstrDly: case mEchoMstrFbk: case mReflMstrDly: case mReflMstrLvl: case mDiffusion: return f ("%.0f %%", r);
        default: return f ("%.0f", r);
    }
}
} // namespace a90
