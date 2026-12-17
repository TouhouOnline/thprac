#pragma once
#include "hooks.hpp"
#include <cstdint>
#include <memory>
#include "thprac_games_hooks.h"

namespace th15 {
namespace sdl { struct ApplicationState; }
struct GameInput;
}
namespace THPrac::TH15 {
    extern const std::unique_ptr<th15::sdl::ApplicationState>& game_state;
    extern th15::GameInput& game_input;
}

#if defined(MOD_UNIT_Main)
namespace { struct Options; int run(const Options&); }
namespace THPrac::TH15 {
MOD_HOOK_DECL(run, BEFORE_CALL, &th15::desktop::state, 0, 2)
void pace(uint64_t& next, uint64_t interval);
}
#elif defined(MOD_UNIT_BrowserRuntime)
#include "ApplicationState.hpp"
#include "GameInput.hpp"
#ifdef EAGLER_NATIVE_TOUCH
#include <eagler/input/NativeTouch.hpp>
#endif
namespace th15::sdl { namespace {
    bool sample_and_tick();
    extern std::unique_ptr<ApplicationState> app;
    extern GameInput controls;
} }
namespace THPrac::TH15 {
    const std::unique_ptr<th15::sdl::ApplicationState>& game_state = th15::sdl::app;
    th15::GameInput& game_input = th15::sdl::controls;
}
namespace th15::sdl { namespace {
    void process_event(const SDL_Event& event);
#ifdef EAGLER_NATIVE_TOUCH
    void native_controls();
#endif
#ifdef __EMSCRIPTEN__
    double update_period();
#endif
} }
namespace THPrac::TH15 {
#ifdef __EMSCRIPTEN__
MOD_HOOK_DECL(th15::sdl::update_period, MODIFY_RETURN, 1)
double frame_period(double normal);
#endif
#ifdef EAGLER_NATIVE_TOUCH
MOD_HOOK_DECL(th15::sdl::native_controls, MODIFY_ARGS, &eagler::touch::SetGameState)
void touch_state(bool& replay, bool& enabled, bool& selector);
#endif
MOD_HOOK_DECL(th15::sdl::process_event, HEAD)
void pointer_event(const SDL_Event& event);
MOD_HOOK_DECL(th15::sdl::sample_and_tick, BEFORE_STORE, &th15::TitleKeyboard::format)
void filter_keyboard(bool (&keys)[256]);
}
#elif defined(MOD_UNIT_Renderer)
#include "Renderer.hpp"
#include <SDL3/SDL.h>
#endif
