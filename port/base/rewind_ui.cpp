// Like the level editor, owns the window and the immediate context only
// while play is paused. The headless shot exercises the same ImGui button.
#include <algorithm>
#include <cstdio>
#include <SDL3/SDL.h>
#include "third_party/imgui/imgui.h"
#include "third_party/imgui/imgui_impl_dx11.h"
#include "third_party/imgui/imgui_impl_sdl3.h"
#include "present.h"
#include "frame_diag.h"
#include "rewind.h"
#include "host.h"

namespace level_ed { void shot(ID3D11RenderTargetView *, const char *); }

namespace {
struct Scrub {
    ID3D11Texture2D *tex = nullptr;
    ID3D11ShaderResourceView *view = nullptr;
    ID3D11RenderTargetView *offscreen = nullptr;
    int index = 0, uploaded = -1, n = frame_history_count();
    ImVec2 button;
    bool open = true;
    const char *result = "";

    ~Scrub()
    {
        if (view) view->Release();
        if (tex) tex->Release();
        if (offscreen) offscreen->Release();
    }

    bool init(bool test)
    {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = THUMB_W, d.Height = THUMB_H;
        d.ArraySize = d.MipLevels = d.SampleDesc.Count = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(g_gfx.dev->CreateTexture2D(&d, nullptr, &tex)) ||
            FAILED(g_gfx.dev->CreateShaderResourceView(tex, nullptr, &view))) return false;
        if (test) {
            d.Width = 1100, d.Height = 720;
            d.BindFlags = D3D11_BIND_RENDER_TARGET;
            ID3D11Texture2D *dst = nullptr;
            if (FAILED(g_gfx.dev->CreateTexture2D(&d, nullptr, &dst))) return false;
            HRESULT hr = g_gfx.dev->CreateRenderTargetView(dst, nullptr, &offscreen);
            dst->Release();
            if (FAILED(hr)) return false;
        }
        index = test ? 0 : n-1;
        return true;
    }

    void draw()
    {
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("Frame history", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) open = false;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) index = std::max(index-1, 0);
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) index = std::min(index+1, n-1);
        int age = n-1-index;
        const u32 *pixels = nullptr;
        const FrameInfo *f = frame_history(age, &pixels);
        if (uploaded != index) {
            g_gfx.ctx->UpdateSubresource(tex, 0, nullptr, pixels, THUMB_W*4, 0);
            uploaded = index;
        }
        const ImVec4 accent{0.35f, 0.88f, 0.83f, 1};
        const u64 now = frame_history(0, nullptr)->time_ms;
        double back = (now - f->time_ms) / 1000.0;
        double span = (now - frame_history(n-1, nullptr)->time_ms) / 1000.0;
        ImGui::TextColored(accent, "PAUSED    /    Scrub last 60 seconds");
        ImGui::SameLine();
        ImGui::TextDisabled("    %s", port_console.game);
        ImGui::Separator();
        float width = ImGui::GetContentRegionAvail().x;
        float height = std::max(60.f, ImGui::GetContentRegionAvail().y-224.f);
        float aspect = f->sw && f->w ? (4.f/3.f)*static_cast<float>(f->w)/static_cast<float>(f->sw) : 16.f/9.f;
        float w = std::min(width, height*aspect);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX()+(width-w)*0.5f);
        ImGui::Image(reinterpret_cast<ImTextureID>(view), {w, w/aspect});
        ImGui::Spacing();
        ImGui::TextColored(accent, "%s%.1f s", back ? "-" : "", back);
        ImGui::SameLine();
        ImGui::Text("    Frame %u    /    VBlank %u", f->frame, f->vb);
        ImGui::SameLine();
        ImGui::TextDisabled("    %d of %d    |    Left / Right to step", index+1, n);
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##history", &index, 0, n-1, "", ImGuiSliderFlags_NoInput);
        ImGui::TextDisabled("%s%.1f s", span ? "-" : "", span);
        ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize("0.0 s").x);
        ImGui::TextDisabled("0.0 s");
        ImGui::Text("%.1f fps     Make p50 / p99   %.2f / %.2f ms     Draws   %llu     Lock   %.2f%%",
                    f->play.fps, f->play.make.p50, f->play.make.p99, f->kit.draws_frame, f->lock.pct);
        ImGui::Text("Audio peak   %.3f     Clipped   %llu     Gaps   %llu     Underruns   %llu",
                    f->sound.peak, f->sound.clipped, f->sound.gaps, f->kit.underruns);
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.04f, 0.42f, 0.39f, 1});
        if (ImGui::Button("Dump this frame") || ImGui::IsKeyPressed(ImGuiKey_F9))
            result = scene_history_dump(age) ? (host_headless() ? "Scene saved" : "Agent prompt copied") : "Check log for dump status";
        ImVec2 pos = ImGui::GetItemRectMin();
        button = {pos.x+10, pos.y+10};
        ImGui::PopStyleColor();
        u32 vb = rewind_checkpoint(f->vb);
        if (rewind_available(1)) {
            ImGui::SameLine();
            ImGui::BeginDisabled(!vb);
            if (ImGui::Button("Resume here")) rewind_resume(vb), open = false;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (vb) ImGui::TextDisabled("at VBlank %u", vb);
            else ImGui::TextDisabled("Outside gameplay history");
        }
        ImGui::SameLine();
        if (ImGui::Button("Return to game")) open = false;
        ImGui::TextColored(accent, "%s", result);
        ImGui::End();
    }
};
}

