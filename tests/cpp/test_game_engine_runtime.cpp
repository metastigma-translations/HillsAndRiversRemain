#include "../../core/engine/game_engine_runtime.hpp"

#include <iostream>
#include <optional>
#include <string>
#include <utility>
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

struct RecordingHost final : engine::GameEngineHost {
    mutable std::vector<std::string> calls;
    bool dialogActive{false};
    bool scriptRunning{false};

    void updateFlagAnimation() override { calls.push_back("flags"); }
    bool updateDialog() override {
        calls.push_back("dialog");
        return dialogActive;
    }
    void loadMapTexture() override { calls.push_back("texture"); }
    void updateStartAnimation() override { calls.push_back("start"); }
    void eventCtrl() override { calls.push_back("event"); }
    bool scriptIsRunning() const override {
        calls.push_back("script");
        return scriptRunning;
    }
    void drawCurrentScene() override { calls.push_back("draw"); }
};

bool callsAre(const RecordingHost& host,
              std::initializer_list<const char*> expected) {
    if (host.calls.size() != expected.size()) return false;
    std::size_t index = 0;
    for (const char* item : expected) {
        if (host.calls[index++] != item) return false;
    }
    return true;
}

bool testTextureGateUsesStrictGreaterThanFifteenAndStillDraws() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    runtime.state().gameSceneGateValue = 15;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::texture_loading,
                  "gate value 15 stays in the map-texture path")
        && expect(frame.drawCalled && callsAre(host, {"texture", "draw"}),
                  "manager draw follows the texture-loading update");
}

bool testNormalGameSceneOrderAndRegisteredHandler() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    if (!expect(runtime.setProcessSelector(9) ==
                    engine::ProcessSelectorStatus::success,
                "process 9 can be selected")) return false;

    const bool registered = runtime.registerProcessHandler(
        9, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process9");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(registered, "a concrete process handler registers")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed
                      && frame.update.processSelector == 9,
                  "process 9 handler runs and reports completion")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process9", "draw"}),
                  "native flag/dialog/EventCtrl/isRun/process/draw order is retained");
}

bool testDialogBlocksExceptModeFive() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.dialogActive = true;
    runtime.state().dialogExceptionValue = 0;

    const auto blocked = runtime.runFrame(host);
    if (!expect(blocked.update.disposition ==
                    engine::SceneUpdateDisposition::dialog_blocked
                    && callsAre(host, {"flags", "dialog", "draw"}),
                "an active dialog blocks the process switch except mode five")) {
        return false;
    }

    host.calls.clear();
    runtime.state().dialogExceptionValue = 5;
    const bool registered = runtime.registerProcessHandler(
        0, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process0");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(registered, "process 0 handler registers for the dialog exception")) {
        return false;
    }
    const auto allowed = runtime.runFrame(host);
    return expect(allowed.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed,
                  "dialog return is bypassed when the native exception selector is five")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process0", "draw"}),
                  "mode-five dialog path continues through EventCtrl and dispatch");
}

bool testProcessEightBypassesEventControllerAndScriptGate() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(8);
    if (!expect(selector == engine::ProcessSelectorStatus::success,
                "process 8 selector is accepted")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::start_animation,
                  "process 8 runs its special start-animation path")
        && expect(callsAre(host, {"flags", "dialog", "start", "draw"}),
                  "process 8 bypasses EventCtrl and the script-running check");
}

bool testActiveScriptBlocksOrdinaryProcessAfterEventCtrl() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(9);
    const bool registered = runtime.registerProcessHandler(
        9, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process9");
            return engine::ProcessHandlerStatus::completed;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 9 selection and registration succeed")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::script_blocked,
                  "an active script blocks process 9")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "EventCtrl and isRun happen before the process-9 pause");
}

bool testProcessTwentyRunsWhileScriptIsActive() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    host.scriptRunning = true;
    const auto selector = runtime.setProcessSelector(20);
    const bool registered = runtime.registerProcessHandler(
        20, [&host](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            host.calls.push_back("process20");
            return engine::ProcessHandlerStatus::yielded;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 20 selection and registration succeed")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_yielded
                      && frame.update.handlerStatus ==
                         engine::ProcessHandlerStatus::yielded,
                  "process 20 remains dispatchable while a script is running")
        && expect(callsAre(host, {"flags", "dialog", "event", "script",
                                  "process20", "draw"}),
                  "the process-20 exception retains the ordinary dispatch order");
}

bool testSetterAcceptsTwentyThreeButSwitchDoesNotDispatchIt() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto set = runtime.setProcessSelector(23);
    const auto registered = runtime.registerProcessHandler(
        23, [](engine::GameEngineRuntime&, engine::GameEngineHost&) {
            return engine::ProcessHandlerStatus::completed;
        });
    const auto frame = runtime.runFrame(host);

    return expect(set == engine::ProcessSelectorStatus::success,
                  "native setProcess upper bound includes value 23")
        && expect(!registered,
                  "the GameScene dispatch table has no registerable process 23")
        && expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::invalid_process_selector
                      && frame.update.processSelector == 23,
                  "process 23 is reported as outside the 0..22 switch")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "the invalid switch value is reached only after native pre-dispatch guards");
}

bool testMissingProcessHandlerIsNotReportedAsSuccess() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto selector = runtime.setProcessSelector(1);
    if (!expect(selector == engine::ProcessSelectorStatus::success,
                "process 1 selector is accepted")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_handler_missing
                      && frame.update.handlerStatus ==
                         engine::ProcessHandlerStatus::not_called,
                  "unimplemented process 1 is explicitly reported as missing")
        && expect(callsAre(host, {"flags", "dialog", "event", "script", "draw"}),
                  "a missing process handler does not fabricate game behavior");
}

bool testProcessHandlerUsesEngineOwnedMapRuntime() {
    engine::GameEngineRuntime runtime(game::MapState{}, 0);
    RecordingHost host;
    const auto selector = runtime.setProcessSelector(9);
    const bool registered = runtime.registerProcessHandler(
        9, [](engine::GameEngineRuntime& active, engine::GameEngineHost&) {
            return active.mapRuntime().setBaseSoldierSlot(7, 2, 41)
                       ? engine::ProcessHandlerStatus::completed
                       : engine::ProcessHandlerStatus::failed;
        });
    if (!expect(selector == engine::ProcessSelectorStatus::success && registered,
                "process 9 handler registers against the engine runtime")) return false;

    const auto frame = runtime.runFrame(host);
    return expect(frame.update.disposition ==
                      engine::SceneUpdateDisposition::process_completed,
                  "a process handler can execute against the engine's live map runtime")
        && expect(runtime.mapRuntime().baseSoldierSlot(7, 2) ==
                      std::optional<std::int32_t>{41},
                  "the engine owns the same MapRouteRuntime mutated by its process handler");
}

} // namespace

int main() {
    const bool passed =
        testTextureGateUsesStrictGreaterThanFifteenAndStillDraws()
        && testNormalGameSceneOrderAndRegisteredHandler()
        && testDialogBlocksExceptModeFive()
        && testProcessEightBypassesEventControllerAndScriptGate()
        && testActiveScriptBlocksOrdinaryProcessAfterEventCtrl()
        && testProcessTwentyRunsWhileScriptIsActive()
        && testSetterAcceptsTwentyThreeButSwitchDoesNotDispatchIt()
        && testMissingProcessHandlerIsNotReportedAsSuccess()
        && testProcessHandlerUsesEngineOwnedMapRuntime();

    if (!passed) return 1;
    std::cout << "[PASS] 9 GameEngineRuntime test groups\n";
}
