// One editing session for the native game options.
#pragma once
#include <string>
#include <vector>

namespace customiser {
struct Addon {
    std::string id, label, detail, section, key;
    bool available, live, checked;
    unsigned index;
};
struct Slider {
    std::string id, label;
    int low, high, step, retail, value;
    bool muted = false, advanced = false;
};
struct Model {
    std::vector<Addon> addons;
    std::vector<Slider> balance, stems;
    std::vector<std::string> presets;
    std::string aspect, resolution, msaa, revision, selected, message, body, title;
    bool dirty = false, locked = false, card = false, display = false, has_msaa = false;
    bool pixels = false;
    int output = -1;
    char name[129]{};
    bool isolated() const;
    int enabled() const;
    void defaults(bool enhanced);
    void toggle(Addon &a);
    void quality(const std::string &key, const std::string &value);
};
extern Model model;
void open();
bool draw();
bool save();
void read_profile(Model &m);
bool write_profile(Model &m, const std::string &name);
bool load_preset(const std::string &name);
void restart_display(std::vector<std::wstring> &args);
} // namespace customiser
