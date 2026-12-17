#include "sdl.hpp"
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_opengl3.h"
#include <SDL3/SDL.h>
#include <eagler/input/SdlWindowInput.hpp>
#include <eagler/presentation/SdlGameViewport.hpp>
#include <eagler/thprac/PracticeSdlKeyboard.hpp>
#include <cstring>
#include <cfloat>
#include <cmath>
#include <deque>
#include <algorithm>
#include "thprac_gui_impl_win32.h"
#include "thprac_games.h"
#include "thprac_games_hooks.h"

namespace THPrac {
static bool previous[256];
namespace Sdl {

void filter_keyboard(bool (&keys)[256])
{
    if (!g_gameGuiContext) return;
    std::copy_n(keys,256,previous);
    if (!g_input_opt.g_enable_keyhook) return;
    GetKeyboardState_Changed(keys);
}

void filter_scancodes(unsigned char (&keys)[256])
{
    // DirectInput keyboard snapshots use set 1 scan codes and the high bit.
    static constexpr unsigned char vk[256] = {
        0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', 189, 187, 8, 9,
        'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', 219, 221, 13, 162, 'A', 'S',
        'D', 'F', 'G', 'H', 'J', 'K', 'L', 186, 222, 192, 160, 220, 'Z', 'X', 'C', 'V',
        'B', 'N', 'M', 188, 190, 191, 161, 106, 164, 32, 20, 112, 113, 114, 115, 116,
        117, 118, 119, 120, 121, 144, 145, 103, 104, 105, 109, 100, 101, 102, 107, 97,
        98, 99, 96, 110, 0, 0, 226, 122, 123,
    };
    static constexpr unsigned char extended[][2] {
        { 0x9d, 163 }, { 0xb5, 111 }, { 0xb8, 165 }, { 0xc5, 19 }, { 0xc7, 36 },
        { 0xc8, 38 }, { 0xc9, 33 }, { 0xcb, 37 }, { 0xcd, 39 }, { 0xcf, 35 },
        { 0xd0, 40 }, { 0xd1, 34 }, { 0xd2, 45 }, { 0xd3, 46 },
    };
    bool input[256]{};
    for (int i = 0; i < 256; ++i)
        if (vk[i]) input[vk[i]] = (keys[i] & 0x80) != 0;
    for (auto [scan, key] : extended) input[key] = (keys[scan] & 0x80) != 0;
    input[16] = input[160] || input[161];
    input[17] = input[162] || input[163];
    input[18] = input[164] || input[165];
    filter_keyboard(input);
    for (int i = 0; i < 256; ++i)
        if (vk[i]) keys[i] = input[vk[i]] ? 0x80 : 0;
    for (auto [scan, key] : extended) keys[scan] = input[key] ? 0x80 : 0;
}
}

namespace {
struct Pointer {
    struct Sample { ImVec2 pos; bool down; };
    ImVec2 pos{-FLT_MAX,-FLT_MAX};
    bool down=false;
    SDL_TouchID touch=0;
    SDL_FingerID finger=0;
    float wheel=0, horizontal=0;
    std::deque<Sample> pending;

