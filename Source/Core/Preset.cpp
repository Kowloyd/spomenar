#include "Preset.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>

namespace a90
{
namespace
{
const char* const kSrcNames[] { "None", "LFO1", "LFO2", "EnvL", "EnvR", "EnvLR", "AREnv", "Latch", "Sw1", "Sw2", "Delay", "SHold",
    "Sine1", "Cosine1", "Square1", "Sawtooth1", "Pulse1", "Triangle1", "Random1", "Sine2", "Cosine2", "Square2", "Sawtooth2", "Pulse2", "Triangle2", "Random2",
    "Sw1&2", "MonoLvl", "LeftLvl", "RightLvl", "On",
    "Adjust", "Custom1", "Custom2", "Custom3", "Custom4", "FootPedal", "Foot1", "Foot2", "ModWheel", "PitchBend", "Velocity", "Note", "Aftertouch",
    "CcA", "CcB", "CcC", "CcD", "Tempo" };
static_assert (sizeof (kSrcNames) / sizeof (char*) == (size_t) Src::Count);

// Number I/O that ignores the user's locale (a decimal comma would corrupt files).
std::string num (double v) { std::ostringstream s; s.imbue (std::locale::classic()); s.precision (9); s << v; return s.str(); }
bool toNum (std::string_view t, double& v)
{
    std::istringstream s { std::string (t) }; s.imbue (std::locale::classic());
    return (s >> v) && std::isfinite (v);
}
std::string_view trim (std::string_view s)
{
    while (! s.empty() && std::isspace ((unsigned char) s.front())) s.remove_prefix (1);
    while (! s.empty() && std::isspace ((unsigned char) s.back())) s.remove_suffix (1);
    return s;
}
std::string lower (std::string_view s) { std::string r (s); for (char& c : r) c = (char) std::tolower ((unsigned char) c); return r; }
std::string oneLine (std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = ' '; return s; }
std::string safeName (const std::string& s)
{
    std::string r; for (char c : s) r += std::isalnum ((unsigned char) c) || c == '-' || c == '_' || c == ' ' ? c : '_';
    return r.empty() ? "preset" : r.substr (0, 80);
}
std::filesystem::path u8path (const std::string& s) { return std::filesystem::path (std::u8string (s.begin(), s.end())); }
bool readFile (const std::filesystem::path& p, std::string& out)
{
    std::ifstream f (p, std::ios::binary); if (! f) return false;
    std::ostringstream s; s << f.rdbuf(); out = s.str(); return out.size() < 32u * 1024 * 1024;
}
}

const char* srcName (Src s) { return kSrcNames[(size_t) s]; }
const char* sourceName (int i) { return kSrcNames[std::clamp (i, 0, kNumSources - 1)]; }
int sourceIndex (std::string_view n) { return (int) srcFromName (n); }
Src srcFromName (std::string_view n)
{
    for (int i = 0; i < (int) Src::Count; ++i) if (n == kSrcNames[i]) return (Src) i;
    return Src::None;
}

std::string serialise (const Preset& p)
{
    std::string o = "[preset]\n";
    auto put = [&] (const char* k, const std::string& v) { if (! v.empty()) o += std::string (k) + "=" + oneLine (v) + "\n"; };
    put ("name", p.name); put ("ref", p.reference); put ("bank", p.bank); put ("category", p.category);
    put ("keywords", p.keywords); put ("desc", p.description); put ("adjust", p.adjustName);
    for (int i = 0; i < 4; ++i) put (("custom" + std::to_string (i + 1)).c_str(), p.customName[i]);
    put ("algorithm", algorithmTable()[(size_t) p.sound.algorithm].name);
    for (int i = 0; i < kNumParams; ++i)
        if (std::abs (p.sound.raw[i] - paramTable()[(size_t) i].def) > 1e-9) put (paramTable()[(size_t) i].id.c_str(), num (p.sound.raw[i]));
    for (int i = 0; i < kNumParams; ++i)
        if (p.sound.beats[i] > 0) put (("beat." + paramTable()[(size_t) i].id).c_str(), num (p.sound.beats[i]));
    for (int i = 0; i < p.sound.numPatches; ++i)
    {
        const Patch& c = p.sound.patch[i]; if (c.dst < 0) continue;
        put ("patch", std::string (srcName (c.src)) + ">" + paramTable()[(size_t) c.dst].id + " " + num (c.lo) + " " + num (c.mid) + " " + num (c.hi) + " " + num (c.ref));
    }
    return o;
}

bool parsePreset (std::string_view text, Preset& out, std::string* error)
{
    Preset p; bool hasAlgorithm = false;
    auto fail = [&] (const std::string& m) { if (error) *error = m; return false; };
    while (! text.empty())
    {
        const size_t e = text.find ('\n');
        const std::string_view line = trim (text.substr (0, e));
        text = e == std::string_view::npos ? std::string_view {} : text.substr (e + 1);
        if (line.empty() || line[0] == '#' || line[0] == '[') continue;
        const size_t eq = line.find ('=');
        if (eq == std::string_view::npos) return fail ("missing '=' in: " + std::string (line));
        const std::string_view k = trim (line.substr (0, eq)), v = trim (line.substr (eq + 1));
        if (k == "name") p.name = v; else if (k == "ref") p.reference = v; else if (k == "bank") p.bank = v;
        else if (k == "category") p.category = v; else if (k == "keywords") p.keywords = v; else if (k == "desc") p.description = v;
        else if (k == "adjust") p.adjustName = v;
        else if (k.size() == 7 && k.substr (0, 6) == "custom" && k[6] >= '1' && k[6] <= '4') p.customName[k[6] - '1'] = v;
        else if (k == "algorithm")
        {
            if (v == "Plate") { p.sound.algorithm = 2; hasAlgorithm = true; }     // name used before 1.0
            for (int i = 0; i < kNumAlgorithms; ++i) if (v == algorithmTable()[(size_t) i].name) { p.sound.algorithm = i; hasAlgorithm = true; }
            if (! hasAlgorithm) return fail ("unknown algorithm: " + std::string (v));
        }
        else if (k == "patch")
        {
            const size_t gt = v.find ('>'), sp = v.find (' ');
            if (gt == std::string_view::npos || sp == std::string_view::npos || sp < gt) return fail ("bad patch: " + std::string (v));
            Patch c; c.src = srcFromName (v.substr (0, gt)); c.dst = findParam (v.substr (gt + 1, sp - gt - 1));
            std::istringstream s { std::string (v.substr (sp)) }; s.imbue (std::locale::classic());
            if (c.src == Src::None || c.dst < 0 || ! (s >> c.lo >> c.mid >> c.hi >> c.ref)
                || ! std::isfinite (c.lo + c.mid + c.hi + c.ref)) return fail ("bad patch: " + std::string (v));
            p.sound.add (c);
        }
        else
        {
            const bool beat = k.substr (0, 5) == "beat."; double x = 0;
            const int id = findParam (beat ? k.substr (5) : k);
            if (id < 0) continue;                                 // written by a newer version: ignore
            if (! toNum (v, x)) return fail ("bad number for " + std::string (k));
            if (beat) { if (paramTable()[(size_t) id].tempo) p.sound.beats[id] = (float) clampd (x, 0.0, 64.0); }
            else p.sound.raw[id] = clampd (x, paramTable()[(size_t) id].min, paramTable()[(size_t) id].max);
        }
    }
    if (! hasAlgorithm) return fail ("no algorithm given");
    out = std::move (p); return true;
}

std::vector<Preset> parseBank (std::string_view t, std::string* error)
{
    std::vector<Preset> r; size_t pos = t.find ("[preset]");
    while (pos != std::string_view::npos)
    {
        const size_t next = t.find ("[preset]", pos + 8); Preset p;
        if (parsePreset (t.substr (pos, next == std::string_view::npos ? next : next - pos), p, error)) r.push_back (std::move (p));
        pos = next;
    }
    return r;
}

// ---------------------------------------------------------------------------------------------
PresetManager::PresetManager() { rescan(); }
PresetManager::PresetManager (std::string f) : folder (std::move (f)) { rescan(); }

void PresetManager::rescan()
{
    list = factoryPresets(); favourites.clear();
    if (folder.empty()) return;
    std::error_code ec; std::vector<std::filesystem::path> files;
    for (auto it = std::filesystem::directory_iterator (u8path (folder), ec); ! ec && it != std::filesystem::directory_iterator(); it.increment (ec))
        if (it->path().extension() == ".a90") files.push_back (it->path());
    std::sort (files.begin(), files.end());
    for (const auto& f : files)
    {
        std::string t; if (! readFile (f, t)) continue;
        for (auto& p : parseBank (t)) { p.factory = false; if (p.bank.empty()) p.bank = "User"; list.push_back (std::move (p)); }
    }
    std::string t; if (readFile (u8path (folder) / "favourites.txt", t)) { std::istringstream s (t); std::string l; while (std::getline (s, l)) if (! l.empty()) favourites.push_back (l); }
}
std::vector<int> PresetManager::search (std::string_view text, std::string_view bank, bool favOnly) const
{
    std::vector<std::string> words; { std::istringstream s (lower (text)); std::string w; while (s >> w) words.push_back (w); }
    std::vector<int> r;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const Preset& p = list[(size_t) i];
        if (! bank.empty() && p.bank != bank) continue;
        if (favOnly && ! isFavourite (i)) continue;
        const std::string hay = lower (p.name + " " + p.keywords + " " + p.category + " " + p.description + " " + p.reference + " " + algorithmTable()[(size_t) p.sound.algorithm].name);
        if (std::all_of (words.begin(), words.end(), [&] (const std::string& w) { return hay.find (w) != std::string::npos; })) r.push_back (i);
    }
    return r;
}
std::vector<std::string> PresetManager::banks() const
{
    std::vector<std::string> r; for (const auto& p : list) if (std::find (r.begin(), r.end(), p.bank) == r.end()) r.push_back (p.bank);
    return r;
}
int PresetManager::find (std::string_view uid) const
{
    for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].uid() == uid) return i;
    return -1;
}
int PresetManager::saveUser (Preset p)
{
    if (folder.empty()) return -1;
    p.factory = false; p.bank = "User"; p.reference.clear(); if (p.category.empty()) p.category = "User";
    std::error_code ec; std::filesystem::create_directories (u8path (folder), ec);
    const auto file = u8path (folder) / (safeName (p.category + " - " + p.name) + ".a90"); auto tmp = file; tmp += ".tmp";
    { std::ofstream f (tmp, std::ios::binary | std::ios::trunc); f << serialise (p); f.flush(); if (! f) return -1; }
    std::filesystem::rename (tmp, file, ec);                      // never leaves a half-written preset
    if (ec) return -1;
    const std::string id = p.uid(); rescan(); return find (id);
}
bool PresetManager::removeUser (int i)
{
    if (i < 0 || i >= (int) list.size() || list[(size_t) i].factory || folder.empty()) return false;
    const Preset& p = list[(size_t) i]; std::error_code ec;
    const bool ok = std::filesystem::remove (u8path (folder) / (safeName (p.category + " - " + p.name) + ".a90"), ec);
    rescan(); return ok;
}
bool PresetManager::exportFile (int i, const std::string& path) const
{
    if (i < 0 || i >= (int) list.size()) return false;
    std::ofstream f (u8path (path), std::ios::binary | std::ios::trunc); f << serialise (list[(size_t) i]); f.flush(); return (bool) f;
}
int PresetManager::importFile (const std::string& path)
{
    std::string t; if (! readFile (u8path (path), t)) return 0;
    int n = 0; for (auto& p : parseBank (t)) if (saveUser (p) >= 0) ++n;
    return n;
}
bool PresetManager::isFavourite (int i) const { return i >= 0 && i < (int) list.size() && std::find (favourites.begin(), favourites.end(), list[(size_t) i].uid()) != favourites.end(); }
void PresetManager::setFavourite (int i, bool on)
{
    if (i < 0 || i >= (int) list.size()) return;
    const std::string id = list[(size_t) i].uid(); favourites.erase (std::remove (favourites.begin(), favourites.end(), id), favourites.end());
    if (on) favourites.push_back (id);
    saveFavourites();
}
void PresetManager::saveFavourites() const
{
    if (folder.empty()) return;
    std::error_code ec; std::filesystem::create_directories (u8path (folder), ec);
    std::ofstream f (u8path (folder) / "favourites.txt", std::ios::binary | std::ios::trunc); for (const auto& s : favourites) f << s << "\n";
}
} // namespace a90
