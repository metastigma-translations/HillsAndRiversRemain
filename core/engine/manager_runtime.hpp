#pragma once

// Platform-neutral reconstruction of the native Manager scene dispatch.
// Scene creation/transition animation remains a host responsibility.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <utility>

namespace hills_and_rivers::engine {

class ManagerRuntime;

class ManagedScene {
public:
    virtual ~ManagedScene() = default;
    virtual void update() = 0;
    virtual void draw() = 0;
};

class ManagerRuntimeHost {
public:
    virtual ~ManagerRuntimeHost() = default;

    // The host may update the active scene ID and scene registry while
    // carrying out the native startChangeScene request.
    virtual void startChangeScene(
        ManagerRuntime& manager, std::int32_t requestedSceneId) = 0;
    virtual void updateFps() = 0;
};

enum class ManagerUpdateStatus {
    paused,
    scene_missing,
    updated
};

enum class ManagerDrawStatus {
    paused,
    scene_change_pending,
    scene_missing,
    drawn
};

struct ManagerUpdateResult {
    ManagerUpdateStatus status{ManagerUpdateStatus::scene_missing};
    bool sceneChangeStarted{false};
    std::int32_t activeSceneId{-1};
};

struct ManagerDrawResult {
    ManagerDrawStatus status{ManagerDrawStatus::scene_missing};
    std::int32_t activeSceneId{-1};
};

struct ManagerFrameResult {
    ManagerUpdateResult update{};
    ManagerDrawResult draw{};
};

// Owns the scene table and reproduces the confirmed Manager gates/order:
// pause gate, optional pending scene transition, active-scene update, FPS;
// then, separately, pause/pending-transition gates and active-scene draw.
class ManagerRuntime {
public:
    static constexpr std::int32_t kNoPendingScene = -1;

    [[nodiscard]] bool registerScene(
        std::int32_t sceneId, std::shared_ptr<ManagedScene> scene) {
        if (!scene) {
            return false;
        }
        return scenes_.emplace(sceneId, std::move(scene)).second;
    }

    [[nodiscard]] bool unregisterScene(std::int32_t sceneId) {
        return scenes_.erase(sceneId) != 0;
    }

    [[nodiscard]] bool containsScene(std::int32_t sceneId) const noexcept {
        return scenes_.find(sceneId) != scenes_.end();
    }

    [[nodiscard]] std::size_t sceneCount() const noexcept {
        return scenes_.size();
    }

    void setActiveSceneId(std::int32_t sceneId) noexcept {
        activeSceneId_ = sceneId;
    }

    [[nodiscard]] std::int32_t activeSceneId() const noexcept {
        return activeSceneId_;
    }

    void requestSceneChange(std::int32_t sceneId) noexcept {
        pendingSceneId_ = sceneId;
    }

    [[nodiscard]] std::int32_t pendingSceneId() const noexcept {
        return pendingSceneId_;
    }

    void setPaused(bool paused) noexcept {
        paused_ = paused;
    }

    [[nodiscard]] bool paused() const noexcept {
        return paused_;
    }

    [[nodiscard]] ManagerUpdateResult update(ManagerRuntimeHost& host) {
        if (paused_) {
            return {ManagerUpdateStatus::paused, false, activeSceneId_};
        }

        bool sceneChangeStarted = false;
        if (pendingSceneId_ != kNoPendingScene) {
            const std::int32_t requested = pendingSceneId_;
            host.startChangeScene(*this, requested);
            // Native Manager::update clears +0x11C after startChangeScene returns.
            pendingSceneId_ = kNoPendingScene;
            sceneChangeStarted = true;
        }

        const std::shared_ptr<ManagedScene> scene = findActiveScene();
        if (!scene) {
            return {ManagerUpdateStatus::scene_missing,
                    sceneChangeStarted, activeSceneId_};
        }

        scene->update();
        host.updateFps();
        return {ManagerUpdateStatus::updated,
                sceneChangeStarted, activeSceneId_};
    }

    [[nodiscard]] ManagerDrawResult draw() const {
        if (paused_) {
            return {ManagerDrawStatus::paused, activeSceneId_};
        }
        if (pendingSceneId_ != kNoPendingScene) {
            return {ManagerDrawStatus::scene_change_pending, activeSceneId_};
        }

        const std::shared_ptr<ManagedScene> scene = findActiveScene();
        if (!scene) {
            return {ManagerDrawStatus::scene_missing, activeSceneId_};
        }

        scene->draw();
        return {ManagerDrawStatus::drawn, activeSceneId_};
    }

    [[nodiscard]] ManagerFrameResult runFrame(ManagerRuntimeHost& host) {
        ManagerFrameResult frame{};
        frame.update = update(host);
        frame.draw = draw();
        return frame;
    }

private:
    [[nodiscard]] std::shared_ptr<ManagedScene> findActiveScene() const noexcept {
        const auto found = scenes_.find(activeSceneId_);
        if (found == scenes_.end()) {
            return {};
        }
        return found->second;
    }

    std::unordered_map<std::int32_t, std::shared_ptr<ManagedScene>> scenes_{};
    std::int32_t activeSceneId_{-1};
    std::int32_t pendingSceneId_{kNoPendingScene};
    bool paused_{false};
};

} // namespace hills_and_rivers::engine
