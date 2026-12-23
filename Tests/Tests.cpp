// Self-contained test runner: no external test framework.
#include "Core/MidiHandler.h"
#include "Core/Preset.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <new>
#include <sstream>
#include <thread>

static std::atomic<long> gAllocs { 0 }; static thread_local bool gWatch = false;
void* operator new (std::size_t n) { if (gWatch) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (gWatch) ++gAllocs; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (gWatch) ++gAllocs; std::free (p); }

using namespace a90;
static int gFail = 0, gChecks = 0;
#define CHECK(c, ...) do { ++gChecks; if (! (c)) { ++gFail; std::printf ("    FAILED line %d: %s  ", __LINE__, #c); std::printf (__VA_ARGS__); std::puts (""); } } while (0)

struct Buf { std::vector<double> l, r; explicit Buf (size_t n = 0) : l (n), r (n) {} size_t size() const { return l.size(); } };
static Buf noise (size_t n, size_t active, uint32_t seed, double amp = 0.25) { Buf b (n); Rng g (seed); for (size_t i = 0; i < std::min (n, active); ++i) { b.l[i] = amp * g.bi(); b.r[i] = amp * g.bi(); } return b; }
static Buf run (Engine& e, const Buf& in, int block = 512) { Buf o (in.size()); for (size_t i = 0; i < in.size(); i += (size_t) block) e.process (&in.l[i], &in.r[i], &o.l[i], &o.r[i], (int) std::min ((size_t) block, in.size() - i)); return o; }
static double rms (const Buf& b, size_t a, size_t z) { double s = 0; for (size_t i = a; i < z; ++i) s += b.l[i] * b.l[i] + b.r[i] * b.r[i]; return std::sqrt (s / (2.0 * (double) (z - a))); }
static double peak (const Buf& b, size_t a, size_t z) { double p = 0; for (size_t i = a; i < z; ++i) p = std::max ({ p, std::abs (b.l[i]), std::abs (b.r[i]) }); return p; }
static bool finite (const Buf& b) { for (size_t i = 0; i < b.size(); ++i) if (! std::isfinite (b.l[i]) || ! std::isfinite (b.r[i])) return false; return true; }
static double dB (double x) { return 20 * std::log10 (x + 1e-15); }
static std::unique_ptr<Engine> make (Sound s, double sr = 48000, double mix = 100) { auto e = std::make_unique<Engine>(); s.raw[pMix] = mix; e->setSound (s); e->prepare (sr); return e; }
enum { kRandomHall, kAmbience, kPlate, kConcertHall, kChamberRoom };
static Sound plain (int alg, double sizeM = 30, double rt = 2)
{
    Sound s; s.setDefaults(); s.algorithm = alg;
    for (int b : { (int) pMachineA, (int) pMachineB }) { s.raw[b + mSize] = (sizeM - 4) * 2; s.raw[b + mMidRt] = scale::midRtRaw (rt, sizeM, false); s.raw[b + mLowRt] = 4; s.raw[b + mPreDelay] = 0; }
    if (alg == kAmbience) s.raw[A (mMidRt)] = 63.0 * std::log (std::min (rt, 10.0) / 0.05) / std::log (200.0);
    return s;
}
static double rt60 (const Buf& b, double sr, double hi = -5, double lo = -35)
{
    std::vector<double> e (b.size()); double s = 0; for (size_t i = b.size(); i-- > 0;) e[i] = s += b.l[i] * b.l[i] + b.r[i] * b.r[i];
    size_t i0 = 0, i1 = 0; for (size_t i = 0; i < e.size(); ++i) { const double d = 10 * std::log10 (e[i] / e[0] + 1e-30); if (! i0 && d < hi) i0 = i; if (d < lo) { i1 = i; break; } }
    return i1 > i0 ? (double) (i1 - i0) / sr * 60.0 / (hi - lo) : 0;
}
static const Preset& preset (const char* n) { for (const auto& p : factoryPresets()) if (p.name == n) return p; std::printf ("no preset %s\n", n); std::exit (2); }

