#include <SDL3/SDL_events.h>
#include "portable/th15/direct_hooks.hpp"
#include "portable/sdl.hpp"
#include "RuntimePaths.hpp"
#include "thprac_launcher_cfg.h"
#include <filesystem>

namespace THPrac {
#if defined(THPRAC_PORTABLE) && !defined(_WIN32)
std::string LauncherGetDataDir() { return th15::sdl::paths::save() + "/"; }
namespace Gui {
const char* LocaleFontPath() {
#ifdef __EMSCRIPTEN__
    return "/unifont.otf";
#else
    return th15::sdl::paths::unifont.c_str();
#endif
}
}
#else
std::wstring LauncherGetDataDir() { return std::filesystem::path(reinterpret_cast<const char8_t*>(th15::sdl::paths::saves.c_str())).wstring() + L"\\"; }
#endif
namespace TH15 {
void filter_keyboard(bool (&keys)[256])
{
    Sdl::filter_keyboard(keys);
}
void pointer_event(const SDL_Event& event)
{
#if defined(EAGLER_NATIVE_TOUCH) || defined(__EMSCRIPTEN__)
    Sdl::pointer_event(event, Sdl::FingerSource::Gestures);
#else
    Sdl::pointer_event(event);
#endif
}

MOD_HOOK(th15::desktop::shutdown, HEAD)
void close_overlay()
{
    Sdl::close_overlay();
    Sdl::enabled = false;
}
}
}
