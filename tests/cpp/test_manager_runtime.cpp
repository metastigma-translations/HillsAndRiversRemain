#include "../../core/engine/game_engine_scene.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

struct RecordingScene final : engine::ManagedScene {
    std::string name;
    std::vector<std::string>& calls;

    RecordingScene(std::string sceneName, std::vector<std::string>& log)
        : name(std::move(sceneName)), calls(log) {}

    void update() override { calls.push_back(name + ".update"); }
    void draw() override { calls.push_back(name + ".draw"); }
};

struct RecordingManagerHost final : engine::ManagerRuntimeHost {
    std::vector<std::string>& calls;
    bool changeActiveScene{false};
    std::int32_t nextActiveScene{-1};
    bool consumeGameResumeMode{false};
    std::optional<std::int32_t> observedGameResumeMode{};
    std::optional<std::int32_t> consumedGameResumeMode{};
    bool typedResumeCallbackCalled{false};

    explicit RecordingManagerHost(std::vector<std::string>& log) : calls(log) {}

    void startChangeScene(engine::ManagerRuntime& manager,
                          std::int32_t requestedSceneId) override {
        calls.push_back("transition:" + std::to_string(requestedSceneId));
        if (requestedSceneId == engine::ManagerRuntime::kGameSceneId) {
            observedGameResumeMode = manager.pendingGameResumeMode();
            if (consumeGameResumeMode) {
                consumedGameResumeMode = manager.consumePendingGameResumeMode();
            }
        }
        if (changeActiveScene) {
            manager.setActiveSceneId(nextActiveScene);
        }
    }

    void startGameResumeScene(
        engine::ManagerRuntime& manager,
        std::int32_t requestedSceneId,
        std::int32_t resumeMode) override {
        typedResumeCallbackCalled = true;
        calls.push_back(
            "resume-transition:" + std::to_string(requestedSceneId) +
            ":" + std::to_string(resumeMode));
        observedGameResumeMode = resumeMode;
        if (consumeGameResumeMode) {
            consumedGameResumeMode = manager.consumePendingGameResumeMode();
        }
        if (changeActiveScene) {
            manager.setActiveSceneId(nextActiveScene);
        }
    }

    void updateFps() override { calls.push_back("fps"); }
};

struct RecordingGameHost final : engine::GameEngineHost {
    std::vector<std::string>& calls;

    explicit RecordingGameHost(std::vector<std::string>& log) : calls(log) {}

    void updateFlagAnimation() override { calls.push_back("game.flags"); }
    bool updateDialog() override {
        calls.push_back("game.dialog");
        return false;
    }
    void loadMapTexture() override { calls.push_back("game.texture"); }
    void updateStartAnimation() override { calls.push_back("game.start"); }
    void eventCtrl() override { calls.push_back("game.event"); }
    bool scriptIsRunning() const override {
        const_cast<RecordingGameHost*>(this)->calls.push_back("game.script");
        return false;
    }
    void drawCurrentScene() override { calls.push_back("game.draw"); }
};

bool callsAre(const std::vector<std::string>& actual,
              std::initializer_list<const char*> expected) {
    if (actual.size() != expected.size()) return false;
    std::size_t i = 0;
    for (const char* item : expected) {
        if (actual[i++] != item) return false;
    }
    return true;
}

bool testManagerUpdateFpsThenDrawOrder() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost host(calls);
    const bool registered = manager.registerScene(
        4, std::make_shared<RecordingScene>("scene4", calls));
    if (!expect(registered, "scene 4 registers")) return false;
    manager.setActiveSceneId(4);

    const auto frame = manager.runFrame(host);
    return expect(frame.update.status == engine::ManagerUpdateStatus::updated
                  && frame.draw.status == engine::ManagerDrawStatus::drawn,
                  "active scene updates and draws")
        && expect(callsAre(calls, {"scene4.update", "fps", "scene4.draw"}),
                  "Manager order is scene update, updateFps, then scene draw");
}

