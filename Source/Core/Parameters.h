// Parameter identifiers, documented integer ranges and algorithm definitions.
#pragma once
#include "../DSP/Tank.h"
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace a90
{
// Parameters of one reverb machine (each algorithm has machine A and, for duals, B).
enum M : int
{
    mInLvl, mOutLvl, mLowRt, mMidRt, mCrossover, mRtHC, mPreDelay, mInfinite,
    mSize, mDiffusion, mShape, mSpread, mSpin, mLink, mHighCut, mRvbOut, mRange, mRate,
    mEchoMstrDly, mEchoDlyL, mEchoDlyR, mEchoMstrFbk, mEchoFbkL, mEchoFbkR,
    mReflMstrDly, mReflMstrLvl, mReflDlyL, mReflDlyR, mReflLvlL, mReflLvlR,
    mLowSlope, mMidSlope, mDuration, kNumMachineParams
};

enum P : int
{
    pMix, pLfo1Rate, pLfo1Shape, pLfo1PWidth, pLfo1Depth, pLfo2Rate, pLfo2Shape, pLfo2PWidth, pLfo2Depth,
    pEnvL, pEnvR, pEnvLR, pArAttack, pArRelease, pArMode, pSw1Mode, pSw1Rate, pSw1PWidth,
    pSw2Mode, pSw2Rate, pSw2PWidth, pModDelay, pInRouting,
    // Modulation set-up described in the User Guide; not patch destinations.
    pArTSrc, pArTLvl, pSw1TSrc, pSw1TLvl, pSw2TSrc, pSw2TLvl, pLatchSrc, pLatchHigh, pLatchLow, pModDlySrc, pShSrc, pShTrig, pShTLvl,
    // Parameters that only the five internal algorithms have (User Guide chapter 3).
    pInLvl, pRvbOutLvl, pInWidth, pOutWidth,
    pShelf, pDecayLvl, pDryDly, pDryDlyMix,
    pAttack, pDef, pDepth, pChorus, pWander,
    pDlyMstrDly, pDlyMstrLvl, pDlyMstrFbk, pDlyL, pDlyLvlL, pDlyFbkL, pDlyR, pDlyLvlR, pDlyFbkR,
    pCompRatio, pCompThresh, pCompGain, pCompLook, pCompAttack, pCompRelease, pExpRatio, pExpThresh, pExpGain,
    pSpPremix, pSpCrossover, pSpGain, pSpBass,
    // Performance controls and tempo.
    pAdjust, pCustom1, pCustom2, pCustom3, pCustom4, pTempo,
    // Extensions that the hardware did not have.
    pXFreeze, pXPreDelay, pXWidth, pXModDepth, pXDuck,
    pMachineA,
    pMachineB = pMachineA + kNumMachineParams,
    kNumParams = pMachineB + kNumMachineParams
};
constexpr int kNumSources = 49;                       // must equal Src::Count
constexpr int A (int m) noexcept { return pMachineA + m; }
constexpr int B (int m) noexcept { return pMachineB + m; }

enum class Origin : uint8_t { Documented, NamedOnly, Extension };   // NamedOnly: function documented, integer range not
//   // see docs/PCM90_TECHNICAL_ANALYSIS.md

struct ParamInfo
{
    std::string id;       // stable identifier, e.g. "A.MidRt"
    std::string name;     // display name
    std::string row;      // edit-matrix row
    int max = 100;        // raw range is min..max
    int min = 0;
    double def = 0;
    bool stepped = false; // switches and modes: never smoothed
    bool tempo = false;   // flag 01 in the MIDI document: value may be a time or a tempo ratio
    Origin origin = Origin::Documented;
};
const std::array<ParamInfo, kNumParams>& paramTable();
int findParam (std::string_view id);

enum class Routing : uint8_t { Single, Split, Cascade, Matrix };
struct AlgorithmInfo
{
    int number;                 // 0-4 internal (numbering inferred), 5-14 as documented
    const char* name;
    const char* shortName;
    Routing routing;
    BlockType a, b;
    bool internal;
};
constexpr int kNumAlgorithms = 15;
const std::array<AlgorithmInfo, kNumAlgorithms>& algorithmTable();

// Parameters an algorithm offers, in documented "Param #" order (list index = Param # for 5-14).
// -1 marks the documented "Not active" slots.
const std::vector<int>& algorithmParams (int algorithm);
bool algorithmHasParam (int algorithm, int param);
int algorithmParamMax (int algorithm, int param);   // Inverse reflections stop at 400, not 600

// ---- raw <-> physical ----------------------------------------------------------------------
namespace scale
{
    double level (double raw);                  // Reflect / Delay: 0..15 -> off, -85 .. 0 dB
    double outLevel (double raw);               // Out Lvl, Rvb Out: 0..15 -> off, -24 .. 0 dB
    double inLevel (double raw);                // A/B In Lvl: 0..15 -> off, -7.2 .. +5 dB
    double inLevelDb (double raw);              // In Lvl of the single algorithms: 0..80 -> off, -73 .. +6 dB
    double stepLevel (double raw);              // 0..25 -> off, -24 .. 0 dB
    double decaySeconds (double raw);           // Ambience Decay, 0..63
    double preDelayMs (double raw);             // 0..465 -> 0..1000 ms
    double highCutHz (double raw);              // 0..15, 15 = flat
    double rtHcHz (double raw);                 // 0..48, 48 = flat
    double crossoverHz (double raw);            // 0..60
    double sizeMetres (double raw);             // 0..144
    double lowMult (double raw);                // 0..9
    double midRtSeconds (double raw, double sizeM, bool link);   // 0..63
    double lfoHz (double raw);                  // 0..1000
    double envSeconds (double raw);             // 0..500
    double feedback (double raw);               // 0..30, 15 = none
    double durationMs (double raw);             // 0..112
    double rateHz (double raw);                 // 0..5
    // inverse helpers used by the preset tools
    double midRtRaw (double seconds, double sizeM, bool link);
}
std::string paramText (int param, double raw, const double* allRaw = nullptr, int algorithm = -1);
std::string paramName (int param, int algorithm);     // e.g. Mid Rt is called Decay in Ambience
const char* sourceName (int index);                   // modulation sources, defined in Preset.cpp
int sourceIndex (std::string_view name);
} // namespace a90