extern "C" void rewind_ui(void *window, void (*event)(const void *), const char *shot)
{
    SDL_Window *win = static_cast<SDL_Window *>(window);
    if (!g_gfx.dev || (!shot && (!win || !g_gfx.swap)) || ImGui::GetCurrentContext()) return;
    Scrub s;
    if (!s.n || !s.init(shot != nullptr)) {
        port_log("rewind: no frame history available\n");
        return;
    }
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    if (shot) {
        ImGui::GetPlatformIO().Platform_GetClipboardTextFn = nullptr;
        ImGui::GetPlatformIO().Platform_SetClipboardTextFn = nullptr;
    }
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowPadding = {18, 14};
    style.FramePadding = {12, 6};
    style.FrameRounding = 4;
    style.Colors[ImGuiCol_WindowBg] = {0.055f, 0.073f, 0.10f, 1};
    style.Colors[ImGuiCol_SliderGrab] = {0.35f, 0.88f, 0.83f, 1};
    if (!io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 17))
        io.Fonts->AddFontDefault();
    bool platform = !shot && ImGui_ImplSDL3_InitForD3D(win);
    bool renderer = (platform || shot) && ImGui_ImplDX11_Init(g_gfx.dev, g_gfx.ctx);
    ID3D11RenderTargetView *old[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
    ID3D11DepthStencilView *depth = nullptr;
    if (shot) g_gfx.ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old, &depth);
    bool relative = platform && SDL_GetWindowRelativeMouseMode(win);
    if (relative) SDL_SetWindowRelativeMouseMode(win, false);
    for (int step = 0; renderer && s.open; step++) {
        if (platform) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                ImGui_ImplSDL3_ProcessEvent(&e);
                if (e.type == SDL_EVENT_QUIT || (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST)) event(&e);
            }
            if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) {
                SDL_WaitEventTimeout(nullptr, 100);
                continue;
            }
        }
        ImGui_ImplDX11_NewFrame();
        if (platform) ImGui_ImplSDL3_NewFrame();
        else {
            io.DisplaySize = {1100, 720};
            io.DeltaTime = 1.f/60;
            if (step == 1) io.AddMousePosEvent(s.button.x, s.button.y);
            if (step == 2 || step == 3) io.AddMouseButtonEvent(0, step == 2);
        }
        ImGui::NewFrame();
        s.draw();
        ImGui::Render();
        ID3D11RenderTargetView *rtv = shot ? s.offscreen : gfx_back_rtv();
        if (!rtv) break;
        g_gfx.ctx->OMSetRenderTargets(1, &rtv, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (shot) {
            if (step == 4) {
                level_ed::shot(rtv, shot);
                port_log("scrub: %d frames, %s\n", s.n, s.result);
                break;
            }
        } else if (FAILED(g_gfx.swap->Present(1, 0))) break;
    }
    g_gfx.ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old, depth);
    for (auto *p : old) if (p) p->Release();
    if (depth) depth->Release();
    if (relative) SDL_SetWindowRelativeMouseMode(win, true);
    if (renderer) ImGui_ImplDX11_Shutdown();
    if (platform) ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}
