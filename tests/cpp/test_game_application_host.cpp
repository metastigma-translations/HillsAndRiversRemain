#include "../../platform/sdl3/game_application_host.hpp"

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

struct RecordingGameHost final : engine::GameEngineHost {
    std::vector<std::string> calls;
    bool dialogActive{false};
    bool scriptRunning{false};

    void updateFlagAnimation() override { calls.emplace_back("flags"); }
    bool updateDialog() override {
        calls.emplace_back("dialog");
        return dialogActive;
    }
    void loadMapTexture() override { calls.emplace_back("texture"); }
    void updateStartAnimation() override { calls.emplace_back("start"); }
    void eventCtrl() override { calls.emplace_back("event"); }
    bool scriptIsRunning() const override {
        const_cast<RecordingGameHost*>(this)->calls.emplace_back("script");
        return scriptRunning;
    }
    void drawCurrentScene() override { calls.emplace_back("draw"); }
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

bool callsAre(const RecordingGameHost& host,
              std::initializer_list<const char*> expected) {
    if (host.calls.size() != expected.size()) return false;
    std::size_t i = 0;
    for (const char* item : expected) {
        if (host.calls[i++] != item) return false;
    }
    return true;
}

bool testPlatformEventsAreForwardedWithoutInventingGameCommands() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGameHost gameHost;
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(runtime, gameHost, services);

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
        && expect(gameHost.calls.empty(),
                  "raw input is not silently converted into a gameplay action");
}

bool testTransientCancellationAndSurfaceRestoreAreForwarded() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGameHost gameHost;
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(runtime, gameHost, services);

    host.cancelTransientInput();
    host.onSurfaceRestored(nullptr);

    return expect(services.cancellations == 1,
                  "OS interruption invokes transient-input cleanup exactly once")
        && expect(services.restores == 1 && services.restoredWindow == nullptr,
                  "surface restoration is forwarded without requiring a live window in the test")
        && expect(gameHost.calls.empty(),
                  "platform lifecycle callbacks do not advance gameplay");
}

bool testEachApplicationFrameRunsOneEngineUpdateAndDraw() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGameHost gameHost;
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(runtime, gameHost, services);

    const auto selected = runtime.setProcessSelector(8);
    if (!expect(selected == engine::ProcessSelectorStatus::success,
                "native process 8 is selected for deterministic frame test")) {
        return false;
    }

    host.onFrame();
    host.onFrame();

    return expect(host.frameCount() == 2,
                  "two application iterations dispatch exactly two engine frames")
        && expect(host.lastFrame().has_value()
                  && host.lastFrame()->drawCalled
                  && host.lastFrame()->update.disposition ==
                     engine::SceneUpdateDisposition::start_animation,
                  "the bridge retains the actual engine frame result")
        && expect(callsAre(gameHost, {"flags", "dialog", "start", "draw",
                                      "flags", "dialog", "start", "draw"}),
                  "each frame follows native update order and draws exactly once");
}

bool testMissingProcessRemainsExplicitButFrameStillDraws() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingGameHost gameHost;
    RecordingPlatformServices services;
    platform::sdl3::GameApplicationHost host(runtime, gameHost, services);

    const auto selected = runtime.setProcessSelector(1);
    if (!expect(selected == engine::ProcessSelectorStatus::success,
                "native process 1 can be selected")) {
        return false;
    }

    host.onFrame();

    return expect(host.lastFrame().has_value()
                  && host.lastFrame()->update.disposition ==
                     engine::SceneUpdateDisposition::process_handler_missing,
                  "unimplemented process is not reported as successful")
        && expect(host.lastFrame()->drawCalled && host.frameCount() == 1,
                  "the manager-style draw pass still follows the blocked process update")
        && expect(callsAre(gameHost, {"flags", "dialog", "event", "script", "draw"}),
                  "the process-missing frame preserves pre-dispatch and draw ordering");
}

} // namespace

int main() {
    const bool passed =
        testPlatformEventsAreForwardedWithoutInventingGameCommands()
        && testTransientCancellationAndSurfaceRestoreAreForwarded()
        && testEachApplicationFrameRunsOneEngineUpdateAndDraw()
        && testMissingProcessRemainsExplicitButFrameStillDraws();

    if (!passed) return 1;
    std::cout << "[PASS] 4 SDL3 game application bridge test groups\n";
}
