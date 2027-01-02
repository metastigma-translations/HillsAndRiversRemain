#include "../../platform/sdl3/sdl3_application.hpp"
#include <iostream>
#include <string>
using namespace hills_and_rivers::platform::sdl3;

namespace {
bool expect(bool ok, const std::string& message) {
    if (!ok) std::cerr << "[FAIL] " << message << '\n';
    return ok;
}

bool testKeyboard() {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = 7;
    event.key.which = 11;
    event.key.key = static_cast<SDL_Keycode>(97);
    event.key.scancode = SDL_SCANCODE_A;
    event.key.mod = SDL_KMOD_SHIFT;
    event.key.repeat = true;
    PlatformEvent out{};
    return expect(Application::translateEvent(event, 7, out), "keyboard translated")
        && expect(out.type == PlatformEventType::key_down && out.code == 97
                  && out.detail == static_cast<std::int32_t>(SDL_SCANCODE_A)
                  && out.modifiers == static_cast<std::int32_t>(SDL_KMOD_SHIFT)
                  && out.deviceId == 11 && out.repeat, "keyboard fields preserved");
}

bool testFullscreenShortcuts() {
    SDL_KeyboardEvent key{};
    key.key = SDLK_F11;
    if (!expect(isWindowFullscreenShortcut(key), "F11 toggles fullscreen")) {
        return false;
    }
    key.key = SDLK_RETURN;
    key.mod = SDL_KMOD_LALT;
    if (!expect(isWindowFullscreenShortcut(key), "Alt+Enter toggles fullscreen")) {
        return false;
    }
    key.mod = SDL_KMOD_SHIFT;
    if (!expect(!isWindowFullscreenShortcut(key), "Shift+Enter does not toggle")) {
        return false;
    }
    key.key = SDLK_F11;
    key.repeat = true;
    return expect(!isWindowFullscreenShortcut(key),
        "repeated keydown does not toggle fullscreen again");
}

bool testMouseMotion() {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = 7;
    event.motion.which = 21;
    event.motion.state = SDL_BUTTON_LMASK;
    event.motion.x = 143.5F;
    event.motion.y = 82.25F;
    event.motion.xrel = 4.0F;
    event.motion.yrel = -3.0F;
    PlatformEvent out{};
    return expect(Application::translateEvent(event, 7, out), "mouse motion translated")
        && expect(out.type == PlatformEventType::mouse_motion && out.deviceId == 21
                  && out.x == 143.5F && out.y == 82.25F
                  && out.deltaX == 4.0F && out.deltaY == -3.0F,
                  "current and relative mouse positions preserved");
}

bool testTouch() {
    SDL_Event event{};
    event.type = SDL_EVENT_FINGER_MOTION;
    event.tfinger.windowID = 7;
    event.tfinger.touchID = 101;
    event.tfinger.fingerID = 202;
    event.tfinger.x = 0.25F;
    event.tfinger.y = 0.75F;
    event.tfinger.dx = 0.05F;
    event.tfinger.dy = -0.02F;
    event.tfinger.pressure = 0.8F;
    PlatformEvent out{};
    return expect(Application::translateEvent(event, 7, out), "touch motion translated")
        && expect(out.type == PlatformEventType::touch_motion
                  && out.deviceId == 101 && out.contactId == 202
                  && out.x == 0.25F && out.y == 0.75F
                  && out.deltaX == 0.05F && out.deltaY == -0.02F
                  && out.pressure == 0.8F, "touch and finger identity/data preserved");
}

bool testWindowFiltering() {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = 9;
    event.button.button = SDL_BUTTON_LEFT;
    PlatformEvent out{};
    return expect(!Application::translateEvent(event, 7, out),
                  "events from another window are ignored");
}

bool testResizeAndFocus() {
    SDL_Event resized{};
    resized.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
    resized.window.windowID = 7;
    resized.window.data1 = 1920;
    resized.window.data2 = 1080;
    PlatformEvent out{};
    if (!expect(Application::translateEvent(resized, 7, out)
                && out.type == PlatformEventType::window_resized
                && out.width == 1920 && out.height == 1080,
                "drawable pixel size reaches host")) return false;
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    focus.window.windowID = 7;
    return expect(Application::translateEvent(focus, 7, out)
                   && out.type == PlatformEventType::window_focus_gained,
                   "focus gain is distinct from cancellation");
}

bool testGamepad() {
    SDL_Event button{};
    button.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    button.gbutton.which = 31;
    button.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    PlatformEvent out{};
    if (!expect(Application::translateEvent(button, 7, out)
                && out.type == PlatformEventType::gamepad_button_down
                && out.deviceId == 31
                && out.code == static_cast<std::int32_t>(SDL_GAMEPAD_BUTTON_SOUTH),
                "gamepad button reaches host")) return false;

    SDL_Event axis{};
    axis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    axis.gaxis.which = 31;
    axis.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    axis.gaxis.value = 12345;
    if (!expect(Application::translateEvent(axis, 7, out)
                && out.type == PlatformEventType::gamepad_axis
                && out.deviceId == 31
                && out.code == static_cast<std::int32_t>(SDL_GAMEPAD_AXIS_LEFTX)
                && out.detail == 12345 && out.x == 12345.0F,
                "gamepad axis retains raw signed value")) return false;

    SDL_Event removed{};
    removed.type = SDL_EVENT_GAMEPAD_REMOVED;
    removed.gdevice.which = 31;
    return expect(Application::translateEvent(removed, 7, out)
                   && out.type == PlatformEventType::gamepad_disconnected
                   && out.deviceId == 31, "gamepad removal reaches host");
}

bool testInputCancellation() {
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    focus.window.windowID = 7;
    SDL_Event minimized{};
    minimized.type = SDL_EVENT_WINDOW_MINIMIZED;
    minimized.window.windowID = 7;
    SDL_Event touch{};
    touch.type = SDL_EVENT_FINGER_CANCELED;
    touch.tfinger.windowID = 7;
    return expect(Application::isInputCancellationEvent(focus, 7), "focus loss cancels")
        && expect(Application::isInputCancellationEvent(minimized, 7), "minimize cancels")
        && expect(Application::isInputCancellationEvent(touch, 7), "touch cancel cancels")
        && expect(!Application::isInputCancellationEvent(focus, 9),
                  "other window focus loss ignored");
}

bool testCancelledTouchIsNotSyntheticRelease() {
    SDL_Event event{};
    event.type = SDL_EVENT_FINGER_CANCELED;
    event.tfinger.windowID = 7;
    PlatformEvent out{};
    return expect(Application::isInputCancellationEvent(event, 7)
                   && !Application::translateEvent(event, 7, out),
                   "cancelled touch is not converted into touch_up");
}
} // namespace

int main() {
    const bool passed = testKeyboard() && testFullscreenShortcuts()
        && testMouseMotion() && testTouch() && testWindowFiltering()
        && testResizeAndFocus() && testGamepad() && testInputCancellation()
        && testCancelledTouchIsNotSyntheticRelease();
    if (!passed) return 1;
    std::cout << "[PASS] 9 SDL3 platform event test groups\n";
    return 0;
}