bool testPendingTransitionRunsBeforeLookupAndUpdate() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost host(calls);
    const bool firstRegistered = manager.registerScene(
        1, std::make_shared<RecordingScene>("scene1", calls));
    const bool secondRegistered = manager.registerScene(
        2, std::make_shared<RecordingScene>("scene2", calls));
    if (!expect(firstRegistered && secondRegistered,
                "both transition scenes register")) return false;
    manager.setActiveSceneId(1);
    manager.requestSceneChange(9);
    host.changeActiveScene = true;
    host.nextActiveScene = 2;

    const auto frame = manager.runFrame(host);
    return expect(frame.update.status == engine::ManagerUpdateStatus::updated
                  && frame.update.sceneChangeStarted
                  && frame.update.activeSceneId == 2,
                  "transition callback can switch the active scene before update")
        && expect(frame.draw.status == engine::ManagerDrawStatus::drawn
                  && manager.pendingSceneId() ==
                     engine::ManagerRuntime::kNoPendingScene,
                  "pending request is cleared before the frame's draw phase")
        && expect(callsAre(calls, {"transition:9", "scene2.update",
                                   "fps", "scene2.draw"}),
                  "the newly active scene is the one updated and drawn");
}

bool testStartResumeGameCarriesModeThroughSceneFourTransition() {
    for (const std::int32_t mode : {
             engine::ManagerRuntime::kStoryResumeMode,
             engine::ManagerRuntime::kFreeMapResumeMode}) {
        engine::ManagerRuntime manager;
        std::vector<std::string> calls;
        RecordingManagerHost host(calls);
        host.changeActiveScene = true;
        host.nextActiveScene = engine::ManagerRuntime::kGameSceneId;
        host.consumeGameResumeMode = true;

        const bool registered = manager.registerScene(
            engine::ManagerRuntime::kGameSceneId,
            std::make_shared<RecordingScene>("game", calls));
        if (!expect(registered, "native Game scene ID 4 registers")) return false;
        manager.setActiveSceneId(1);

        const auto requested = manager.startResumeGame(mode);
        if (!expect(requested ==
                        engine::ManagerResumeGameRequestStatus::requested
                    && manager.pendingSceneId() ==
                        engine::ManagerRuntime::kGameSceneId
                    && manager.pendingGameResumeMode() ==
                        std::optional<std::int32_t>{mode},
                    "Manager startResumeGame queues scene 4 and retains Story/Free mode")) {
            return false;
        }

        const auto frame = manager.runFrame(host);
        if (!expect(frame.update.status == engine::ManagerUpdateStatus::updated
                    && frame.update.sceneChangeStarted
                    && frame.update.activeSceneId ==
                        engine::ManagerRuntime::kGameSceneId
                    && frame.draw.status == engine::ManagerDrawStatus::drawn,
                    "Manager dispatches the newly active Game scene")) {
            return false;
        }
        if (!expect(host.typedResumeCallbackCalled
                    && host.observedGameResumeMode ==
                        std::optional<std::int32_t>{mode}
                    && host.consumedGameResumeMode ==
                        std::optional<std::int32_t>{mode}
                    && !manager.pendingGameResumeMode().has_value()
                    && manager.pendingSceneId() ==
                        engine::ManagerRuntime::kNoPendingScene,
                    "typed scene-factory callback receives and explicitly consumes the exact resume mode")) {
            return false;
        }
        if (!expect(calls.size() == 4u
                    && calls[0] == "resume-transition:4:" + std::to_string(mode),
                    "resume mode is delivered at the scene-transition call point before Game update")) {
            return false;
        }
    }
    return true;
}

bool testManagerRejectsInvalidResumeModeAndClearsModeOnNormalTransition() {
    engine::ManagerRuntime manager;
    manager.requestSceneChange(8);
    const auto invalid = manager.startResumeGame(2);
    if (!expect(invalid ==
                    engine::ManagerResumeGameRequestStatus::invalid_resume_mode
                && manager.pendingSceneId() == 8
                && !manager.pendingGameResumeMode().has_value(),
                "invalid native resume mode is rejected without replacing the existing transition")) {
        return false;
    }

    const auto valid = manager.startResumeGame(
        engine::ManagerRuntime::kFreeMapResumeMode);
    if (!expect(valid == engine::ManagerResumeGameRequestStatus::requested
                && manager.pendingSceneId() ==
                    engine::ManagerRuntime::kGameSceneId
                && manager.pendingGameResumeMode() ==
                    std::optional<std::int32_t>{
                        engine::ManagerRuntime::kFreeMapResumeMode},
                "valid Game resume request installs the Free mode")) {
        return false;
    }

    manager.requestSceneChange(7);
    return expect(manager.pendingSceneId() == 7
                  && !manager.pendingGameResumeMode().has_value(),
                  "a later ordinary scene transition cannot inherit stale resume mode");
}

