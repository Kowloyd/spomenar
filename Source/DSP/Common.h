// Atrium 90 - independent C++20 reverb engine. No framework dependencies in this folder.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64)
 #include <immintrin.h>
#endif

namespace a90
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kSpeedOfSound = 343.0;   // m/s
constexpr double kRefSize = 38.0;         // m, size at which Link has a scale factor of 1

inline double clampd (double x, double lo, double hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline double lerp (double a, double b, double t) noexcept     { return a + (b - a) * t; }
inline double dbToGain (double db) noexcept                    { return std::pow (10.0, db * 0.05); }

// Flush-to-zero for the lifetime of the object (x86 and ARM64).
class ScopedNoDenormals
{
public:
    ScopedNoDenormals() noexcept
    {
#if defined(__SSE2__) || defined(_M_X64)
        saved = _mm_getcsr();
        _mm_setcsr ((unsigned) saved | 0x8040u);
#elif defined(__aarch64__) && ! defined(_MSC_VER)
        uint64_t v; __asm__ volatile ("mrs %0, fpcr" : "=r" (v));
        saved = v; v |= (1ull << 24);
        __asm__ volatile ("msr fpcr, %0" : : "r" (v));
#endif
    }
    ~ScopedNoDenormals() noexcept
    {
#if defined(__SSE2__) || defined(_M_X64)
        _mm_setcsr ((unsigned) saved);
#elif defined(__aarch64__) && ! defined(_MSC_VER)
        __asm__ volatile ("msr fpcr, %0" : : "r" (saved));
#endif
    }
    ScopedNoDenormals (const ScopedNoDenormals&) = delete;
    ScopedNoDenormals& operator= (const ScopedNoDenormals&) = delete;
private:
    uint64_t saved = 0;
};

// Small deterministic PRNG: identical output on every platform and compiler.
class Rng
{
public:
    explicit Rng (uint32_t s = 1u) noexcept : state (s ? s : 1u) {}
    uint32_t next() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    double uni() noexcept { return next() * (1.0 / 4294967296.0); }   // 0..1
    double bi() noexcept  { return 2.0 * uni() - 1.0; }               // -1..1
private:
    uint32_t state;
};

// Value that moves linearly to its target over one control segment.
struct Ramp
{
    double v = 0.0, inc = 0.0;
    void snap (double x) noexcept               { v = x; inc = 0.0; }
    void to (double target, int n) noexcept     { inc = (target - v) / n; }
    double next() noexcept                      { v += inc; return v; }
};
} // namespace a90
