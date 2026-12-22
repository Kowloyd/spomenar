#pragma once
#include "../DSP/Engine.h"

namespace a90
{
// Real-time safe MIDI input: controllers as modulation sources, CC-to-parameter mapping with
// learn, program change, tap/clock tempo. Call handle() from the audio thread.
class MidiHandler
{
public:
    explicit MidiHandler (Engine& e) : engine (e) { for (auto& m : map) m = -1; for (auto& c : assignable) c = 0; assignable[0] = 4; assignable[1] = 11; assignable[2] = 2; assignable[3] = 16; }
    void setChannel (int ch) noexcept { channel = ch; }                    // 0 = omni
    void learn (int param) noexcept { learning = param; }                  // next CC is mapped to it
    int learningParam() const noexcept { return learning; }
    void mapController (int cc, int param) noexcept { if (cc >= 0 && cc < 128) map[(size_t) cc] = param; }
    int mapped (int cc) const noexcept { return cc >= 0 && cc < 128 ? map[(size_t) cc].load() : -1; }
    void setSourceController (int slot, int cc) noexcept { if (slot >= 0 && slot < 4) assignable[(size_t) slot] = cc; }
    // Bank (CC32) and program from the last program change, or -1. Reading clears it.
    int takeProgramChange() noexcept { return program.exchange (-1); }
    double clockTempo() const noexcept { return clockBpm; }                // 0 when no clock is running
    // Parameter moved by a mapped controller since the last call, or -1 (for host/GUI updates).
    int takeMovedParam() noexcept
    {
        if (! anyMoved.exchange (false)) return -1;
        int hit = -1;
        for (int i = 0; i < kNumParams; ++i)
            if (moved[(size_t) i].load()) { if (hit >= 0) { anyMoved = true; break; } hit = i; moved[(size_t) i] = false; }
        return hit;
    }

    // `time` is the absolute sample position; needed for clock tempo only.
    void handle (const uint8_t* d, int size, double time, double fs) noexcept
    {
        if (size < 1) return;
        if (d[0] == 0xF8) { clock (time, fs); return; }
        if (d[0] == 0xFC) { clockBpm = 0; ticks = 0; return; }
        if (d[0] >= 0xF0 || size < 2 || (channel > 0 && (d[0] & 15) != channel - 1)) return;
        const int st = d[0] & 0xF0; const float v2 = size > 2 ? (float) (d[2] & 127) / 127.0f : 0.0f;
        auto src = [&] (Src s, float v) { engine.external().v[(size_t) s].store (v, std::memory_order_relaxed); };
        switch (st)
        {
            case 0x90: if (size > 2 && d[2] > 0) { src (Src::Velocity, v2); src (Src::Note, (float) (d[1] & 127) / 127.0f); } break;
            case 0xD0: src (Src::Aftertouch, (float) (d[1] & 127) / 127.0f); break;
            case 0xE0: if (size > 2) src (Src::PitchBend, (float) ((d[1] & 127) | ((d[2] & 127) << 7)) / 16383.0f); break;
            case 0xC0: program = (bank << 7) | (d[1] & 127); break;
            case 0xB0:
            {
                if (size < 3) break;
                const int cc = d[1] & 127;
                if (cc == 32) { bank = d[2] & 127; break; }
                if (cc >= 120) break;
                if (const int l = learning.exchange (-1); l >= 0) map[(size_t) cc] = l;
                if (cc == 1) src (Src::ModWheel, v2);
                if (cc == 4) src (Src::FootPedal, v2);
                if (cc == 64) src (Src::Foot1, v2);
                if (cc == 66) src (Src::Foot2, v2);
                for (int i = 0; i < 4; ++i) if (assignable[(size_t) i] == cc) src ((Src) ((int) Src::CcA + i), v2);
                if (const int p = map[(size_t) cc]; p >= 0 && p < kNumParams) { engine.setParam (p, lerp (paramTable()[(size_t) p].min, paramTable()[(size_t) p].max, v2)); moved[(size_t) p] = true; anyMoved = true; }
                break;
            }
            default: break;
        }
    }
private:
    void clock (double t, double fs) noexcept
    {
        if (ticks > 0)
        {
            const double dt = t - lastTick;
            if (dt <= 0 || dt > fs) { ticks = 0; clockBpm = 0; }
            else { avg = ticks == 1 ? dt : avg + 0.08 * (dt - avg); if (ticks > 12) clockBpm = clampd (60.0 * fs / (avg * 24.0), 40.0, 400.0); }
        }
        lastTick = t; ++ticks;
    }
    Engine& engine; std::array<std::atomic<int>, 128> map; std::array<std::atomic<int>, 4> assignable;
    std::atomic<int> learning { -1 }, program { -1 }, channel { 0 }; std::array<std::atomic<bool>, kNumParams> moved {}; std::atomic<bool> anyMoved { false }; int bank = 0, ticks = 0; double lastTick = 0, avg = 0; std::atomic<double> clockBpm { 0 };
};
} // namespace a90
