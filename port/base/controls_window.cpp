// Like the level editor and frame history, run on the window thread with
// the presentation lock held. Only window events continue to the host.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <SDL3/SDL.h>
#include "third_party/imgui/imgui.h"
#include "third_party/imgui/imgui_impl_dx11.h"
#include "third_party/imgui/imgui_impl_sdl3.h"
#include "host.h"
#include "host_internal.hpp"
#include "controls.hpp"
#include "customiser.hpp"
#include "present.h"

namespace host {
namespace {
bool requested, customise;

void devices()
{
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    controls::set_device(n && ids ? SDL_GetGamepadNameForID(ids[0]) : nullptr);
    SDL_free(ids);
}

void run(SDL_Window *win, void (*event)(const void *))
{
    const auto before = customise ? controls::Settings{} : controls::snapshot();
    if (customise) customiser::open();
    else devices();
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    bool open = true;
    while (open) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (!customise && controls::capture(e)) continue;
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (!customise && (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED)) devices();
            if (e.type == SDL_EVENT_QUIT || (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST)) {
                if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    if (customise) customiser::save();
                    else controls::save_changes(before);
                }
                event(&e);
            }
        }
        if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) {
            SDL_WaitEventTimeout(nullptr, 100);
            continue;
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        open = customise ? customiser::draw() : controls::draw();
        ImGui::Render();
        ID3D11RenderTargetView *rtv = gfx_back_rtv();
        if (!rtv) break;
        g_gfx.ctx->OMSetRenderTargets(1, &rtv, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (FAILED(g_gfx.swap->Present(1, 0))) break;
    }
    g_gfx.ctx->OMSetRenderTargets(0, nullptr, nullptr);
    if (!customise) controls::save_changes(before);
}

} // namespace

void controls_request(bool editor)
{
    requested = true;
    customise = editor;
}
bool controls_wanted() { return requested; }

void controls_run(SDL_Window *win, void (*event)(const void *))
{
    if (win && g_gfx.dev && g_gfx.swap && !ImGui::GetCurrentContext()) {
        input_kbm_menu_open(1);
        mouse_capture_sync();
        ImGui::CreateContext();
        int w = 0, h = 0;
        SDL_GetWindowSize(win, &w, &h);
        controls::init_ui(std::clamp(std::min(w / 1150.f, h / 750.f), 0.8f, 1.6f));
        if (ImGui_ImplSDL3_InitForD3D(win)) {
            if (ImGui_ImplDX11_Init(g_gfx.dev, g_gfx.ctx)) {
                run(win, event);
                ImGui_ImplDX11_Shutdown();
            }
            ImGui_ImplSDL3_Shutdown();
        }
        ImGui::DestroyContext();
        input_kbm_menu_open(0);
    }
    requested = false;
}
} // namespace host
