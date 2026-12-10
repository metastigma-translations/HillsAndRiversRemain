#pragma once

// SDL3-to-game-runtime bridge. SDL types remain outside the platform-neutral core.

#include "sdl3_application.hpp"
#include "../../core/engine/manager_runtime.hpp"

#include <cstdint>
#include <optional>

namespace hills_and_rivers::platform::sdl3 {

class GamePlatformServices {
public:
    virtual ~GamePlatformServices() = default;
    virtual void onPlatformEvent(const PlatformEvent& event) = 0;
    virtual void cancelTransientInput() = 0;
    virtual void onSurfaceRestored(SDL_Window* window) = 0;
};

// The SDL host dispatches through the outer Manager. The active ManagedScene
// (normally GameEngineScene) then performs its own GameEngineRuntime update/draw.
class GameApplicationHost final : public ApplicationHost {
public:
    GameApplicationHost(
        engine::ManagerRuntime& manager,
        engine::ManagerRuntimeHost& managerHost,
        GamePlatformServices& platformServices) noexcept
        : manager_(manager),
          managerHost_(managerHost),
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
        lastFrame_ = manager_.runFrame(managerHost_);
        ++frameCount_;
    }

    [[nodiscard]] std::uint64_t frameCount() const noexcept {
        return frameCount_;
    }

    [[nodiscard]] const std::optional<engine::ManagerFrameResult>&
    lastFrame() const noexcept {
        return lastFrame_;
    }

private:
    engine::ManagerRuntime& manager_;
    engine::ManagerRuntimeHost& managerHost_;
    GamePlatformServices& platformServices_;
    std::optional<engine::ManagerFrameResult> lastFrame_{};
    std::uint64_t frameCount_{0};
};

} // namespace hills_and_rivers::platform::sdl3
