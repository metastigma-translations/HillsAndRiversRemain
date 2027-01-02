#include "../../platform/sdl3/game_application_host.hpp"
#include "../../core/engine/game_engine_scene.hpp"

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

struct RecordingManagerHost final : engine::ManagerRuntimeHost {
    std::vector<std::string>& calls;

    explicit RecordingManagerHost(std::vector<std::string>& log) : calls(log) {}

    void startChangeScene(engine::ManagerRuntime&, std::int32_t sceneId) override {
        calls.push_back("transition:" + std::to_string(sceneId));
    }
    void updateFps() override { calls.push_back("fps"); }
};

struct RecordingGameHost final : engine::GameEngineHost {
    std::vector<std::string>& calls;

    explicit RecordingGameHost(std::vector<std::string>& log) : calls(log) {}

    void updateFlagAnimation() override { calls.push_back("game.flags"); }
    void updateNativeItemEffectPresentation() override { calls.push_back("game.item-effects"); }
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

struct RecordingPlatformServices final : platform::sdl3::GamePlatformServices {
    std::vector<platform::sdl3::PlatformEvent> events;
    std::uint32_t cancellations{0};
    std::uint32_t restores{0};
    SDL_Window* restoredWindow{nullptr};

    void onPlatformEvent(
        const platform::sdl3::PlatformEvent& event) override {
        events.push_back(event);
    }
    void cancelTransientInput() override { ++cancellations; }
    void onSurfaceRestored(SDL_Window* window) override {
        ++restores;
        restoredWindow = window;
    }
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

bool testPlatformEventsAreForwardedWithoutInventingGameCommands() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost managerHost(calls);
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(manager, managerHost, services);

    platform::sdl3::PlatformEvent event{};
    event.type = platform::sdl3::PlatformEventType::touch_motion;
    event.deviceId = 101;
    event.contactId = 202;
    event.x = 0.25F;
    event.y = 0.75F;
    event.deltaX = -0.1F;

    host.onPlatformEvent(event);

    return expect(services.events.size() == 1,
                  "one platform event reaches the platform service")
        && expect(services.events[0].type == event.type
                  && services.events[0].deviceId == 101
                  && services.events[0].contactId == 202
                  && services.events[0].x == 0.25F
                  && services.events[0].y == 0.75F
                  && services.events[0].deltaX == -0.1F,
                  "the normalized event payload is forwarded unchanged")
        && expect(calls.empty(),
                  "raw input is not silently converted into a gameplay action");
}

bool testTransientCancellationAndSurfaceRestoreAreForwarded() {
    engine::ManagerRuntime manager;
    std::vector<std::string> calls;
    RecordingManagerHost managerHost(calls);
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(manager, managerHost, services);

    host.cancelTransientInput();
    host.onSurfaceRestored(nullptr);

    return expect(services.cancellations == 1,
                  "OS interruption invokes transient-input cleanup exactly once")
        && expect(services.restores == 1 && services.restoredWindow == nullptr,
                  "surface restoration is forwarded without requiring a live window in the test")
        && expect(calls.empty(),
                  "platform lifecycle callbacks do not advance gameplay");
}

bool testEachApplicationFrameRunsManagerThenGameSceneExactlyOnce() {
    std::vector<std::string> calls;
    engine::GameEngineRuntime gameRuntime(game::MapState{}, 0);
    RecordingGameHost gameHost(calls);
    RecordingManagerHost managerHost(calls);
    RecordingPlatformServices services;
    engine::ManagerRuntime manager;
    auto gameScene = std::make_shared<engine::GameEngineScene>(gameRuntime, gameHost);
    const bool registered = manager.registerScene(4, gameScene);
    const auto selected = gameRuntime.setProcessSelector(8);
    if (!expect(registered && selected == engine::ProcessSelectorStatus::success,
                "Game scene registers and native process 8 is selected")) {
        return false;
    }
    manager.setActiveSceneId(4);
    platform::sdl3::GameApplicationHost host(manager, managerHost, services);

    host.onFrame();
    host.onFrame();

    return expect(host.frameCount() == 2,
                  "two SDL host frame callbacks dispatch exactly two Manager frames")
        && expect(host.lastFrame().has_value()
                  && host.lastFrame()->update.status ==
                     engine::ManagerUpdateStatus::updated
                  && host.lastFrame()->draw.status ==
                     engine::ManagerDrawStatus::drawn,
                  "the bridge retains the outer Manager frame result")
        && expect(callsAre(calls, {
                    "game.flags", "game.item-effects", "game.dialog", "game.start", "fps", "game.draw",
                    "game.flags", "game.item-effects", "game.dialog", "game.start", "fps", "game.draw"}),
                  "full SDL → Manager → GameEngineScene → GameEngineRuntime update/FPS/draw order is retained");
}

bool testMissingActiveSceneRemainsExplicit() {
    std::vector<std::string> calls;
    engine::ManagerRuntime manager;
    RecordingManagerHost managerHost(calls);
    RecordingPlatformServices services;
    manager.setActiveSceneId(77);
    platform::sdl3::GameApplicationHost host(manager, managerHost, services);

    host.onFrame();

    return expect(host.lastFrame().has_value()
                  && host.lastFrame()->update.status ==
                     engine::ManagerUpdateStatus::scene_missing
                  && host.lastFrame()->draw.status ==
                     engine::ManagerDrawStatus::scene_missing,
                  "missing active scene is explicit through the SDL host")
        && expect(host.frameCount() == 1 && calls.empty(),
                  "a missing scene does not fabricate update, FPS or draw success");
}

} // namespace

int main() {
    const bool passed =
        testPlatformEventsAreForwardedWithoutInventingGameCommands()
        && testTransientCancellationAndSurfaceRestoreAreForwarded()
        && testEachApplicationFrameRunsManagerThenGameSceneExactlyOnce()
        && testMissingActiveSceneRemainsExplicit();

    if (!passed) return 1;
    std::cout << "[PASS] 4 SDL3 manager/game application bridge test groups\n";
}
