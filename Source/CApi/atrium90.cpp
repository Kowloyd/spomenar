#include "atrium90.h"
#include "../Core/MidiHandler.h"
#include "../Core/Preset.h"

struct a90_engine { a90::Engine engine; a90::MidiHandler midi { engine }; };
using namespace a90;
namespace { bool okPreset (int i) { return i >= 0 && i < (int) factoryPresets().size(); } bool okParam (int i) { return i >= 0 && i < kNumParams; } }

extern "C" {
a90_engine* a90_create (double sr) { try { auto* e = new a90_engine; e->engine.prepare (sr); return e; } catch (...) { return nullptr; } }
void a90_destroy (a90_engine* e) { delete e; }
void a90_prepare (a90_engine* e, double sr) { if (e) try { e->engine.prepare (sr); } catch (...) {} }
void a90_reset (a90_engine* e) { if (e) e->engine.reset(); }
void a90_process_f32 (a90_engine* e, const float* a, const float* b, float* c, float* d, int n) { if (e && a && b && c && d && n > 0) e->engine.process (a, b, c, d, n); }
void a90_process_f64 (a90_engine* e, const double* a, const double* b, double* c, double* d, int n) { if (e && a && b && c && d && n > 0) e->engine.process (a, b, c, d, n); }
void a90_midi (a90_engine* e, const unsigned char* m, int n) { if (e && m) e->midi.handle (m, n, 0, 48000); }
void a90_set_tempo (a90_engine* e, double b) { if (e) e->engine.setHostTempo (b); }
int a90_param_count (void) { return kNumParams; }
const char* a90_param_id (int i) { return okParam (i) ? paramTable()[(size_t) i].id.c_str() : ""; }
int a90_param_index (const char* s) { return s ? findParam (s) : -1; }
double a90_param_max (int i) { return okParam (i) ? paramTable()[(size_t) i].max : 0; }
double a90_param_min (int i) { return okParam (i) ? paramTable()[(size_t) i].min : 0; }
double a90_get_param (a90_engine* e, int i) { return e && okParam (i) ? e->engine.getParam (i) : 0; }
void a90_set_param (a90_engine* e, int i, double v) { if (e) e->engine.setParam (i, v); }
int a90_algorithm_count (void) { return kNumAlgorithms; }
const char* a90_algorithm_name (int i) { return i >= 0 && i < kNumAlgorithms ? algorithmTable()[(size_t) i].name : ""; }
int a90_algorithm_has_param (int a, int p) { return a >= 0 && a < kNumAlgorithms && okParam (p) && algorithmHasParam (a, p); }
void a90_set_algorithm (a90_engine* e, int a)
{
    if (! e || a < 0 || a >= kNumAlgorithms) return;
    Sound s; s.setDefaults(); s.algorithm = a; for (int i = 0; i < kNumParams; ++i) s.raw[i] = e->engine.getParam (i);
    e->engine.setSound (s);
}
int a90_preset_count (void) { return (int) factoryPresets().size(); }
const char* a90_preset_name (int i) { return okPreset (i) ? factoryPresets()[(size_t) i].name.c_str() : ""; }
const char* a90_preset_info (int i)
{
    static const std::vector<std::string> v = [] { std::vector<std::string> r; for (const auto& p : factoryPresets()) r.push_back (serialise (p)); return r; }();
    return okPreset (i) ? v[(size_t) i].c_str() : "";
}
int a90_load_preset (a90_engine* e, int i) { if (! e || ! okPreset (i)) return 0; e->engine.setSound (factoryPresets()[(size_t) i].sound); return 1; }
int a90_load_preset_text (a90_engine* e, const char* t) { Preset p; if (! e || ! t || ! parsePreset (t, p)) return 0; e->engine.setSound (p.sound); return 1; }
}
