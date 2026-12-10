#pragma once

// Platform-neutral execution shell for the recovered GameScene control flow.
// SDL, graphics, audio and storage belong in adapters; game rules stay in core.

#include "../game/map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

namespace hills_and_rivers::engine {

inline constexpr std::int32_t kNativeProcessDispatchLast = 22;
inline constexpr std::int32_t kNativeSetProcessLast = 23;
inline constexpr std::size_t kNativeProcessDispatchCount =
    static_cast<std::size_t>(kNativeProcessDispatchLast + 1);

enum class ProcessSelectorStatus {
    success,
    out_of_range
};

enum class ProcessHandlerStatus {
    not_called,
    completed,
    yielded,
    failed
};

enum class SceneUpdateDisposition {
    texture_loading,
    dialog_blocked,
    start_animation,
    script_blocked,
    invalid_process_selector,
    process_handler_missing,
    process_completed,
    process_yielded,
    process_failed
};

struct GameEngineState {
    // Raw Game +0xABC0 gate: Game::update enters GameScene only when > 15.
    std::int32_t gameSceneGateValue{16};
    // Raw Game +0xA7E4 value: updateDialog's nonzero return is bypassed only at 5.
    std::int32_t dialogExceptionValue{0};
    // Raw Game +0xA844 process selector.
    std::int32_t processSelector{0};
};

struct SceneUpdateResult {
    SceneUpdateDisposition disposition{
        SceneUpdateDisposition::invalid_process_selector};
    std::int32_t processSelector{-1};
    ProcessHandlerStatus handlerStatus{ProcessHandlerStatus::not_called};
};

struct GameEngineFrameResult {
    SceneUpdateResult update{};
    bool drawCalled{false};
};

// The host is the seam to the platform and presentation layers. A future SDL3
// adapter implements these operations; no SDL header leaks into the game core.
class GameEngineHost {
public:
    virtual ~GameEngineHost() = default;

    virtual void updateFlagAnimation() = 0;
    // Mirrors updateDialog(): true means the native routine requested an early return.
    virtual bool updateDialog() = 0;
    virtual void loadMapTexture() = 0;
    virtual void updateStartAnimation() = 0;
    virtual void eventCtrl() = 0;
    virtual bool scriptIsRunning() const = 0;
    virtual void drawCurrentScene() = 0;
};

class GameEngineRuntime {
public:
    using ProcessHandler =
        std::function<ProcessHandlerStatus(GameEngineRuntime&, GameEngineHost&)>;

    explicit GameEngineRuntime(
        game::MapState initialMap = game::MapState{},
        std::size_t armySlotCount = 0)
        : mapRuntime_(std::move(initialMap), armySlotCount) {}

    [[nodiscard]] GameEngineState& state() noexcept { return state_; }
    [[nodiscard]] const GameEngineState& state() const noexcept { return state_; }

    [[nodiscard]] game::MapRouteRuntime& mapRuntime() noexcept {
        return mapRuntime_;
    }
    [[nodiscard]] const game::MapRouteRuntime& mapRuntime() const noexcept {
        return mapRuntime_;
    }

    // Native setProcess accepts 0..23, although GameScene's switch dispatches
    // only 0..22. Preserve that distinction instead of silently tightening it.
    [[nodiscard]] ProcessSelectorStatus setProcessSelector(
        std::int32_t process) noexcept {
        if (process < 0 || process > kNativeSetProcessLast) {
            return ProcessSelectorStatus::out_of_range;
        }
        state_.processSelector = process;
        return ProcessSelectorStatus::success;
    }

    // A handler is registered only when its process implementation exists.
    // In particular, an absent handler is reported, never treated as success.
    [[nodiscard]] bool registerProcessHandler(
        std::int32_t process,
        ProcessHandler handler) {
        if (process < 0 || process > kNativeProcessDispatchLast || !handler) {
            return false;
        }
        processHandlers_[static_cast<std::size_t>(process)] = std::move(handler);
        return true;
    }

    [[nodiscard]] bool unregisterProcessHandler(
        std::int32_t process) noexcept {
        if (process < 0 || process > kNativeProcessDispatchLast) {
            return false;
        }
        processHandlers_[static_cast<std::size_t>(process)] = {};
        return true;
    }

    // One Game::update / GameScene pass. This does not impose a synthetic
    // fixed timestep: the platform calls it at the recovered native update
    // boundary. The +0xA690 counter is intentionally outside this first slice;
    // its signed-range reset behavior is not a gameplay scheduling input here.
    [[nodiscard]] SceneUpdateResult update(GameEngineHost& host) {
        if (state_.gameSceneGateValue <= 15) {
            host.loadMapTexture();
            return {SceneUpdateDisposition::texture_loading, -1,
                    ProcessHandlerStatus::not_called};
        }

        host.updateFlagAnimation();

        if (host.updateDialog() && state_.dialogExceptionValue != 5) {
            return {SceneUpdateDisposition::dialog_blocked,
                    state_.processSelector,
                    ProcessHandlerStatus::not_called};
        }

        // Process 8 is a special start-animation path. It bypasses EventCtrl
        // and the active-script gate entirely.
        if (state_.processSelector == 8) {
            host.updateStartAnimation();
            return {SceneUpdateDisposition::start_animation, 8,
                    ProcessHandlerStatus::not_called};
        }

        host.eventCtrl();

        // EventCtrl may advance scripts before this test. Process 20 alone is
        // allowed to continue while a script is still running.
        if (host.scriptIsRunning() && state_.processSelector != 20) {
            return {SceneUpdateDisposition::script_blocked,
                    state_.processSelector,
                    ProcessHandlerStatus::not_called};
        }

        const std::int32_t process = state_.processSelector;
        if (process < 0 || process > kNativeProcessDispatchLast) {
            return {SceneUpdateDisposition::invalid_process_selector, process,
                    ProcessHandlerStatus::not_called};
        }

        ProcessHandler& handler =
            processHandlers_[static_cast<std::size_t>(process)];
        if (!handler) {
            return {SceneUpdateDisposition::process_handler_missing, process,
                    ProcessHandlerStatus::not_called};
        }

        const ProcessHandlerStatus status = handler(*this, host);
        switch (status) {
        case ProcessHandlerStatus::completed:
            return {SceneUpdateDisposition::process_completed, process, status};
        case ProcessHandlerStatus::yielded:
            return {SceneUpdateDisposition::process_yielded, process, status};
        case ProcessHandlerStatus::failed:
            return {SceneUpdateDisposition::process_failed, process, status};
        case ProcessHandlerStatus::not_called:
            break;
        }
        return {SceneUpdateDisposition::process_failed, process,
                ProcessHandlerStatus::failed};
    }

    // Native drawView calls Manager::update before Manager::draw. Drawing
    // still happens when the GameScene pass is blocked by a dialog or script.
    void draw(GameEngineHost& host) {
        host.drawCurrentScene();
    }

    [[nodiscard]] GameEngineFrameResult runFrame(GameEngineHost& host) {
        GameEngineFrameResult frame{};
        frame.update = update(host);
        draw(host);
        frame.drawCalled = true;
        return frame;
    }

private:
    GameEngineState state_{};
    game::MapRouteRuntime mapRuntime_;
    std::array<ProcessHandler, kNativeProcessDispatchCount> processHandlers_{};
};

} // namespace hills_and_rivers::engine
