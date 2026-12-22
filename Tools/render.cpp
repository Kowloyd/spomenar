// Offline renderer:  a90render <in.wav|impulse|noise> <out.wav> <preset name or ref> [mix 0-100] [tail seconds] [sample rate]
// Reads 16/24/32-bit PCM and 32-bit float WAV, writes 32-bit float WAV. "list" prints the presets.
#include "Core/Preset.h"
#include "DSP/Engine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <fstream>
#include <iterator>
using namespace a90;

static bool loadWav (const char* path, std::vector<float>& l, std::vector<float>& r, double& sr)
{
    std::ifstream f (path, std::ios::binary); std::vector<uint8_t> d ((std::istreambuf_iterator<char> (f)), {});
    if (d.size() < 44 || std::memcmp (d.data(), "RIFF", 4) || std::memcmp (d.data() + 8, "WAVE", 4)) return false;
    auto u32 = [&] (size_t p) { return (uint32_t) d[p] | (uint32_t) d[p + 1] << 8 | (uint32_t) d[p + 2] << 16 | (uint32_t) d[p + 3] << 24; };
    auto u16 = [&] (size_t p) { return (uint32_t) d[p] | (uint32_t) d[p + 1] << 8; };
    uint32_t fmt = 0, ch = 0, bits = 0;
    for (size_t p = 12; p + 8 <= d.size();)
    {
        const size_t n = std::min<size_t> (u32 (p + 4), d.size() - p - 8), b = p + 8;
        if (! std::memcmp (&d[p], "fmt ", 4) && n >= 16) { fmt = u16 (b); ch = u16 (b + 2); sr = u32 (b + 4); bits = u16 (b + 14); if (fmt == 0xFFFE && n >= 26) fmt = u16 (b + 24); }
        if (! std::memcmp (&d[p], "data", 4))
        {
            if (ch == 0 || ! ((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32))) return false;
            const size_t bytes = bits / 8, frames = n / (bytes * ch);
            auto get = [&] (size_t q) -> float {
                if (fmt == 3) { uint32_t u = u32 (q); float v; std::memcpy (&v, &u, 4); return v; }
                if (bits == 16) return (float) (int16_t) u16 (q) / 32768.0f;
                if (bits == 24) return (float) ((int32_t) (((uint32_t) d[q] << 8) | ((uint32_t) d[q + 1] << 16) | ((uint32_t) d[q + 2] << 24)) / 2147483648.0);
                return (float) ((int32_t) u32 (q) / 2147483648.0); };
            for (size_t i = 0; i < frames; ++i) { const size_t q = b + i * bytes * ch; l.push_back (get (q)); r.push_back (get (q + (ch > 1 ? bytes : 0))); }
            return true;
        }
        p = b + n + (n & 1);
    }
    return false;
}
static bool saveWav (const char* path, const std::vector<float>& l, const std::vector<float>& r, double sr)
{
    std::ofstream f (path, std::ios::binary);
    auto w = [&] (uint32_t v, int n) { for (int i = 0; i < n; ++i) f.put ((char) (v >> (8 * i) & 255)); };
    const uint32_t bytes = (uint32_t) l.size() * 8;
    f << "RIFF"; w (36 + bytes, 4); f << "WAVEfmt "; w (16, 4); w (3, 2); w (2, 2); w ((uint32_t) sr, 4); w ((uint32_t) sr * 8, 4); w (8, 2); w (32, 2); f << "data"; w (bytes, 4);
    for (size_t i = 0; i < l.size(); ++i) for (float v : { l[i], r[i] }) { uint32_t u; std::memcpy (&u, &v, 4); w (u, 4); }
    return (bool) f;
}
int main (int argc, char** argv)
{
    if (argc > 1 && ! std::strcmp (argv[1], "list"))
    { for (const auto& p : factoryPresets()) std::printf ("%-8s %-14s %-16s %s\n", p.reference.c_str(), p.name.c_str(), algorithmTable()[(size_t) p.sound.algorithm].name, p.description.c_str()); return 0; }
    if (argc < 4) { std::puts ("a90render <in.wav|impulse|noise> <out.wav> <preset name or ref> [mix] [tail s] [rate]\na90render list"); return 1; }
    const Preset* p = nullptr; for (const auto& q : factoryPresets()) if (q.name == argv[3] || q.reference == argv[3]) { p = &q; break; }
    if (! p) { std::fprintf (stderr, "preset not found: %s\n", argv[3]); return 1; }
    double sr = argc > 6 ? std::atof (argv[6]) : 48000; std::vector<float> l, r;
    if (! std::strcmp (argv[1], "impulse")) { l.assign (64, 0); l[0] = 1; r = l; }
    else if (! std::strcmp (argv[1], "noise")) { Rng g (5); for (int i = 0; i < (int) sr; ++i) { l.push_back ((float) (0.25 * g.bi())); r.push_back ((float) (0.25 * g.bi())); } }
    else if (! loadWav (argv[1], l, r, sr)) { std::fprintf (stderr, "cannot read %s\n", argv[1]); return 1; }
    auto e = std::make_unique<Engine>(); e->setSound (p->sound); e->prepare (sr);
    if (argc > 4) { e->setParam (pMix, std::atof (argv[4])); e->reset(); }
    const double tail = argc > 5 ? std::atof (argv[5]) : std::min (20.0, e->tailSeconds());
    l.resize (l.size() + (size_t) (tail * sr)); r.resize (l.size());
    e->process (l.data(), r.data(), l.data(), r.data(), (int) l.size());
    if (! saveWav (argv[2], l, r, sr)) { std::fprintf (stderr, "cannot write %s\n", argv[2]); return 1; }
    return 0;
}
