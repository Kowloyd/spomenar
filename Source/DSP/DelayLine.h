#pragma once
#include "Common.h"
#include <cstring>

namespace a90
{
// All delay memory comes from one block that is allocated in Engine::prepare().
// With base == nullptr the arena only measures, which is how the required size is found.
class Arena
{
public:
    Arena (double* b, size_t cap) noexcept : base (b), capacity (cap) {}
    double* take (size_t n) noexcept
    {
        double* p = (base != nullptr && used + n <= capacity) ? base + used : nullptr;
        used += n;
        return p;
    }
    bool measuring() const noexcept { return base == nullptr; }
    size_t size() const noexcept    { return used; }
private:
    double* base; size_t capacity; size_t used = 0;
};

// Power-of-two circular buffer. at(0) is the most recently written sample.
class DelayLine
{
public:
    void attach (Arena& a, int maxDelay) noexcept
    {
        int n = 16;
        while (n < maxDelay + 8) n <<= 1;
        buf = a.take ((size_t) n);
        mask = n - 1; w = 0; maxLen = n - 8;
    }
    void write (double x) noexcept     { w = (w + 1) & mask; buf[w] = x; }
    double at (int d) const noexcept   { return buf[(w - d) & mask]; }

    double linear (double d) const noexcept
    {
        const int i = (int) d; const double f = d - i;
        const double a = at (i);
        return a + f * (at (i + 1) - a);
    }
    // 4-point Lagrange. |H| <= 1 for the centre interval, so it is safe inside a feedback loop.
    double cubic (double d) const noexcept
    {
        const int i = (int) d; const double f = d - i;
        if (i < 1) return linear (d);
        const double ym = at (i - 1), y0 = at (i), y1 = at (i + 1), y2 = at (i + 2);
        const double fm = f - 1.0, f2 = f - 2.0, fp = f + 1.0;
        return -f * fm * f2 * (1.0 / 6.0) * ym + fp * fm * f2 * 0.5 * y0
               - fp * f * f2 * 0.5 * y1 + fp * f * fm * (1.0 / 6.0) * y2;
    }
    int limit() const noexcept { return maxLen; }
private:
    double* buf = nullptr;
    int mask = 0, w = 0, maxLen = 0;
};

// Delay time that glides to its target instead of jumping, so size and delay edits do not click.
// It lands on an exact integer, which makes the read lossless when nothing is moving.
class GlideTime
{
public:
    void snap (double target) noexcept { goal = cur = target; pos = target; inc = 0.0; first = false; }
    void setTarget (double t) noexcept { goal = t; if (first) snap (t); }
    void reset() noexcept              { first = true; }
    // Called once per control segment. `offset` is modulation in samples.
    void advance (int n, double coef, double offset, double maxDelay) noexcept
    {
        const double maxStep = 0.5 * n;
        const double diff = goal - cur;
        cur = std::abs (diff) < 0.01 ? goal : cur + clampd (diff * coef, -maxStep, maxStep);
        const double dest = clampd (cur + offset, 1.0, maxDelay);
        inc = (dest - pos) / n;
        if (inc == 0.0) pos = dest;
        frac = inc != 0.0 || pos != std::floor (pos);
        end = dest;
    }
    double next() noexcept        { pos += inc; return pos; }
    void finish() noexcept        { pos = end; }
    bool fractional() const noexcept { return frac; }
    double value() const noexcept { return pos; }
private:
    double goal = 1, cur = 1, pos = 1, inc = 0, end = 1; bool first = true, frac = false;
};

class Allpass
{
public:
    void attach (Arena& a, int maxLen) noexcept { line.attach (a, maxLen + 2); time.reset(); }
    void setLength (double n) noexcept { time.setTarget (std::floor (clampd (n, 2.0, line.limit() - 4.0) + 0.5)); }
    void advance (int n, double coef, double offset) noexcept { time.advance (n, coef, offset, line.limit() - 4.0); }
    void finish() noexcept { time.finish(); }
    double process (double x, double g) noexcept
    {
        const double d = time.next() - 1.0;
        const double z = time.fractional() ? line.cubic (d) : line.at ((int) d);
        const double v = x - g * z;
        line.write (v);
        return z + g * v;
    }
private:
    DelayLine line; GlideTime time;
};
} // namespace a90
