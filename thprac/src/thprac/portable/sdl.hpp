#pragma once
#include <atomic>
#include <eagler/thprac/PracticePointer.hpp>

union SDL_Event;
namespace THPrac::Sdl {
// Audio callbacks may observe the gate while the UI starts or shuts down.
inline std::atomic_bool enabled{false};
inline int locale = -1;
inline double interval = 1.0 / 60.0;
void filter_keyboard(bool (&keys)[256]);
void filter_scancodes(unsigned char (&keys)[256]);
void pointer_wheel(float amount);
// A host that calls route_touch already assigns each contact to the game or the UI.
enum class FingerSource { Sdl, Gestures };
void pointer_event(const SDL_Event& event, FingerSource source = FingerSource::Sdl);
void reset_input();
void pointer_position(int type, float x, float y);
bool captures_pointer();
bool captures_keyboard();

enum class PointerHit { None, Tracker, Widget };
PointerHit pointer_hit(float x, float y);
void cancel_pointer();
inline eagler::thprac::PracticePointer touches;

template<class Forward>
void route_touch(unsigned type, int id, float x, float y, bool modal, Forward forward)
{
    using Route = eagler::thprac::PracticePointer::TouchRoute;
    if (!enabled) {
        forward(type, x, y);
        return;
    }
    const float px = x * 640.f, py = y * 480.f;
    auto hit = PointerHit::None;
    if (type == 0) {
        if (touches.cancel(id)) cancel_pointer();
        hit = modal ? PointerHit::Widget : pointer_hit(px, py);
    }
    const auto decision = touches.route_touch(type, id, hit == PointerHit::Widget,
                                              hit == PointerHit::Tracker, px, py);
    switch (decision.route) {
    case Route::Pending:
        return;
    case Route::Tap:
        pointer_position(1, decision.x, decision.y);
        pointer_position(2, px, py);
        return;
    case Route::Ui:
        pointer_position(type == 0 ? 1 : type == 2 ? 2 : 0, px, py);
        return;
    case Route::BeginGame:
        forward(0, decision.x / 640.f, decision.y / 480.f);
        break;
    case Route::Game:
        break;
    }
    forward(type, x, y);
}
void close_overlay();
}
