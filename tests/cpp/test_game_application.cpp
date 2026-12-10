#include "../../platform/sdl3/game_application.hpp"

#include <iostream>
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

struct RecordingServices final : platform::sdl3::GamePlatformServices {
    std::vector<std::string>& calls;

    explicit RecordingServices(std::vector<std::string>& log) : calls(log) {}

    void onPlatformEvent(const platform::sdl3::PlatformEvent&) override {
        calls.push_back("platform.event");
    }
    void cancelTransientInput() override { calls.push_back("platform.cancel"); }
    void onSurfaceRestored(SDL_Window*) override { calls.push_back("platform.restore"); }
};

struct RecordingManagerHost final : engine::ManagerRuntimeHost {
    std::vector<std::string>& calls;

    explicit RecordingManagerHost(std::vector<std::string>& log) : calls(log) {}

    void startChangeScene(engine::ManagerRuntime&, std::int32_t sceneId) override {
        calls.push_back("manager.transition:" + std::to_string(sceneId));
    }
    void updateFps() override { calls.push_back("manager.fps"); }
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

bool testConstructorRegistersTheInitialGameScene() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    return expect(app.gameSceneRegistered(),
                  "GameApplication registers its initial GameEngineScene")
        && expect(app.gameScene() != nullptr
                  && app.manager().containsScene(4)
                  && app.manager().sceneCount() == 1,
                  "Manager owns the shared GameEngineScene instance")
        && expect(app.manager().activeSceneId() == 4 && app.gameSceneId() == 4,
                  "the configured scene ID becomes the active scene")
        && expect(app.gameRuntime().state().processSelector == 0,
                  "the bootstrap keeps GameEngineRuntime's explicit default process state")
        && expect(!app.running() && app.window() == nullptr,
                  "construction does not initialize SDL or create a window");
}

bool testOwnedGameSceneRunsThroughManager() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    const auto selected = app.gameRuntime().setProcessSelector(8);
    if (!expect(selected == engine::ProcessSelectorStatus::success,
                "the bootstrap-owned Game runtime accepts process 8")) {
        return false;
    }

    const auto frame = app.manager().runFrame(managerHost);
    return expect(frame.update.status == engine::ManagerUpdateStatus::updated
                  && frame.draw.status == engine::ManagerDrawStatus::drawn,
                  "the initial registered Game scene updates and draws")
        && expect(app.gameScene()->lastUpdate().has_value()
                  && app.gameScene()->lastUpdate()->disposition ==
                     engine::SceneUpdateDisposition::start_animation,
                  "the owned GameEngineScene exposes the inner Game update result")
        && expect(callsAre(calls, {"game.flags", "game.dialog", "game.start",
                                   "manager.fps", "game.draw"}),
                  "GameApplication ownership preserves the outer Manager frame order");
}

bool testManagerSceneRemovalIsReportedByTheOwnedBootstrap() {
    std::vector<std::string> calls;
    RecordingServices platformServices(calls);
    RecordingManagerHost managerHost(calls);
    RecordingGameHost gameHost(calls);
    platform::sdl3::GameApplication app(
        4, game::MapState{}, 0, gameHost, managerHost, platformServices);

    const bool removed = app.manager().unregisterScene(4);
    const auto frame = app.manager().runFrame(managerHost);

    return expect(removed, "the current scene can be removed by the Manager owner")
        && expect(frame.update.status == engine::ManagerUpdateStatus::scene_missing
                  && frame.draw.status == engine::ManagerDrawStatus::scene_missing,
                  "removing the scene produces an explicit missing-scene result")
        && expect(calls.empty(),
                  "no game update, FPS callback or draw is fabricated after removal");
}

} // namespace

int main() {
    const bool passed =
        testConstructorRegistersTheInitialGameScene()
        && testOwnedGameSceneRunsThroughManager()
        && testManagerSceneRemovalIsReportedByTheOwnedBootstrap();

    if (!passed) return 1;
    std::cout << "[PASS] 3 GameApplication bootstrap test groups\n";
}