bool testDrawIsSuppressedWhileTransitionRequestIsPending() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost host(calls);
    const bool registered = manager.registerScene(
        4, std::make_shared<RecordingScene>("scene4", calls));
    if (!expect(registered, "scene 4 registers")) return false;
    manager.setActiveSceneId(4);
    manager.requestSceneChange(8);

    const auto draw = manager.draw();
    return expect(draw.status ==
                      engine::ManagerDrawStatus::scene_change_pending,
                  "Manager draw gate suppresses drawing while +0x11C is not -1")
        && expect(calls.empty(),
                  "no scene draw is dispatched while a transition is pending");
}

bool testPauseStopsTransitionUpdateFpsAndDraw() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost host(calls);
    const bool registered = manager.registerScene(
        4, std::make_shared<RecordingScene>("scene4", calls));
    if (!expect(registered, "scene 4 registers")) return false;
    manager.setActiveSceneId(4);
    manager.requestSceneChange(8);
    manager.setPaused(true);

    const auto frame = manager.runFrame(host);
    return expect(frame.update.status == engine::ManagerUpdateStatus::paused
                  && frame.draw.status == engine::ManagerDrawStatus::paused,
                  "Manager pause gate applies to update and draw")
        && expect(manager.pendingSceneId() == 8,
                  "pause leaves the pending scene request intact")
        && expect(calls.empty(),
                  "pause prevents transition, scene callbacks and FPS update");
}

bool testMissingSceneIsReportedWithoutCallingFps() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost host(calls);
    manager.setActiveSceneId(77);

    const auto frame = manager.runFrame(host);
    return expect(frame.update.status == engine::ManagerUpdateStatus::scene_missing
                  && frame.draw.status == engine::ManagerDrawStatus::scene_missing,
                  "missing active scene is reported explicitly")
        && expect(calls.empty(),
                  "missing scene is not reported as a successful no-op or FPS update");
}

bool testSceneRegistryRejectsNullAndDuplicateIds() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    const bool nullAccepted = manager.registerScene(1, {});
    const bool firstAccepted = manager.registerScene(
        1, std::make_shared<RecordingScene>("first", calls));
    const bool duplicateAccepted = manager.registerScene(
        1, std::make_shared<RecordingScene>("second", calls));

    return expect(!nullAccepted, "null scene ownership is rejected")
        && expect(firstAccepted, "first scene for an ID registers")
        && expect(!duplicateAccepted, "duplicate scene IDs do not silently replace owners")
        && expect(manager.sceneCount() == 1 && manager.containsScene(1),
                  "registry retains exactly one owned scene");
}

bool testGameEngineSceneRunsGameUpdateInsideManagerDispatch() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    engine::GameEngineRuntime gameRuntime(game::MapState{}, 0);
    const auto selector = gameRuntime.setProcessSelector(8);
    if (!expect(selector == engine::ProcessSelectorStatus::success,
                "Game process 8 selected")) return false;

    auto gameScene = std::make_shared<engine::GameEngineScene>(gameRuntime, gameHost);
    const bool registered = manager.registerScene(4, gameScene);
    if (!expect(registered, "GameEngineScene registers with ManagerRuntime")) return false;
    manager.setActiveSceneId(4);

    const auto frame = manager.runFrame(managerHost);
    return expect(frame.update.status == engine::ManagerUpdateStatus::updated
                  && frame.draw.status == engine::ManagerDrawStatus::drawn,
                  "Manager dispatches GameEngineScene for update and draw")
        && expect(gameScene->lastUpdate().has_value()
                  && gameScene->lastUpdate()->disposition ==
                     engine::SceneUpdateDisposition::start_animation,
                  "GameEngineScene retains the GameEngineRuntime update result")
        && expect(callsAre(calls, {"game.flags", "game.dialog", "game.start",
                                   "fps", "game.draw"}),
                  "Manager owns outer update/FPS/draw order around GameEngineRuntime");
}

} // namespace

int main() {
    const bool passed =
        testManagerUpdateFpsThenDrawOrder()
        && testPendingTransitionRunsBeforeLookupAndUpdate()
        && testStartResumeGameCarriesModeThroughSceneFourTransition()
        && testManagerRejectsInvalidResumeModeAndClearsModeOnNormalTransition()
        && testDrawIsSuppressedWhileTransitionRequestIsPending()
        && testPauseStopsTransitionUpdateFpsAndDraw()
        && testMissingSceneIsReportedWithoutCallingFps()
        && testSceneRegistryRejectsNullAndDuplicateIds()
        && testGameEngineSceneRunsGameUpdateInsideManagerDispatch();

    if (!passed) return 1;
    std::cout << "[PASS] 9 ManagerRuntime test groups\n";
}
