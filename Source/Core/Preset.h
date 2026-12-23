#pragma once
#include "Program.h"

namespace a90
{
struct Preset
{
    std::string name = "Init", bank, category, keywords, description, reference, adjustName = "ADJUST";
    std::string customName[4];
    bool factory = false;
    Sound sound;
    Preset() { sound.setDefaults(); }
    std::string uid() const { return (factory ? "F:" + reference : "U:" + category) + ":" + name; }
};

// Plain-text format, one "key=value" per line; only values that differ from the defaults are written.
std::string serialise (const Preset&);
bool parsePreset (std::string_view text, Preset& out, std::string* error = nullptr);
std::vector<Preset> parseBank (std::string_view text, std::string* error = nullptr);   // several [preset] blocks

const std::vector<Preset>& factoryPresets();      // 462 programs, see docs/PRESETI.md

// Library with search, favourites and import/export. Message thread only.
class PresetManager
{
public:
    PresetManager();
    explicit PresetManager (std::string userFolder);
    const std::vector<Preset>& all() const noexcept { return list; }
    std::vector<int> search (std::string_view text, std::string_view bank = {}, bool favouritesOnly = false) const;
    std::vector<std::string> banks() const;
    int find (std::string_view uid) const;
    int saveUser (Preset);                        // returns the index, -1 on failure
    bool removeUser (int index);
    bool exportFile (int index, const std::string& path) const;
    int importFile (const std::string& path);     // number of presets added
    bool isFavourite (int index) const;
    void setFavourite (int index, bool);
    void rescan();
private:
    void saveFavourites() const;
    std::string folder; std::vector<Preset> list; std::vector<std::string> favourites;
};
} // namespace a90
