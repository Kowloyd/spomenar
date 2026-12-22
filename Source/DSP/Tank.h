#pragma once
#include "DelayLine.h"
#include "Filters.h"

namespace a90
{
enum class BlockType { None, ConcertHall, RandomHall, Plate, Ambience, Chamber, Room, Room2, Inverse, SurroundChamber };

// Physical units. Conversion from raw 0..max parameter values happens in Core/Parameters.
struct TankParams
{
    double size = 38, midRt = 2, lowMult = 1, xoverHz = 500, rtHcHz = 6000;
    double shape = 0.3, spread = 0.3;           // 0..1
    double spin = 0.3;                          // 0..1
    double range = 0.3, rateHz = 0.5;           // Room / Room2
    double lowSlopeDb = 0, midSlopeDb = 0;      // Inverse: total change over the duration
    double durationMs = 300;                    // Inverse
    double modScale = 1;                        // extension
    double decayLevel = 1;                      // linear gain of the tail against the initial contour
    double wanderMs = 8;                        // Random Hall, Ambience: distance the random delays may move
    double attack = 0.8;                        // Rich Plate, 0..1
    double definition = 0, depth = 0.4, chorus = 0.36, diffusion = 0.8;   // Concert Hall, 0..1
    bool infinite = false;
    bool operator== (const TankParams&) const = default;
};

class Tank
{
public:
    virtual ~Tank() = default;
    virtual void attach (Arena&, double fs) = 0;                    // claims delay memory, resets state
    virtual void update (const TankParams&) = 0;                    // control rate, only when changed
    virtual void process (const double* inL, const double* inR, double* outL, double* outR, int n) = 0;
};

// Shape / Spread: spreads the input over a short tapped delay with a controllable envelope.
// Shape 0 = energy arrives at once, 1 = slow build. Spread = how long the contour lasts.
class Contour
{
public:
    static constexpr int kTaps = 20;
    void attach (Arena&, double fs, double maxMs, uint32_t seed);
    void set (double shape, double spanMs);
    void begin (int n) noexcept;
    void process (double l, double r, double& ol, double& orr) noexcept;
    void end() noexcept { span.finish(); }
private:
    DelayLine line[2];
    double pos[2][kTaps] {}, g[2][kTaps] {}, inc[2][kTaps] {}, goal[2][kTaps] {}, sign[2][kTaps] {};
    GlideTime span; double fs = 48000; bool dirty = false, ramping = false, first = true;
};
} // namespace a90
