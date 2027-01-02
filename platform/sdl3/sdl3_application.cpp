#include "sdl3_application.hpp"

namespace hills_and_rivers::platform::sdl3 {

bool isWindowFullscreenShortcut(const SDL_KeyboardEvent& event) noexcept {
    if (event.repeat) return false;
    if (event.key == SDLK_F11) return true;
    return event.key == SDLK_RETURN &&
        (event.mod & SDL_KMOD_ALT) != 0;
}

bool toggleWindowFullscreen(SDL_Window* window) noexcept {
    if (window == nullptr) return false;
    const bool currentlyFullscreen =
        (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    return SDL_SetWindowFullscreen(window, !currentlyFullscreen);
}

Application::~Application() { shutdown(); }

bool Application::start(const ApplicationConfig& config, ApplicationHost& host) {
    if (running_ || sdlInitialized_ || window_ != nullptr) {
        lastError_ = "SDL3 application is already started";
        return false;
    }

    lastError_.clear();
    host_ = &host;
    backgrounded_.store(false, std::memory_order_release);
    cancelPending_.store(false, std::memory_order_release);
    resumeGeneration_.store(0, std::memory_order_release);
    observedResumeGeneration_ = 0;

    constexpr SDL_InitFlags initFlags = SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD;
    if (!SDL_Init(initFlags)) {
        lastError_ = SDL_GetError();
        host_ = nullptr;
        return false;
    }
    sdlInitialized_ = true;

    window_ = SDL_CreateWindow(config.title.c_str(), config.width, config.height,
                               config.windowFlags);
    if (window_ == nullptr) {
        lastError_ = SDL_GetError();
        shutdown();
        return false;
    }

    windowId_.store(SDL_GetWindowID(window_), std::memory_order_release);
    watching_ = SDL_AddEventWatch(&Application::eventWatch, this);
    if (!watching_) {
        lastError_ = SDL_GetError();
        shutdown();
        return false;
    }

    running_ = true;
    return true;
}

bool Application::iterate() {
    if (!running_ || host_ == nullptr) return false;

    consumeInputCancellation();

    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || isWindowCloseEvent(event)) {
            running_ = false;
            break;
        }

        if (event.type == SDL_EVENT_KEY_DOWN &&
            isWindowFullscreenShortcut(event.key)) {
            if (!toggleWindowFullscreen(window_)) {
                lastError_ = SDL_GetError();
            }
            continue;
        }

        if (isInputCancellationEvent(event, windowId())) {
            cancelPending_.store(true, std::memory_order_release);
            consumeInputCancellation();
            continue;
        }

        if (backgrounded_.load(std::memory_order_acquire)) continue;

        PlatformEvent translated{};
        if (translateEvent(event, windowId(), translated)) {
            host_->onPlatformEvent(translated);
        }
    }

    if (!running_) return false;
    if (backgrounded_.load(std::memory_order_acquire)) {
        SDL_Delay(20);
        return true;
    }

    const std::uint64_t resumes = resumeGeneration_.load(std::memory_order_acquire);
    if (resumes != observedResumeGeneration_) {
        observedResumeGeneration_ = resumes;
        host_->onSurfaceRestored(window_);
    }

    consumeInputCancellation();
    host_->onFrame();
    return running_;
}

void Application::shutdown() noexcept {
    running_ = false;
    host_ = nullptr;
    if (watching_) {
        SDL_RemoveEventWatch(&Application::eventWatch, this);
        watching_ = false;
    }

    windowId_.store(0, std::memory_order_release);
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    if (sdlInitialized_) {
        SDL_Quit();
        sdlInitialized_ = false;
    }

    backgrounded_.store(false, std::memory_order_release);
    cancelPending_.store(false, std::memory_order_release);
    resumeGeneration_.store(0, std::memory_order_release);
    observedResumeGeneration_ = 0;
}

bool SDLCALL Application::eventWatch(void* userdata, SDL_Event* event) {
    if (userdata != nullptr && event != nullptr) {
        static_cast<Application*>(userdata)->noteWatchedEvent(*event);
    }
    return true;
}

void Application::noteWatchedEvent(const SDL_Event& event) noexcept {
    switch (event.type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        backgrounded_.store(true, std::memory_order_release);
        cancelPending_.store(true, std::memory_order_release);
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        backgrounded_.store(false, std::memory_order_release);
        cancelPending_.store(true, std::memory_order_release);
        resumeGeneration_.fetch_add(1, std::memory_order_acq_rel);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_FINGER_CANCELED:
        if (isInputCancellationEvent(event, windowId())) {
            cancelPending_.store(true, std::memory_order_release);
        }
        break;
    default:
        break;
    }
}

void Application::consumeInputCancellation() noexcept {
    if (cancelPending_.exchange(false, std::memory_order_acq_rel) && host_ != nullptr) {
        host_->cancelTransientInput();
    }
}

bool Application::belongsToWindow(SDL_WindowID id) const noexcept {
    const SDL_WindowID target = windowId();
    return target == 0 || id == target;
}