static void delayLines()
{
    std::vector<double> mem (4096); Arena a (mem.data(), mem.size()); DelayLine d; d.attach (a, 1000);
    for (int i = 0; i < 5000; ++i) d.write (i);
    CHECK (d.at (0) == 4999 && d.at (1000) == 3999, "integer read");
    CHECK (std::abs (d.cubic (100.25) - 4898.75) < 1e-9 && std::abs (d.linear (7.5) - 4991.5) < 1e-9, "fractional read");
    GlideTime t; t.setTarget (100); t.setTarget (900); double last = 100; bool smooth = true;
    for (int i = 0; i < 4000; ++i) { t.advance (16, 0.02, 0, 990); for (int k = 0; k < 16; ++k) { const double v = t.next(); smooth &= std::abs (v - last) <= 0.51; last = v; } t.finish(); }
    CHECK (smooth, "delay time jumped"); t.advance (16, 0.02, 0, 990); CHECK (t.value() == 900 && ! t.fractional(), "%f", t.value());
}
static void diffusers()
{
    std::vector<double> mem (8192); Arena a (mem.data(), mem.size()); Allpass p; p.attach (a, 600); p.setLength (557); double e = 0;
    for (int i = 0; i < 60000; ++i) { if (i % 16 == 0) p.advance (16, 1, 0); const double y = p.process (i == 0 ? 1 : 0, 0.7); e += y * y; if (i % 16 == 15) p.finish(); }
    CHECK (std::abs (e - 1) < 1e-9, "allpass energy %f", e);
}
static void decayFilters()
{
    for (double low : { 0.2, 1.0, 4.0 }) for (double hc : { 600.0, 5000.0, 1e6 }) for (double x : { 60.0, 500.0, 9000.0 })
    {
        DecayFilter f; f.set (3000, 2.0, low, x, hc, false, 48000); double worst = 0;
        for (double hz = 10; hz < 24000; hz *= 1.3)
        {
            f.reset(); double re = 0, im = 0;
            for (int i = 0; i < 24000; ++i) { const double y = f.process (i == 0 ? 1 : 0); re += y * std::cos (2 * kPi * hz * i / 48000); im -= y * std::sin (2 * kPi * hz * i / 48000); }
            worst = std::max (worst, std::hypot (re, im));
        }
        CHECK (worst < 1.0, "loop gain %f", worst);
    }
}
static void documentedTable()
{
    std::ifstream f (A90_DOC_TABLE); CHECK ((bool) f, "table missing"); std::string line; int n = 0, wrongName = 0;
    auto squash = [] (std::string s) { std::string r; for (char c : s) if (std::isalnum ((unsigned char) c)) r += (char) std::tolower (c); return r; };
    while (std::getline (f, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream s (line); int alg, max; std::string hex, flags, name, dl, di; s >> alg >> hex >> flags >> name >> max >> dl >> di;
        const auto& list = algorithmParams (alg); const size_t idx = (size_t) std::stoi (hex, nullptr, 16); const int p = list[idx]; ++n;
        if (p < 0) { CHECK (squash (name).find ("notactive") != std::string::npos, "%s", line.c_str()); continue; }
        const auto& info = paramTable()[(size_t) p];
        CHECK (algorithmParamMax (alg, p) == max, "%s: max %d", line.c_str(), algorithmParamMax (alg, p));
        CHECK (info.tempo == (flags == "01"), "%s: tempo flag", line.c_str());
        // The last word(s) of the id must appear in the documented name.
        std::string id = info.id; if (id.size() > 2 && id[1] == '.') id = id.substr (2); id = squash (id.substr (id.find ('.') == std::string::npos ? 0 : id.find ('.') + 1));
        const std::string dn = squash (name); if (dn.find (id) == std::string::npos && dn.find ("env") == std::string::npos && dn.find ("inlvl") == std::string::npos) { ++wrongName; std::printf ("    name? %s <-> %s\n", line.c_str(), info.id.c_str()); }
    }
    CHECK (n == 699, "%d rows", n); CHECK (wrongName <= 1, "%d names", wrongName);   // one row is misprinted in the document ("Mstr Lr\")
    std::printf ("    %d documented rows compared\n", n);
}
static void decayTimes()
{
    for (int alg : { 0, 1, 2, 3, 5, 10 }) for (double rt : { 1.0, 3.0 })
    {
        Sound s = plain (alg, 30, rt); s.raw[pXModDepth] = 100; s.raw[B (mOutLvl)] = 0; for (int b : { (int) pMachineA, (int) pMachineB }) s.raw[b + mRtHC] = 48;
        auto e = make (s); const double m = rt60 (run (*e, noise ((size_t) (48000 * (rt * 1.7 + .2)), 480, 3)), 48000, -12, -42);
        CHECK (std::abs (m / rt - 1) < (alg == kAmbience ? 0.25 : 0.12),      // Ambience has fixed treble damping
               "%s: wanted %.2f, measured %.2f", algorithmTable()[(size_t) alg].name, rt, m);
    }
}
static void inverseEnvelope()
{
    Sound s; s.setDefaults(); s.algorithm = 8; s.raw[B (mOutLvl)] = 0; s.raw[A (mPreDelay)] = 0; s.raw[A (mDuration)] = 60; s.raw[A (mShape)] = 128; s.raw[A (mRtHC)] = 48;
    const size_t dur = (size_t) (scale::durationMs (60) * 48);
    for (double sl : { 6.0, 16.0, 26.0 })
    {
        s.raw[A (mLowSlope)] = s.raw[A (mMidSlope)] = sl; auto e = make (s); const Buf o = run (*e, noise (48000 * 2, 48, 9));
        const double a = dB (rms (o, dur / 10, dur * 3 / 10)), b = dB (rms (o, dur * 7 / 10, dur * 9 / 10)), after = dB (rms (o, dur + 48 * 300, dur + 48 * 400));
        CHECK (sl < 16 ? b < a - 8 : sl > 16 ? b > a + 8 : std::abs (b - a) < 4, "slope %.0f: %.1f -> %.1f", sl, a, b);
        CHECK (after < std::max (a, b) - 60, "cut-off: %.1f", after);
    }
}
static void routing()
{
    Buf in = noise (24000, 12000, 4); std::fill (in.r.begin(), in.r.end(), 0.0);          // left only
    for (int alg : { 5, 7, 8, 9, 10 }) for (int side = 0; side < 2; ++side)
    {
        Sound s = plain (alg); s.raw[pInRouting] = 0; s.raw[side ? A (mOutLvl) : B (mOutLvl)] = 0; auto e = make (s);
        const double r = rms (run (*e, in), 0, 24000); CHECK (side ? r < 1e-12 : r > 1e-3, "mono split alg %d machine %d: %g", alg, side, r);
    }
    for (int alg : { 6, 11, 12, 13 })
    {
        Sound s = plain (alg); s.raw[pInRouting] = 1; auto e = make (s); CHECK (rms (run (*e, in), 0, 24000) < 1e-12, "right cascade must ignore the left input");
        s.raw[pInRouting] = 2; s.raw[A (mOutLvl)] = 0; e = make (s); CHECK (rms (run (*e, in), 0, 24000) > 1e-3, "B is fed by A");
    }
    Sound s = plain (14); s.raw[A (mOutLvl)] = 0; auto e = make (s); const Buf o = run (*e, noise (24000, 12000, 4)); double sum = 0; for (size_t i = 0; i < o.size(); ++i) sum = std::max (sum, std::abs (o.l[i] + o.r[i]));
    CHECK (rms (o, 0, 24000) > 1e-3 && sum < 1e-12, "surround feed must cancel in mono (%g)", sum);
}
static void stereo()
{
    for (int alg = 0; alg < kNumAlgorithms; ++alg)
    {
        if (alg == 14) continue;
        Buf in = noise (72000, 48000, 8); in.r = in.l; auto e = make (plain (alg)); const Buf o = run (*e, in); double lr = 0, ll = 0, rr = 0;
        for (size_t i = 12000; i < 48000; ++i) { lr += o.l[i] * o.r[i]; ll += o.l[i] * o.l[i]; rr += o.r[i] * o.r[i]; }
        CHECK (std::abs (lr / std::sqrt (ll * rr)) < 0.35, "%s: correlation %.2f for mono input", algorithmTable()[(size_t) alg].name, lr / std::sqrt (ll * rr));
        CHECK (std::abs (10 * std::log10 (ll / rr)) < 1.5, "balance %.2f dB", 10 * std::log10 (ll / rr));
    }
    Sound s = plain (0); s.raw[pOutWidth] = 0; auto e = make (s); const Buf o = run (*e, noise (24000, 24000, 2)); double d = 0; for (size_t i = 0; i < o.size(); ++i) d = std::max (d, std::abs (o.l[i] - o.r[i]));
    CHECK (d < 1e-12, "Out Width 0 is mono");
}
static void modulation()
{
    ModulationEngine m; m.prepare (3000); Sound s; s.setDefaults(); ExternalSources x; s.raw[pLfo1Rate] = 200.0; int up = 0; double prev = 0.5, lo = 1, hi = 0;
    for (int i = 0; i < 15000; ++i) { m.tick (s.raw, s.raw, s.beats, 120, 0, 0, x); const double v = m.value (Src::Lfo1); if (prev < 0.5 && v >= 0.5) ++up; prev = v; lo = std::min (lo, v); hi = std::max (hi, v); }
    CHECK (up == 10 || up == 9, "2 Hz for 5 s: %d cycles", up); CHECK (lo < 0.03 && hi > 0.97, "range %.2f..%.2f", lo, hi);
    s.beats[pLfo1Rate] = 1; m.reset(); up = 0; prev = 0.5; for (int i = 0; i < 15000; ++i) { m.tick (s.raw, s.raw, s.beats, 180, 0, 0, x); const double v = m.value (Src::Lfo1); if (prev < 0.5 && v >= 0.5) ++up; prev = v; }
    CHECK (up == 15 || up == 14, "tempo lock: %d", up);
    // Tremolo through a patch really modulates the output.
    Sound t = plain (5); t.raw[B (mOutLvl)] = 0; t.raw[pLfo1Rate] = 200.0; t.raw[A (mOutLvl)] = 8; t.add ({ Src::Lfo1, A (mOutLvl), 0, 8, 15, 0.5 });
    auto e = make (t); const Buf o = run (*e, noise (96000, 96000, 6)); double a = 1, b = 0; for (size_t i = 24000; i + 2400 < 96000; i += 2400) { const double r = rms (o, i, i + 2400); a = std::min (a, r); b = std::max (b, r); }
    CHECK (dB (b / a) > 20, "tremolo depth %.1f dB", dB (b / a));
}
static void modulators()
{   // behaviour described on pages 3-16 to 3-19 of the User Guide
    ModulationEngine m; Sound s; s.setDefaults(); ExternalSources x; const double tr = 1000;
    auto idx = [] (const char* n) { return (double) sourceIndex (n); };
    auto run = [&] (int n) { double hi = 0, lo = 1, v = 0; for (int i = 0; i < n; ++i) { m.tick (s.raw, s.raw, s.beats, 120, 0, 0, x); v = m.value (Src::ArEnv); hi = std::max (hi, v); lo = std::min (lo, v); } return std::array<double, 3> { lo, hi, v }; };
    auto foot = [&] (float v) { x.v[(size_t) Src::Foot1] = v; };
    s.raw[pArTSrc] = idx ("Foot1"); s.raw[pArTLvl] = 64; s.raw[pArAttack] = s.raw[pArRelease] = 500 * std::sqrt (0.02);      // 0.2 s each
    s.raw[pArMode] = 0; m.prepare (tr); foot (1); CHECK (run (500)[1] == 0, "AR off");
    s.raw[pArMode] = 1; m.reset(); foot (1); (void) run (60); foot (0); CHECK (run (250)[1] == 1.0, "one shot completes its attack"); CHECK (run (400)[2] == 0.0, "one shot releases");
    s.raw[pArMode] = 2; m.reset(); foot (1); (void) run (100); foot (0); const auto q = run (400); CHECK (q[1] < 0.8 && q[2] == 0, "retrigger falls back at once (%f)", q[1]);
    s.raw[pArMode] = 3; m.reset(); foot (1); (void) run (450); const auto c = run (900); CHECK (c[0] < 0.02 && c[1] > 0.98, "repeat cycles %f..%f", c[0], c[1]);
    // The latch turns a momentary switch into push on / push off.
    s.raw[pLatchSrc] = idx ("Foot1"); s.raw[pLatchHigh] = 64; m.reset(); foot (0); (void) run (100); const double before = m.value (Src::Latch); foot (1); (void) run (200); const double down = m.value (Src::Latch); foot (0); (void) run (200);
    const double held = m.value (Src::Latch); foot (1); (void) run (200); foot (0); (void) run (200); CHECK (before < 0.01 && std::abs (down - 64.0 / 127) < 1e-9 && held == down && m.value (Src::Latch) < 0.01, "latch %f %f %f %f", before, down, held, m.value (Src::Latch));
    // Sample & hold keeps its value until the trigger rises again.
    s.raw[pShSrc] = idx ("Sawtooth1"); s.raw[pShTrig] = idx ("Foot1"); s.raw[pShTLvl] = 64; s.raw[pLfo1Rate] = 100; m.reset(); foot (0); (void) run (300); foot (1); (void) run (100); const double a = m.value (Src::SampleHold); (void) run (300);
    CHECK (a > 0.25 && a < 0.4 && m.value (Src::SampleHold) == a, "sample %f", a);
    // Time switch: runs only while its source is over the level; Ramp is continuous.
    s.raw[pSw1TSrc] = idx ("Foot1"); s.raw[pSw1Mode] = 1; s.raw[pSw1Rate] = 500; m.reset(); foot (0); (void) run (200); CHECK (m.value (Src::Sw1) < 0.01, "switch idle"); foot (1); double hi = 0, lo = 1; (void) run (100); for (int i = 0; i < 400; ++i) { (void) run (1); hi = std::max (hi, m.value (Src::Sw1)); lo = std::min (lo, m.value (Src::Sw1)); } CHECK (hi > 0.99 && lo < 0.01, "switch cycles");
    s.raw[pModDelay] = 25; s.raw[pModDlySrc] = idx ("Foot1"); m.reset(); foot (0); (void) run (1000); foot (1); (void) run (400); CHECK (m.value (Src::Delay) < 0.01, "modulation delay"); (void) run (200); CHECK (m.value (Src::Delay) > 0.99, "modulation delay arrives");
}
static void internalAlgorithms()
{
    // Edit matrices, User Guide pages 3-3 to 3-7: what must and what must not be there.
    struct T { int alg; std::vector<int> has, hasNot; };
    for (const T& t : std::vector<T> { { kRandomHall, { pShelf, pWander, pDlyFbkL, A (mReflDlyL), A (mLink) }, { pInWidth, pAttack, A (mEchoDlyL), pCompRatio } }, { kAmbience, { pInWidth, pDecayLvl, pDryDly, pDryDlyMix, pWander }, { A (mShape), A (mSpread), A (mRtHC), A (mLink), A (mReflDlyL), pDlyL } },
        { kPlate, { pInWidth, pAttack, A (mSpread), A (mEchoDlyL), A (mReflDlyL), pDlyL }, { A (mShape), pWander, pShelf } }, { kConcertHall, { pDef, pDepth, pChorus, pCompLook, pExpGain, pSpPremix, pSpBass, A (mShape) }, { A (mEchoDlyL), pDlyL, pWander } },
        { kChamberRoom, { B (mInfinite), B (mRange), B (mRate), A (mReflDlyL), A (mRvbOut), pInRouting }, { B (mReflDlyL), B (mRvbOut), pInWidth, pOutWidth } } })
    {
        for (int p : t.has) CHECK (algorithmHasParam (t.alg, p), "%d misses %s", t.alg, paramTable()[(size_t) p].id.c_str());
        for (int p : t.hasNot) CHECK (! algorithmHasParam (t.alg, p), "%d must not have %s", t.alg, paramTable()[(size_t) p].id.c_str());
    }
    const Buf click = noise (48000, 24, 4);
    auto level = [&] (Sound s, double from, double to) { auto e = make (s); const Buf o = run (*e, click); return dB (rms (o, (size_t) (from * 48), (size_t) (to * 48))); };
    // Delay row of Random Hall and Rich Plate: repeats every 200 ms, feedback 50 %.
    for (int alg : { kRandomHall, kPlate }) { Sound s = plain (alg); s.raw[pRvbOutLvl] = 0; s.raw[pDlyL] = s.raw[pDlyR] = 100; s.raw[pDlyLvlL] = s.raw[pDlyLvlR] = 15; s.raw[pDlyFbkL] = s.raw[pDlyFbkR] = 50; const double d = level (s, 400, 480) - level (s, 200, 280); CHECK (std::abs (d + 6.3) < 0.5, "delay feedback %.1f dB", d); }
    { Sound s = plain (kPlate); const double hi = level ((s.raw[pAttack] = 100, s), 0, 40), lo = level ((s.raw[pAttack] = 0, s), 0, 40); CHECK (hi > lo + 3, "Attack %.1f / %.1f", hi, lo); s.raw[pAttack] = 100; const double a = level (s, 400, 600); s.raw[pAttack] = 0; CHECK (std::abs (level (s, 400, 600) - a) < 3, "Attack must leave the tail alone"); }
    { Sound s = plain (kAmbience); s.raw[pDryDlyMix] = 100; s.raw[pDryDly] = 46.5; auto e = make (s); const Buf o = run (*e, click); double d = 0; for (size_t i = 5000; i < 5500; ++i) d = std::max (d, std::abs (o.l[i] - click.l[i - 4800])); CHECK (d < 1e-9, "DryDly 100 ms, DryDlyMix 100 %% (%g)", d); }
    { Sound s = plain (kAmbience); s.raw[pDecayLvl] = 0; CHECK (level (s, 600, 800) < -100, "Decay Lvl off leaves early reflections only"); }
    { Sound s = plain (kConcertHall); s.raw[pSpPremix] = 0; s.raw[pSpGain] = 60; s.raw[pSpCrossover] = 60; Buf in (48000); for (size_t i = 0; i < in.size(); ++i) in.l[i] = in.r[i] = 0.5 * std::sin (2 * kPi * 40 * (double) i / 48000); auto e = make (s); CHECK (dB (rms (run (*e, in), 24000, 48000)) < -40, "full Spatial EQ gain removes mono bass"); }
    { Sound s = plain (kConcertHall, 30, 1); const double t = level (s, 600, 700), o = level (s, 0, 60); s.raw[pCompRatio] = 20; s.raw[pCompThresh] = 50; s.raw[pCompGain] = 24; const double up = level (s, 600, 700) - t; CHECK (up > 15 && up < 26, "compressor lifts the tail by %.1f dB", up); s.raw[pCompRatio] = 0; s.raw[pExpRatio] = 10; s.raw[pExpThresh] = 40; s.raw[pExpGain] = 40; CHECK (level (s, 600, 700) < t - 20 && level (s, 0, 60) < o + 1, "expander gates the tail"); }
    { Sound s = plain (kRandomHall); s.raw[A (mRtHC)] = 14; const double a = level ((s.raw[pShelf] = 0, s), 0, 200), b = level ((s.raw[pShelf] = 25, s), 0, 200); CHECK (b > a + 3, "Shelf %.1f %.1f", a, b); }
    { Sound s = plain (kChamberRoom, 12, 0.5); s.raw[A (mOutLvl)] = 0; s.raw[B (mInfinite)] = 1; auto e = make (s); e->setParam (B (mInfinite), 0); (void) run (*e, noise (48000, 48000, 3)); e->setParam (B (mInfinite), 1); (void) run (*e, Buf (48000)); const double a = rms (run (*e, Buf (48000)), 0, 48000), b = rms (run (*e, Buf (48000 * 20)), 48000 * 19, 48000 * 20); CHECK (a > 1e-3 && std::abs (dB (b / a)) < 0.5, "Room Infinite"); }
}
static void sampleRates()
{
    const double rates[] { 44100, 48000, 88200, 96000, 176400, 192000 };
    for (double sr : rates) for (const char* n : { "Concert Hall", "Rich Plate" })
    {
        Sound s = preset (n).sound; s.raw[pXModDepth] = 0; auto e = make (s, sr); const Buf o = run (*e, noise ((size_t) (sr * 4), (size_t) (sr * .01), 3)); const double rt = rt60 (o, sr);
        CHECK (finite (o) && rt > 0.8 && rt < 4.0, "%s at %.0f: %.2f", n, sr, rt);
    }
    // Re-preparing the same instance.
    auto e = make (preset ("Deep Blue").sound); for (double sr : rates) { e->prepare (sr); const Buf o = run (*e, noise (20000, 10000, 1), 333); CHECK (finite (o) && peak (o, 0, 20000) > 1e-3, "switch to %.0f", sr); }
}
static void blockSizes()
{
    const Buf in = noise (48000, 24000, 12); Buf first;
    for (int b : { 512, 64, 16, 4096 }) { auto e = make (preset ("Dream Hall").sound); const Buf o = run (*e, in, b); if (first.size() == 0) { first = o; continue; } double d = 0; for (size_t i = 0; i < o.size(); ++i) d = std::max (d, std::abs (o.l[i] - first.l[i])); CHECK (d < 1e-9, "block %d differs by %g", b, d); }
    for (int b : { 1, 7, 1021 }) { auto e = make (preset ("Dream Hall").sound); const Buf o = run (*e, in, b); CHECK (finite (o) && std::abs (dB (rms (o, 0, 48000) / rms (first, 0, 48000))) < 0.5, "block %d", b); }
}
static void mixAndFreeze()
{
    const Buf in = noise (9600, 9600, 5); auto e = make (preset ("Deep Blue").sound, 48000, 0); const Buf o = run (*e, in); double d = 0; for (size_t i = 0; i < in.size(); ++i) d = std::max (d, std::abs (o.l[i] - in.l[i]));
    CHECK (d < 1e-12, "Mix 0 must be bit-transparent (%g)", d);
    for (int alg : { 0, 1, 2, 3, 5, 10 })
    {
        auto f = make (plain (alg)); (void) run (*f, noise (48000, 48000, 5)); f->setParam (pXFreeze, 1); (void) run (*f, Buf (48000 * 2));
        const Buf a = run (*f, Buf (48000)), b0 = run (*f, Buf (48000 * 60)); const double drift = dB (rms (b0, 48000 * 59, 48000 * 60) / rms (a, 0, 48000));
        CHECK (std::abs (drift) < 1.0, "%s: freeze drifts %.2f dB per minute", algorithmTable()[(size_t) alg].name, drift);
    }
}
static double worstStep (const Buf& o, size_t a, size_t z) { double w = 0; for (size_t i = std::max<size_t> (a, 2); i < z; ++i) w = std::max (w, std::abs (o.l[i] - 2 * o.l[i - 1] + o.l[i - 2])); return w; }
static void clickFree()
{   // 100 Hz sine: any discontinuity shows up as a large second difference.
    Buf in (48000 * 4); for (size_t i = 0; i < in.size(); ++i) in.l[i] = in.r[i] = 0.3 * std::sin (2 * kPi * 100 * (double) i / 48000);
    auto e = make (preset ("Large Hall").sound); Buf o (in.size()); const char* next[] { "Rich Plate", "Drum Gates", "Surrnd Club", "Vocal Amb" }; int k = 0;
    for (size_t i = 0; i < in.size(); i += 480) { if (i > 24000 && i % 38400 == 0 && k < 4) { Sound s = preset (next[k++]).sound; s.raw[pMix] = 100; e->setSound (s); } e->process (&in.l[i], &in.r[i], &o.l[i], &o.r[i], 480); }
    CHECK (k == 4 && worstStep (o, 24000, in.size()) < 0.02, "program change step %g", worstStep (o, 24000, in.size()));
    for (int p : { (int) pOutWidth, (int) pShelf, (int) pWander, (int) pDlyL, (int) pInLvl, A (mSize), A (mMidRt), A (mHighCut), A (mShape), A (mSpread), A (mDiffusion), A (mPreDelay) })
    {
        auto f = make (preset ("Large Hall").sound); Buf q (48000 * 2); Rng g (3); for (size_t i = 0; i < q.size(); i += 480) { if (i > 24000 && i % 4800 == 0) f->setParam (p, g.uni() * paramTable()[(size_t) p].max); f->process (&in.l[i], &in.r[i], &q.l[i], &q.r[i], 480); }
        CHECK (finite (q) && worstStep (q, 24000, q.size()) < 0.02, "%s automation step %g", paramTable()[(size_t) p].id.c_str(), worstStep (q, 24000, q.size()));
    }
}
static void allPresets()
{
    CHECK (factoryPresets().size() == 462, "%zu", factoryPresets().size()); double loud = -200, quiet = 200;
    const Buf in = noise (48000 * 3, 36000, 21, 0.4);
    for (const auto& p : factoryPresets())
    {
        std::string err; Preset q; CHECK (parsePreset (serialise (p), q, &err), "%s: %s", p.name.c_str(), err.c_str());
        bool same = q.sound.algorithm == p.sound.algorithm && q.sound.numPatches == p.sound.numPatches; for (int i = 0; i < kNumParams; ++i) same &= std::abs (q.sound.raw[i] - p.sound.raw[i]) < 1e-6 && q.sound.beats[i] == p.sound.beats[i];
        CHECK (same, "%s does not survive save/load", p.name.c_str());
        for (int i = 0; i < kNumParams; ++i) if (std::abs (p.sound.raw[i] - paramTable()[(size_t) i].def) > 1e-9 || p.sound.beats[i] > 0) CHECK (algorithmHasParam (p.sound.algorithm, i), "%s sets %s, which its algorithm does not have", p.name.c_str(), paramTable()[(size_t) i].id.c_str());
        for (int i = 0; i < p.sound.numPatches; ++i) CHECK (algorithmHasParam (p.sound.algorithm, p.sound.patch[i].dst), "%s patches %s", p.name.c_str(), paramTable()[(size_t) p.sound.patch[i].dst].id.c_str());
        auto e = make (p.sound); const Buf o = run (*e, in); double r = 0; for (size_t i = 0; i + 12000 <= o.size(); i += 6000) r = std::max (r, rms (o, i, i + 12000));   // loudest quarter second: swells arrive late
        r = dB (r / rms (in, 12000, 36000));
        loud = std::max (loud, r); quiet = std::min (quiet, r);
        CHECK (finite (o) && r > -24 && r < 9, "%s %s: %.1f dB", p.reference.c_str(), p.name.c_str(), r);
        for (double adj : { 0.0, 100.0 }) { e->setParam (pAdjust, adj); const Buf x = run (*e, noise (24000, 24000, 2)); CHECK (finite (x) && peak (x, 0, 24000) < 12, "%s ADJUST %.0f: %.1f", p.name.c_str(), adj, peak (x, 0, 24000)); }
    }
    std::printf ("    wet level of all presets: %.1f .. %.1f dB\n", quiet, loud);
}
static void extremes()
{
    Rng g (99); double worst = 0;
    for (int t = 0; t < 120; ++t)
    {
        Sound s; s.setDefaults(); s.algorithm = t % kNumAlgorithms; for (int i = 0; i < kNumParams; ++i) if (i != (int) pMix) s.raw[i] = g.uni() < 0.4 ? (g.uni() < 0.5 ? paramTable()[(size_t) i].min : paramTable()[(size_t) i].max) : lerp ((double) paramTable()[(size_t) i].min, paramTable()[(size_t) i].max, g.uni());
        s.raw[pXFreeze] = 0; for (int k = 0; k < 6; ++k) { const int d = (int) (g.uni() * (double) kNumParams); const double m = (double) paramTable()[(size_t) d].max; s.add ({ (Src) (1 + (int) (g.uni() * ((int) Src::Count - 1))), d, g.uni() * m, g.uni() * m, g.uni() * m, g.uni() }); }
        auto e = make (s); Buf in = noise (48000 * 3, 48000 * 2, (uint32_t) t + 1, 0.5); if (t % 10 == 0) in.l[1000] = std::nan (""); const Buf o = run (*e, in); worst = std::max (worst, peak (o, 0, o.size()));
        CHECK (finite (o) && peak (o, 0, o.size()) < 200, "random patch %d (%s): %g", t, algorithmTable()[(size_t) s.algorithm].name, peak (o, 0, o.size()));
    }
    std::printf ("    worst peak with random settings: %.1f\n", worst);
}
static void longRun()
{   // 10 minutes of decaying silence after noise at the longest decay: level must only fall.
    for (int alg : { 0, 1, 2, 3, 5, 10, 14 })
    {
        Sound s = plain (alg, 76, 32); for (int b : { (int) pMachineA, (int) pMachineB }) { s.raw[b + mLowRt] = 9; s.raw[b + mRtHC] = 48; s.raw[b + mSpin] = 50; s.raw[b + mRange] = 31; s.raw[b + mRate] = 5; s.raw[b + mEchoDlyL] = 300; s.raw[b + mEchoDlyR] = 451; s.raw[b + mEchoFbkL] = 30; s.raw[b + mEchoFbkR] = 0; }
        s.raw[pXModDepth] = 400; auto e = make (s); (void) run (*e, noise (48000 * 4, 48000 * 4, 1)); (void) run (*e, Buf (48000 * 30)); double prev = 1e9;
        for (int m = 0; m < 5; ++m) { const Buf o = run (*e, Buf (48000 * 30)); const double r = rms (o, 0, o.size()); CHECK (r < prev, "alg %d grows: %g > %g", alg, r, prev); prev = r; }
    }
}
static void realTimeSafety()
{
    auto e = make (preset ("Deep Blue").sound); const Buf in = noise (4800, 4800, 1); Buf o (4800); const auto& f = factoryPresets(); std::vector<float> a (512), b (512);
    MidiHandler midi (*e); midi.mapController (74, A (mMidRt)); const uint8_t cc[] { 0xB0, 74, 100 };
    for (size_t i = 0; i < f.size(); i += 9)
    {
        e->setSound (f[i].sound); gWatch = true; e->process (in.l.data(), in.r.data(), o.l.data(), o.r.data(), 4800); midi.handle (cc, 3, 0, 48000);
        e->process (a.data(), b.data(), a.data(), b.data(), 512); e->process (in.l.data(), in.r.data(), o.l.data(), o.r.data(), 4800); gWatch = false;
    }
    CHECK (gAllocs == 0, "%ld allocations on the audio thread", gAllocs.load());
    // Preset and parameter changes from another thread while audio runs.
    std::atomic<bool> stop { false }; std::thread ui ([&] { Rng g (4); while (! stop) { e->setSound (f[(size_t) (g.uni() * (double) f.size())].sound); for (int k = 0; k < 50; ++k) e->setParam ((int) (g.uni() * (double) kNumParams), g.uni() * 100); std::this_thread::yield(); } });
    bool ok = true; for (int i = 0; i < 400; ++i) { e->process (in.l.data(), in.r.data(), o.l.data(), o.r.data(), 4800); ok &= finite (o); } stop = true; ui.join(); CHECK (ok, "threaded run");
}
static void midi()
{
    auto e = make (preset ("Deep Blue").sound); MidiHandler m (*e); const uint8_t mod[] { 0xB0, 1, 127 }, cc[] { 0xB0, 20, 64 }, bank[] { 0xB0, 32, 2 }, pc[] { 0xC0, 7 }, clk[] { 0xF8 }, stop[] { 0xFC };
    m.handle (mod, 3, 0, 48000); CHECK (e->external().v[(size_t) Src::ModWheel] > 0.99f, "mod wheel");
    m.learn (A (mSize)); m.handle (cc, 3, 0, 48000); CHECK (m.mapped (20) == A (mSize) && std::abs (e->getParam (A (mSize)) - 144.0 * 64 / 127) < 1e-3, "learn"); CHECK (m.takeMovedParam() == A (mSize) && m.takeMovedParam() == -1, "notify");
    m.handle (bank, 3, 0, 48000); m.handle (pc, 2, 0, 48000); CHECK (m.takeProgramChange() == (2 << 7 | 7), "program change");
    for (int i = 0; i < 100; ++i) m.handle (clk, 1, i * 48000.0 * 60 / (24 * 137.0), 48000); CHECK (std::abs (m.clockTempo() - 137) < 0.1, "clock %.2f", m.clockTempo()); m.handle (stop, 1, 0, 48000); CHECK (m.clockTempo() == 0, "stop");
}
static void presetLibrary()
{
    const auto dir = std::filesystem::temp_directory_path() / "a90_test_library"; std::filesystem::remove_all (dir); PresetManager m (dir.string());
    CHECK (m.all().size() == 462 && m.banks().size() == 10, "%zu banks", m.banks().size()); CHECK (! m.search ("vocal plate").empty() && m.search ("zzzz").empty(), "search"); CHECK (m.search ("", "Plates").size() == 50, "bank filter");
    Preset p = preset ("Deep Blue"); p.name = "Moja / dvorana"; p.category = "Test"; p.sound.raw[A (mSize)] = 77.5; const int i = m.saveUser (p); CHECK (i >= 462, "save"); if (i < 0) return;
    CHECK (m.all()[(size_t) i].name == p.name && std::abs (m.all()[(size_t) i].sound.raw[A (mSize)] - 77.5) < 1e-9, "reload");
    m.setFavourite (i, true); m.setFavourite (3, true); { PresetManager again (dir.string()); CHECK (again.search ("", {}, true).size() == 2, "favourites persist"); }
    const auto out = (dir / "export.txt").string(); CHECK (m.exportFile (i, out), "export"); CHECK (m.removeUser (i) && m.all().size() == 462, "delete"); CHECK (m.importFile (out) == 1 && m.all().size() == 463, "import");
    CHECK (! m.removeUser (0), "factory presets are protected"); Preset bad; CHECK (! parsePreset ("name=x", bad) && ! parsePreset ("algorithm=Nope", bad) && ! parsePreset ("algorithm=Plate\nA.Size=abc", bad), "bad input must be rejected"); std::filesystem::remove_all (dir);
}
static void cpu()
{
    for (double sr : { 48000.0, 192000.0 })
    {
        std::printf ("    CPU at %3.0f kHz (%% of one core):", sr / 1000); const Buf in = noise ((size_t) sr, (size_t) sr, 1); double worst = 0;
        for (int al : { 0, 1, 2, 3, 4, 8, 10, 14 })
        {
            auto e = make (plain (al), sr); (void) run (*e, noise (9600, 9600, 1)); const auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 2; ++i) (void) run (*e, in, 128);
            const double c = 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); worst = std::max (worst, c); std::printf (" %s %.1f", algorithmTable()[(size_t) al].shortName, c);
        }
        std::puts (""); CHECK (worst < 80, "too slow");
    }
    Engine e; e.prepare (192000); std::printf ("    delay memory at 192 kHz: %.1f MB\n", (double) e.memoryBytes() / 1048576.0);
}
int main (int argc, char** argv)
{
    const std::pair<const char*, void (*)()> all[] { { "delay lines", delayLines }, { "diffusers", diffusers }, { "decay filters", decayFilters }, { "documented MIDI table", documentedTable }, { "decay times", decayTimes },
        { "inverse envelope", inverseEnvelope }, { "routing", routing }, { "stereo", stereo }, { "modulation", modulation }, { "modulators", modulators }, { "internal algorithms", internalAlgorithms }, { "sample rates", sampleRates }, { "block sizes", blockSizes }, { "mix and freeze", mixAndFreeze },
        { "click-free changes", clickFree }, { "all presets", allPresets }, { "random extremes", extremes }, { "long run", longRun }, { "real-time safety", realTimeSafety }, { "midi", midi }, { "preset library", presetLibrary }, { "cpu", cpu } };
    for (const auto& [n, f] : all) { if (argc > 1 && std::string (n).find (argv[1]) == std::string::npos) continue; const int before = gFail; const auto t = std::chrono::steady_clock::now(); std::printf ("%s\n", n); std::fflush (stdout); f(); std::printf ("    %s (%.1f s)\n", gFail == before ? "ok" : "FAILED", std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count()); }
    std::printf ("\n%d checks, %d failed\n", gChecks, gFail); return gFail ? 1 : 0;
}