    void button(bool pressed) {
        if (pressed==down) return;
        if (pending.size()>=64) { *this={}; return; }
        down=pressed;
        pending.push_back({pos,down});
    }
};
Pointer pointer;
}

namespace Gui {
void ImplWin32UpdateMousePos(bool)
{
    auto& io = ImGui::GetIO();
    std::copy_n(previous, 256, io.KeysDown);
    eagler::thprac::sdl_keyboard_frame(io);
    for (int i = 0; i < 256; ++i) io.KeysDown[i] |= previous[i];
    auto& p = pointer;
    // ImGui 1.82 polls once per frame. A drag ends after its final position reaches the active widget.
    Pointer::Sample sample{p.pos, p.down};
    if (!p.pending.empty()) {
        sample = p.pending.front();
        if (!sample.down && io.MouseDown[0] &&
            (sample.pos.x != io.MousePos.x || sample.pos.y != io.MousePos.y))
            sample.down = true;
        else p.pending.pop_front();
    }
    io.MousePos = sample.pos;
    io.MouseDown[0] = sample.down;
    io.MouseWheel += p.wheel;
    io.MouseWheelH += p.horizontal;
    p.wheel = p.horizontal = 0;
}
}

namespace Sdl {
void reset_input() {
    std::fill_n(previous,256,false);
    g_input_opt.reset();
    g_fast_re_opt.fast_retry_count_down=0;
    touches.reset();
    cancel_pointer();
    if (g_gameGuiContext) {
        auto& io = g_gameGuiContext->IO;
        std::fill_n(io.KeysDown, IM_ARRAYSIZE(io.KeysDown), false);
        io.KeyCtrl = io.KeyShift = io.KeyAlt = io.KeySuper = false;
        io.InputQueueCharacters.clear();
    }
}

void cancel_pointer()
{
    pointer = {};
    if (!g_gameGuiContext) return;
    auto* saved = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(g_gameGuiContext);
    auto& io = ImGui::GetIO();
    io.MouseDown[0] = false;
    io.MousePos = {-FLT_MAX, -FLT_MAX};
    io.MouseWheel = io.MouseWheelH = 0;
    // A canceled drag is not a release over the last hovered button.
    if (g_gameGuiContext->ActiveIdSource == ImGuiInputSource_Mouse)
        ImGui::ClearActiveID();
    ImGui::SetCurrentContext(saved);
}

PointerHit pointer_hit(float x, float y)
{
    if (!g_gameGuiContext) return PointerHit::None;
    const auto& context = *g_gameGuiContext;
    if (context.OpenPopupStack.Size) return PointerHit::Widget;
    for (int i = context.Windows.Size - 1; i >= 0; --i) {
        const auto* window = context.Windows[i];
        if (!window->Active || window->Hidden || (window->Flags & ImGuiWindowFlags_NoMouseInputs)
            || !window->OuterRectClipped.Contains({x, y})) continue;
        return std::strcmp(window->Name, "igi") == 0 ? PointerHit::Tracker : PointerHit::Widget;
    }
    return PointerHit::None;
}

void pointer_position(int type, float x, float y) {
    if (!g_gameGuiContext || !std::isfinite(x) || !std::isfinite(y)) return;
    pointer.pos = {x, y};
    if (type == 1 || type == 2) pointer.button(type == 1);
}

void pointer_wheel(float amount)
{
    if (g_gameGuiContext && std::isfinite(amount)) pointer.wheel += amount;
}

bool captures_pointer() {
    return g_gameGuiContext && g_gameGuiContext->IO.WantCaptureMouse;
}

bool captures_keyboard() {
    return g_gameGuiContext && g_gameGuiContext->IO.WantTextInput;
}

void pointer_event(const SDL_Event& event, FingerSource source) {
    if (!g_gameGuiContext || !eagler::input::IsGameWindowEvent(event)) return;
    auto& p=pointer;
    switch (event.type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        reset_input();
        return;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if (!p.down) p.pos={-FLT_MAX,-FLT_MAX};
        return;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: {
        if (source == FingerSource::Gestures) return;
        const auto& t=event.tfinger;
        if (t.touchID==SDL_MOUSE_TOUCHID) return;
        if (event.type==SDL_EVENT_FINGER_CANCELED) {
            if (p.touch==t.touchID && p.finger==t.fingerID) cancel_pointer();
            return;
        }
        if (!std::isfinite(t.x) || !std::isfinite(t.y)) {
            if (event.type==SDL_EVENT_FINGER_UP && p.touch==t.touchID && p.finger==t.fingerID)
                cancel_pointer();
            return;
        }
        const auto view=eagler::presentation::SdlGameViewport(SDL_GL_GetCurrentWindow());
        const float x=view.TouchX(t.x), y=view.TouchY(t.y);
        if (event.type==SDL_EVENT_FINGER_DOWN) {
            if (x<0 || x>=1 || y<0 || y>=1) return;
            if (p.down) return;
            p.touch=t.touchID;
            p.finger=t.fingerID;
        } else if (!p.touch || p.touch!=t.touchID || p.finger!=t.fingerID) return;
        p.pos={x*640.f,y*480.f};
        if (event.type!=SDL_EVENT_FINGER_MOTION) p.button(event.type==SDL_EVENT_FINGER_DOWN);
        if (event.type==SDL_EVENT_FINGER_UP) {
            p.touch=p.finger=0;
            p.pos={-FLT_MAX,-FLT_MAX};
        }
        return;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (!p.touch && event.wheel.which!=SDL_TOUCH_MOUSEID) {
            const float direction=event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f;
            p.wheel+=direction*event.wheel.y;
            p.horizontal+=direction*event.wheel.x;
        }
        return;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const bool motion=event.type==SDL_EVENT_MOUSE_MOTION;
        if (p.touch || (motion ? event.motion.which : event.button.which)==SDL_TOUCH_MOUSEID) return;
        if (!motion && event.button.button!=SDL_BUTTON_LEFT) return;
        float x=motion?event.motion.x:event.button.x, y=motion?event.motion.y:event.button.y;
        if (!std::isfinite(x) || !std::isfinite(y) ||
            !eagler::presentation::GamePointer(SDL_GL_GetCurrentWindow(),x,y)) {
            if (event.type==SDL_EVENT_MOUSE_BUTTON_UP) cancel_pointer();
            return;
        }
        if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN && (x<0 || x>=640 || y<0 || y>=480)) return;
        p.pos={x,y};
        if (!motion) p.button(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN);
        return;
    }
    }
}

void close_overlay() {
    if (!g_gameGuiContext) return;
    auto* saved=ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(g_gameGuiContext);
    SSS::ReleaseTexture();
    ReleaseCursor();
    Gui::ImplWin32Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext(g_gameGuiContext);
    if (saved!=g_gameGuiContext) ImGui::SetCurrentContext(saved);
    g_gameGuiContext=nullptr;
    reset_input();
}
}
}