bool Application::isWindowCloseEvent(const SDL_Event& event) const noexcept {
    return event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED
        && belongsToWindow(event.window.windowID);
}

bool Application::isInputCancellationEvent(
    const SDL_Event& event, SDL_WindowID targetWindow) noexcept {
    const auto belongs = [targetWindow](SDL_WindowID id) noexcept {
        return targetWindow == 0 || id == targetWindow;
    };
    switch (event.type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
        return belongs(event.window.windowID);
    case SDL_EVENT_FINGER_CANCELED:
        return belongs(event.tfinger.windowID);
    default:
        return false;
    }
}

bool Application::translateEvent(const SDL_Event& event,
                                 SDL_WindowID targetWindow,
                                 PlatformEvent& output) noexcept {
    const auto belongs = [targetWindow](SDL_WindowID id) noexcept {
        return targetWindow == 0 || id == targetWindow;
    };

    PlatformEvent next{};
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (!belongs(event.key.windowID)) return false;
        next.type = event.type == SDL_EVENT_KEY_DOWN
            ? PlatformEventType::key_down : PlatformEventType::key_up;
        next.code = static_cast<std::int32_t>(event.key.key);
        next.detail = static_cast<std::int32_t>(event.key.scancode);
        next.modifiers = static_cast<std::int32_t>(event.key.mod);
        next.repeat = event.key.repeat;
        next.deviceId = static_cast<std::uint64_t>(event.key.which);
        break;

    case SDL_EVENT_MOUSE_MOTION:
        if (!belongs(event.motion.windowID)) return false;
        next.type = PlatformEventType::mouse_motion;
        next.deviceId = static_cast<std::uint64_t>(event.motion.which);
        next.code = static_cast<std::int32_t>(event.motion.state);
        next.x = event.motion.x;
        next.y = event.motion.y;
        next.deltaX = event.motion.xrel;
        next.deltaY = event.motion.yrel;
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (!belongs(event.button.windowID)) return false;
        next.type = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
            ? PlatformEventType::mouse_button_down : PlatformEventType::mouse_button_up;
        next.deviceId = static_cast<std::uint64_t>(event.button.which);
        next.code = static_cast<std::int32_t>(event.button.button);
        next.detail = static_cast<std::int32_t>(event.button.clicks);
        next.x = event.button.x;
        next.y = event.button.y;
        break;

    case SDL_EVENT_MOUSE_WHEEL:
        if (!belongs(event.wheel.windowID)) return false;
        next.type = PlatformEventType::mouse_wheel;
        next.deviceId = static_cast<std::uint64_t>(event.wheel.which);
        next.x = event.wheel.x;
        next.y = event.wheel.y;
        next.detail = static_cast<std::int32_t>(event.wheel.direction);
        break;

    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        if (!belongs(event.tfinger.windowID)) return false;
        next.type = event.type == SDL_EVENT_FINGER_DOWN
            ? PlatformEventType::touch_down
            : event.type == SDL_EVENT_FINGER_MOTION
                ? PlatformEventType::touch_motion : PlatformEventType::touch_up;
        next.deviceId = static_cast<std::uint64_t>(event.tfinger.touchID);
        next.contactId = static_cast<std::uint64_t>(event.tfinger.fingerID);
        next.x = event.tfinger.x;
        next.y = event.tfinger.y;
        next.deltaX = event.tfinger.dx;
        next.deltaY = event.tfinger.dy;
        next.pressure = event.tfinger.pressure;
        break;

    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        next.type = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN
            ? PlatformEventType::gamepad_button_down : PlatformEventType::gamepad_button_up;
        next.deviceId = static_cast<std::uint64_t>(event.gbutton.which);
        next.code = static_cast<std::int32_t>(event.gbutton.button);
        break;

    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        next.type = PlatformEventType::gamepad_axis;
        next.deviceId = static_cast<std::uint64_t>(event.gaxis.which);
        next.code = static_cast<std::int32_t>(event.gaxis.axis);
        next.detail = static_cast<std::int32_t>(event.gaxis.value);
        next.x = static_cast<float>(event.gaxis.value);
        break;

    case SDL_EVENT_GAMEPAD_ADDED:
        next.type = PlatformEventType::gamepad_connected;
        next.deviceId = static_cast<std::uint64_t>(event.gdevice.which);
        break;

    case SDL_EVENT_GAMEPAD_REMOVED:
        next.type = PlatformEventType::gamepad_disconnected;
        next.deviceId = static_cast<std::uint64_t>(event.gdevice.which);
        break;

    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (!belongs(event.window.windowID)) return false;
        next.type = PlatformEventType::window_resized;
        next.width = event.window.data1;
        next.height = event.window.data2;
        break;

    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        if (!belongs(event.window.windowID)) return false;
        next.type = PlatformEventType::window_focus_gained;
        break;

    default:
        return false;
    }

    output = next;
    return true;
}

} // namespace hills_and_rivers::platform::sdl3
