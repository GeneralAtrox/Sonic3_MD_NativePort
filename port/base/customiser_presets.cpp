// Standalone profiles and presets use the Windows SDK JSON reader.
#include <algorithm>
#include <fstream>
#include <windows.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include "customiser.hpp"
#include "host.h"
#include "host_internal.hpp"
#pragma comment(lib, "windowsapp.lib")

namespace customiser {
namespace {
namespace fs = std::filesystem;
using namespace winrt::Windows::Data::Json;
using winrt::to_hstring;
using winrt::to_string;
const std::vector<std::string> aspects{"4:3", "16:9", "16:10", "21:9", "fit", "auto"};
const std::vector<std::string> scales{"1x", "2x", "3x", "4x", "auto"}, samples{"1x", "2x", "4x"};
fs::path path(const fs::path &relative)
{
    auto root = fs::weakly_canonical(host::data_dir());
    auto file = fs::weakly_canonical(root / relative);
    auto local = file.lexically_relative(root);
    if (local.empty() || *local.begin() == L"..") throw std::runtime_error("Invalid profile path");
    return file;
}

JsonObject read(const fs::path &file)
{
    if (fs::file_size(file) > 8 * 1024 * 1024) throw std::runtime_error("Profile too large");
    std::ifstream in(file, std::ios::binary);
    std::string data{std::istreambuf_iterator<char>(in), {}};
    return JsonObject::Parse(to_hstring(data));
}

void write(const fs::path &file, const std::string &data)
{
    fs::create_directories(file.parent_path());
    auto temp = file;
    temp += L".new";
    if (fs::is_symlink(temp)) throw std::runtime_error("Invalid temporary file");
    std::ofstream out(temp, std::ios::binary);
    out << data;
    out.close();
    if (!out) throw std::runtime_error("Could not write file");
    fs::rename(temp, file);
}

int number(const JsonObject &o, const wchar_t *key)
{
    double v = o.GetNamedNumber(key);
    if (!(v >= 0 && v <= 9999) || static_cast<int>(v) != v) throw std::runtime_error("Invalid setting");
    return static_cast<int>(v);
}

JsonObject section(const JsonObject &o, const winrt::hstring &key)
{
    if (!o.HasKey(key)) o.SetNamedValue(key, JsonObject{});
    return o.GetNamedObject(key);
}

void restore(Model &m, const JsonObject &o, bool preset)
{
    if (number(o, L"version") != 1 || o.GetNamedString(L"revision") != to_hstring(m.revision))
        throw std::runtime_error("Different revision");
    m.selected = to_string(o.GetNamedString(L"name", L""));
    if (o.HasKey(L"display")) {
        auto d = o.GetNamedObject(L"display");
        m.aspect = aspects.at(number(d, L"aspect"));
        m.resolution = scales.at(number(d, L"resolution"));
        if (d.HasKey(L"msaa")) m.msaa = samples.at(number(d, L"msaa"));
    }
    for (auto &s : m.balance) {
        int v = number(o.GetNamedObject(L"balance"), to_hstring(s.id).c_str());
        s.value = std::clamp(v, s.low, s.high);
    }
    auto mix = section(section(o, L"audio"), L"stems");
    for (auto &s : m.stems) {
        if (!mix.HasKey(to_hstring(s.id))) continue;
        auto stem = mix.GetNamedObject(to_hstring(s.id));
        s.value = std::min(200, number(stem, L"percent"));
        s.muted = stem.GetNamedBoolean(L"muted");
    }
    if (preset) for (auto &a : m.addons) {
        auto group = section(o, to_hstring(a.section));
        if (group.HasKey(to_hstring(a.key))) a.checked = a.available && number(group, to_hstring(a.key).c_str()) == 1;
    }
}

JsonObject snapshot(const Model &m, const std::string &name)
{
    JsonObject o;
    auto put = [](const JsonObject &obj, const std::string &key, int value) {
        obj.SetNamedValue(to_hstring(key), JsonValue::CreateNumberValue(value));
    };
    put(o, "version", 1);
    o.SetNamedValue(L"revision", JsonValue::CreateStringValue(to_hstring(m.revision)));
    o.SetNamedValue(L"name", JsonValue::CreateStringValue(to_hstring(name)));
    auto choice = [](const auto &words, const auto &value) {
        auto it = std::find(words.begin(), words.end(), value);
        return static_cast<int>((it == words.end() ? words.end() - 1 : it) - words.begin());
    };
    auto d = section(o, L"display");
    put(d, "aspect", choice(aspects, m.aspect));
    put(d, "resolution", choice(scales, m.resolution));
    put(d, "msaa", choice(samples, m.msaa));
    for (auto &a : m.addons) put(section(o, to_hstring(a.section)), a.key, a.checked);
    for (auto &s : m.balance) put(section(o, L"balance"), s.id, s.value);
    auto mix = section(section(o, L"audio"), L"stems");
    for (auto &s : m.stems) {
        auto stem = section(mix, to_hstring(s.id));
        put(stem, "percent", s.value);
        stem.SetNamedValue(L"muted", JsonValue::CreateBooleanValue(s.muted));
    }
    return o;
}

fs::path preset_path(const std::string &name)
{
    auto w = std::wstring(to_hstring(name));
    if (w.empty() || w.size() > 32 || w.front() == ' ' || w.back() == ' ' ||
        std::any_of(w.begin(), w.end(), [](wchar_t c) { return c < 32 || wcschr(L"<>:\"/\\|?*.", c); }))
        throw std::runtime_error("Invalid preset name");
    std::wstring key = w;
    std::transform(key.begin(), key.end(), key.begin(), towupper);
    if (key == L"CON" || key == L"PRN" || key == L"NUL" || key == L"AUX" || key == L"CONIN$" ||
        key == L"CONOUT$" || key == L"RETAIL DEFAULT" ||
        (key.size() == 4 && (key.starts_with(L"COM") || key.starts_with(L"LPT")) && wcschr(L"0123456789¹²³", key[3])))
        throw std::runtime_error("Reserved name");
    return path(fs::path("presets") / (w + L".json"));
}
} // namespace

void read_profile(Model &m)
{
    try {
        m.revision = port_console.game;
        auto active = path("experience/standalone.json");
        if (fs::exists(active)) restore(m, read(active), false);
        auto dir = path("presets");
        if (fs::is_directory(dir)) for (const auto &entry : fs::directory_iterator(dir)) {
            if (entry.is_regular_file() && !entry.is_symlink() && entry.path().extension() == ".json")
                m.presets.push_back(to_string(entry.path().stem().wstring()));
        }
        std::sort(m.presets.begin(), m.presets.end());
    } catch (...) {
        m.locked = true;
        m.message = "Check experience/standalone.json in the data folder.";
    }
}

bool load_preset(const std::string &name)
{
    try {
        auto next = model;
        next.defaults(true);
        restore(next, read(preset_path(name)), true);
        next.message.clear();
        model = std::move(next);
        return true;
    } catch (...) {
        model.message = "Preset unreadable or for another game revision.";
        return false;
    }
}

bool write_profile(Model &m, const std::string &name)
{
    try {
        if (!name.empty()) {
            auto file = preset_path(name);
            if (fs::exists(file)) throw std::runtime_error("Name taken");
            write(file, to_string(snapshot(m, name).Stringify()));
            m.presets.push_back(name);
            m.selected = name;
            m.dirty = true;
        } else {
            auto active = path("experience/standalone.json");
            write(active, to_string(snapshot(m, m.selected).Stringify()));
        }
        return true;
    } catch (...) {
        m.message = name.empty() ? "Could not save this profile." : "Use a new preset name of up to 32 characters.";
        return false;
    }
}
} // namespace customiser
