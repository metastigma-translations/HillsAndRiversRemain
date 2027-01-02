#pragma once
#include <SDL3/SDL.h>
#include <atomic>
#include <cstdint>
#include <string>

namespace hills_and_rivers::platform::sdl3 {

enum class PlatformEventType {
    key_down, key_up, mouse_motion, mouse_button_down, mouse_button_up,
    mouse_wheel, touch_down, touch_motion, touch_up, gamepad_button_down,
    gamepad_button_up, gamepad_axis, gamepad_connected, gamepad_disconnected,
    window_resized, window_focus_gained
};

struct PlatformEvent {
    PlatformEventType type{PlatformEventType::key_down};
    std::uint64_t deviceId{0};
    std::uint64_t contactId{0};
    std::int32_t code{0};
    std::int32_t detail{0};
    std::int32_t modifiers{0};
    std::int32_t width{0};
    std::int32_t height{0};
    bool repeat{false};
    float x{0.0F}, y{0.0F}, deltaX{0.0F}, deltaY{0.0F}, pressure{0.0F};
};

struct ApplicationConfig {
    std::string title{"Hills and Rivers Remain"};
    int width{960};
    int height{640};
    SDL_WindowFlags windowFlags{SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY};
};

// F11 and Alt+Enter toggle borderless desktop fullscreen for both the title
// window and the GameApplication-owned Story/Free windows.
[[nodiscard]] bool isWindowFullscreenShortcut(
    const SDL_KeyboardEvent& event) noexcept;
[[nodiscard]] bool toggleWindowFullscreen(SDL_Window* window) noexcept;

class ApplicationHost {
public:
    virtual ~ApplicationHost() = default;
    virtual void onPlatformEvent(const PlatformEvent& event) = 0;
    // Transient gesture cancellation is not the game's explicit cancelArmy/Sally rollback.
    virtual void cancelTransientInput() = 0;
    virtual void onSurfaceRestored(SDL_Window* window) = 0;
    // Called once per SDL iteration; the host owns the game update/draw order and frame limit.
    virtual void onFrame() = 0;
};

class Application {
public:
    Application() = default;
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    ~Application();

    [[nodiscard]] bool start(const ApplicationConfig& config, ApplicationHost& host);
    [[nodiscard]] bool iterate();
    void shutdown() noexcept;

    [[nodiscard]] bool running() const noexcept { return running_; }
    [[nodiscard]] SDL_Window* window() const noexcept { return window_; }
    [[nodiscard]] SDL_WindowID windowId() const noexcept {
        return windowId_.load(std::memory_order_acquire);
    }
    [[nodiscard]] const std::string& lastError() const noexcept { return lastError_; }

    [[nodiscard]] static bool isInputCancellationEvent(
        const SDL_Event& event, SDL_WindowID targetWindow) noexcept;
    [[nodiscard]] static bool translateEvent(
        const SDL_Event& event, SDL_WindowID targetWindow,
        PlatformEvent& output) noexcept;

private:
    static bool SDLCALL eventWatch(void* userdata, SDL_Event* event);
    void noteWatchedEvent(const SDL_Event& event) noexcept;
    void consumeInputCancellation() noexcept;
    [[nodiscard]] bool belongsToWindow(SDL_WindowID id) const noexcept;
    [[nodiscard]] bool isWindowCloseEvent(const SDL_Event& event) const noexcept;

    ApplicationHost* host_{nullptr};
    SDL_Window* window_{nullptr};
    std::atomic<SDL_WindowID> windowId_{0};
    std::atomic<bool> backgrounded_{false};
    std::atomic<bool> cancelPending_{false};
    std::atomic<std::uint64_t> resumeGeneration_{0};
    std::uint64_t observedResumeGeneration_{0};
    std::string lastError_;
    bool sdlInitialized_{false};
    bool watching_{false};
    bool running_{false};
};

} // namespace hills_and_rivers::platform::sdl3
