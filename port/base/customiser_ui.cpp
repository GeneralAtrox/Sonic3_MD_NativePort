// The same full-window SDL / ImGui session as Input > Controls.
#include <algorithm>
#include "third_party/imgui/imgui.h"
#include "controls.hpp"
#include "customiser.hpp"
#include "host.h"
#include "host_internal.hpp"

namespace customiser {
namespace {
constexpr ImVec4 accent{0.39f, 0.86f, 0.80f, 1}, muted{0.65f, 0.70f, 0.78f, 1};
constexpr ImVec4 teal{0.04f, 0.39f, 0.37f, 1}, panel{0.093f, 0.115f, 0.154f, 1};
float em(float value) { return ImGui::GetFontSize() * value; }
float room() { return ImGui::GetContentRegionAvail().x; }

void mark()
{
    model.dirty = true;
    model.message.clear();
    model.selected.clear();
}

void presets()
{
    ImGui::SetNextItemWidth(em(11));
    if (ImGui::BeginCombo("##Preset", model.selected.empty() ? "Presets" : model.selected.c_str())) {
        if (ImGui::Selectable("Author's Selection")) model.defaults(true);
        if (ImGui::Selectable("Original")) model.defaults(false);
        for (const auto &name : model.presets) {
            if (ImGui::Selectable(name.c_str(), name == model.selected)) {
                load_preset(name);
                break;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Save preset...")) {
        model.name[0] = 0;
        model.message.clear();
        ImGui::OpenPopup("Save preset");
    }
    if (ImGui::BeginPopupModal("Save preset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(em(20));
        bool enter = ImGui::InputTextWithHint("##Name", "Preset name", model.name, sizeof model.name,
                                              ImGuiInputTextFlags_EnterReturnsTrue);
        if (!model.message.empty()) ImGui::TextColored(muted, "%s", model.message.c_str());
        if ((ImGui::Button("Save") || enter) && *model.name && write_profile(model, model.name)) {
            model.message = "Preset saved";
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void master()
{
    int count = model.enabled();
    int total = static_cast<int>(std::count_if(model.addons.begin(), model.addons.end(), [](auto &a) { return a.available; }));
    bool on = count != 0;
    float h = em(3.9f);
    auto p = ImGui::GetCursorScreenPos();
    float w = room();
    auto color = on ? ImVec4{0.064f, 0.17f, 0.185f, 1} : panel;
    ImGui::GetWindowDrawList()->AddRectFilled(p, {p.x + w, p.y + h}, ImGui::GetColorU32(color), em(.45f));
    ImGui::GetWindowDrawList()->AddRectFilled(p, {p.x + em(.22f), p.y + h}, ImGui::GetColorU32(on ? accent : muted), em(.1f));
    ImGui::SetCursorScreenPos({p.x + em(.9f), p.y + em(.45f)});
    ImGui::BeginDisabled(!total);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4{0.18f, 0.23f, 0.30f, 1});
    if (ImGui::Checkbox("Author's Selection", &on)) {
        mark();
        model.defaults(on);
    }
    ImGui::SetItemDefaultFocus();
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    if (w > em(23)) {
        std::string label = !count ? "Original" : std::to_string(count) + " of " + std::to_string(total) + " enabled";
        ImGui::SameLine(w - ImGui::CalcTextSize(label.c_str()).x - em(1));
        ImGui::TextColored(on ? accent : muted, "%s", label.c_str());
    }
    ImGui::SetCursorScreenPos({p.x + em(.95f), p.y + em(2.35f)});
    ImGui::TextColored(muted, "%s", w < em(32) ? "Toggle all native improvements." :
        "Turn on curated improvements or turn off to restore original settings.");
    ImGui::SetCursorScreenPos({p.x, p.y + h});
    ImGui::Dummy({0, em(.25f)});
}

void improvements()
{
    controls::section_text("Native improvements");
    for (auto &a : model.addons) {
        ImGui::PushID(a.id.c_str());
        bool value = a.checked;
        ImGui::BeginDisabled(!a.available);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4{0.145f, 0.18f, 0.23f, 1});
        if (ImGui::Checkbox(a.label.c_str(), &value)) {
            mark();
            model.toggle(a);
        }
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        ImGui::Indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PushStyleColor(ImGuiCol_Text, muted);
        if (!a.available) ImGui::TextWrapped("Unavailable. %s", a.detail.c_str());
        else if (!a.live) ImGui::TextWrapped("%s Applies after restart.", a.detail.c_str());
        else if (!a.detail.empty()) ImGui::TextWrapped("%s", a.detail.c_str());
        ImGui::PopStyleColor();
        ImGui::Unindent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::Separator();
        ImGui::PopID();
    }
}

void combo(const char *label, const char *key, const std::string &current, std::initializer_list<const char *> entries)
{
    auto text = [](const std::string &s) {
        return s == "auto" ? "Automatic" : s == "fit" ? "Fit window" : s.c_str();
    };
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(key);
    if (ImGui::BeginCombo("##choice", text(current))) {
        for (auto value : entries)
            if (ImGui::Selectable(text(value), current == value)) {
                mark();
                model.quality(key, value);
            }
        ImGui::EndCombo();
    }
    ImGui::PopID();
}

void display()
{
    controls::section_text("Display");
    if (model.display)
        combo("Aspect ratio", "aspect", model.aspect, {"auto", "4:3", "16:9", "16:10", "21:9", "fit"});
    else combo("Aspect ratio", "aspect", model.aspect, {"fit", "4:3", "16:9", "16:10", "21:9"});
    if (model.display) combo("Internal resolution", "internal-res", model.resolution, {"auto", "1x", "2x", "3x", "4x"});
    if (model.has_msaa) combo("Anti-aliasing (MSAA)", "msaa", model.msaa, {"1x", "2x", "4x"});
    ImGui::TextUnformatted("Output resolution");
    auto label = host::resolution_label(static_cast<unsigned>(model.output));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##output", label ? label : "Custom")) {
        for (int i = 0; auto name = host::resolution_label(static_cast<unsigned>(i)); ++i)
            if (ImGui::Selectable(name, model.output == i)) model.output = i, mark();
        ImGui::EndCombo();
    }
    ImGui::Spacing();
}

void sliders(std::vector<Slider> &rows, bool audio)
{
    controls::section_text(audio ? "Audio mixer" : "Game balance");
    ImGui::TextDisabled("%s", audio ? "100% is the original mix." : "Changes use a separate save profile.");
    bool advanced = false;
    for (auto &s : rows) {
        if (s.advanced && !advanced) {
            advanced = true;
            if (!ImGui::CollapsingHeader("Advanced channels")) break;
        }
        ImGui::PushID(s.id.c_str());
        ImGui::TextUnformatted(s.label.c_str());
        if (audio) {
            ImGui::SameLine();
            if (ImGui::Checkbox("Mute", &s.muted)) mark();
        }
        ImGui::SetNextItemWidth(-1);
        int index = (s.value - s.low) / s.step;
        int steps = (s.high - s.low + s.step - 1) / s.step;
        std::string label = std::to_string(s.value) + "%%";
        if (ImGui::SliderInt("##level", &index, 0, steps, label.c_str(), ImGuiSliderFlags_NoInput)) {
            s.value = std::min(s.high, s.low + index * s.step);
            mark();
        }
        ImGui::PopID();
    }
    ImGui::Spacing();
}
} // namespace

bool draw()
{
    bool close = !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
                 (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false));
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("Customise", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    ImGui::BeginDisabled(model.locked);
    float width = room();
    controls::title_text("Customise");
    if (width > em(43) + ImGui::CalcTextSize(model.title.c_str()).x) {
        ImGui::SameLine(0, em(1));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + em(.42f));
        ImGui::TextColored(muted, "%s", model.title.empty() ? port_console.game : model.title.c_str());
    }
    if (width > em(31)) ImGui::SameLine(width - em(18));
    presets();
    ImGui::Spacing();
    if (!model.addons.empty()) master();
    float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    bool split = width >= em(43) && !model.addons.empty();
    if (split) {
        if (ImGui::BeginChild("Native", {width * .55f, -footer}, ImGuiChildFlags_NavFlattened)) improvements();
        ImGui::EndChild();
        ImGui::SameLine();
    }
    if (ImGui::BeginChild("Settings", {0, -footer}, ImGuiChildFlags_NavFlattened)) {
        if (!split && !model.addons.empty()) improvements();
        display();
        if (!model.balance.empty()) sliders(model.balance, false);
        if (!model.stems.empty()) sliders(model.stems, true);
    }
    ImGui::EndChild();
    ImGui::Separator();
    if (ImGui::Button("Reset to Default")) {
        mark();
        model.defaults(true);
        model.output = host::resolution_index();
    }
    ImGui::EndDisabled();
    const char *hint = model.message.empty() ? "Done saves changes. Restart for balance and audio." : model.message.c_str();
    if (ImGui::CalcTextSize(hint).x + em(15) < width) {
        ImGui::SameLine(0, em(1));
        ImGui::TextColored(muted, "%s", hint);
    }
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + width - em(5));
    ImGui::PushStyleColor(ImGuiCol_Button, teal);
    if (ImGui::Button("Done", {em(5), 0})) close = true;
    ImGui::PopStyleColor();
    ImGui::End();
    return !close || !save();
}
} // namespace customiser
