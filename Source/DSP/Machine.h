#pragma once
#include "FdnTank.h"
#include "InverseTank.h"
#include "RingTank.h"
#include "../Core/Parameters.h"

namespace a90
{
// One reverb machine with the signal flow of the documented block diagrams:
//   Random Hall   : Diffusion -> { Pre Delay -> tank -> RvbOutLvl, Reflect, Delay loop } -> sum -> Shelf -> High Cut
//   Rich Plate    : (+ echo) -> Diffusion -> { Pre Delay -> tank -> RvbOutLvl, Reflect } -> sum -> High Cut
//                   the Delay loop is fed before Diffusion
//   Concert Hall  : { Pre Delay -> diffusing tank -> RvbOutLvl -> High Cut, Reflect } -> sum
//   Ambience      : Diffusion -> Pre Delay -> tank -> RvbOutLvl -> High Cut
//   Chamber, Room, Room2 : A/B In Lvl -> (+ echo) -> Diffusion -> Pre Delay -> tank -> (Rvb Out) -> High Cut,
//                   Chamber adds its reflections after High Cut
//   Inverse       : In Lvl -> Diffusion -> Pre Delay -> tank -> (+ reflections taken after Pre Delay) -> High Cut
//   Surround      : like Chamber without echo and reflections, mono output
class Machine
{
public:
    Machine();
    void attach (BlockType, Arena&, double fs);          // claims memory; does not allocate
    BlockType type() const noexcept { return block; }
    struct Context { double bpm = 120, modDepth = 1, extraPreDelayMs = 0; bool freeze = false; const double* stored = nullptr; };
    void update (const double* raw, const float* beats, int base, const Context&, bool force);
    void process (const double* inL, const double* inR, double* outL, double* outR, int n);   // includes InLvl; OutLvl is applied by Engine
private:
    RingTank hall, chamber; FdnTank<16> random, plate; FdnTank<8> ambience, room, room2; InverseTank inverse;
    Tank* tank = nullptr; BlockType block = BlockType::None;
    double fs = 48000, coef = 0.01;
    Allpass diff[2][4]; DelayLine echo[2], pre[2], refl[2];
    GlideTime echoT[2], preT[2], reflT[2];
    double reflGoal[2] {}, fbkGoal[2] {}, inGoal = 0, rvbGoal = 0, diffGoal = 0;
    Ramp echoG[2], reflG[2], inG, rvbG, diffG; OnePoleLP cut[2]; double cutGoal = 1;
    DcBlock dc[2], dlyDc[2]; TankParams last; bool hasEcho = false, hasRefl = false, hasDelay = false, snapNext = true;
    DelayLine dly[2]; GlideTime dlyT[2]; double dlyFbkGoal[2] {}, dlyLvlGoal[2] {}, shelfGoal = 0, shelfHzGoal = 1; Ramp dlyFbk[2], dlyLvl[2], shelfG; OnePoleLP shelfLp[2];
    enum class ReflAt { BeforeCut, AfterCut } reflAt = ReflAt::AfterCut;
};
} // namespace a90
