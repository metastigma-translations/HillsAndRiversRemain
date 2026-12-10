#pragma once

// SDL3-to-game-runtime bridge. This adapter composes the platform event loop
// with the platform-neutral GameEngineRuntime without adding SDL types to core.

#include "sdl3_application.hpp"
#include "../../core/engine/game_engine_runtime.hpp"

#include <cstdint>
#include <optional>

namespace hills_and_rivers::platform::sdl3 {

// Application-specific input and graphics-lifecycle behavior remains owned by
// the game/platform implementation. No game action is inferred from raw input.
class GamePlatformServices {
public:
    virtual ~GamePlatformServices() = default;

    virtual void onPlatformEvent(const PlatformEvent& event) = 0;
    virtual void cancelTransientInput() = 0;
    virtual void onSurfaceRestored(SDL_Window* window) = 0;
};

// This is the concrete composition point expected by Application::start().
// Each SDL iteration reaches GameEngineRuntime::runFrame exactly once through
// onFrame(); update/draw ordering remains owned by the native-derived runtime.
class GameApplicationHost final : public ApplicationHost {
public:
    GameApplicationHost(
        engine::GameEngineRuntime& runtime,
        engine::GameEngineHost& gameHost,
        GamePlatformServices& platformServices) noexcept
        : runtime_(runtime),
          gameHost_(gameHost),
          platformServices_(platformServices) {}

    void onPlatformEvent(const PlatformEvent& event) override {
        platformServices_.onPlatformEvent(event);
    }

    void cancelTransientInput() override {
        platformServices_.cancelTransientInput();
    }

    void onSurfaceRestored(SDL_Window* window) override {
        platformServices_.onSurfaceRestored(window);
    }

    void onFrame() override {
        lastFrame_ = runtime_.runFrame(gameHost_);
        ++frameCount_;
    }

    [[nodiscard]] std::uint64_t frameCount() const noexcept {
        return frameCount_;
    }

    [[nodiscard]] const std::optional<engine::GameEngineFrameResult>&
    lastFrame() const noexcept {
        return lastFrame_;
    }

private:
    engine::GameEngineRuntime& runtime_;
    engine::GameEngineHost& gameHost_;
    GamePlatformServices& platformServices_;
    std::optional<engine::GameEngineFrameResult> lastFrame_{};
    std::uint64_t frameCount_{0};
};

} // namespace hills_and_rivers::platform::sdl3
