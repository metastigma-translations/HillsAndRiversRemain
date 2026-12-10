#pragma once

// Adapts the Game-specific runtime to the outer Manager scene interface.
// It intentionally keeps update and draw separate: Manager owns their order.

#include "game_engine_runtime.hpp"
#include "manager_runtime.hpp"

#include <optional>

namespace hills_and_rivers::engine {

class GameEngineScene final : public ManagedScene {
public:
    GameEngineScene(GameEngineRuntime& runtime, GameEngineHost& host) noexcept
        : runtime_(runtime), host_(host) {}

    void update() override {
        lastUpdate_ = runtime_.update(host_);
    }

    void draw() override {
        runtime_.draw(host_);
    }

    [[nodiscard]] const std::optional<SceneUpdateResult>&
    lastUpdate() const noexcept {
        return lastUpdate_;
    }

private:
    GameEngineRuntime& runtime_;
    GameEngineHost& host_;
    std::optional<SceneUpdateResult> lastUpdate_{};
};

} // namespace hills_and_rivers::engine
