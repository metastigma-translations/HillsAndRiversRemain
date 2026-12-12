#include "../../core/script/script_event_controller.hpp"

#include <cstddef>
#include <cstdint>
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

script::ScriptEventNestedCommandRaw command(std::uint8_t opcode) {
    script::ScriptEventNestedCommandRaw result{};
    result.markerByte = opcode;
    result.signedPayloadLength = 0;
    result.rawWireBytes = {opcode, 0};
    return result;
}

script::ScriptEventRuntimeSnapshot makeActive(
    std::vector<script::ScriptEventNestedCommandRaw> commands) {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 0;
    snapshot.queue.operationState = -1;
    snapshot.queue.scriptFuncContinuationGateB48 = 1;
    snapshot.nestedCommandsByEvent.push_back(std::move(commands));
    return snapshot;
}

class RecordingCommandHost final : public script::ScriptCommandExecutionHost {
public:
    std::vector<std::optional<std::int32_t>> results{};
    std::vector<std::string>& calls;
    std::size_t next{0};

    explicit RecordingCommandHost(std::vector<std::string>& log) : calls(log) {}

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("command:" + std::to_string(opcode));
        if (next >= results.size()) return std::nullopt;
        return results[next++];
    }
};

class RecordingEventCtrlServices final : public script::ScriptEventControllerServices {
public:
    std::vector<std::string>& calls;
    bool setSelectStateFromMessage{false};
    bool clearSelectState{false};

    explicit RecordingEventCtrlServices(std::vector<std::string>& log) : calls(log) {}

    void endEventScene(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("end-event");
    }
    void messageFunc(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("message");
        if (setSelectStateFromMessage) snapshot.queue.operationState = 36;
    }
    void selectFunc(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("select");
        if (clearSelectState) snapshot.queue.operationState = -1;
    }
    void shakeFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("shake");
    }
    void mapScrollFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("map-scroll");
    }
    void effectFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("effect");
    }
    void fadeFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("fade");
    }
    void toneFunc(script::ScriptEventRuntimeSnapshot&) override {
        calls.push_back("tone");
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

bool testEventCtrlRunsSynchronousCommandsThenNativeServiceOrder() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls);
    commandHost.results = {0, 0};
    RecordingEventCtrlServices services(calls);
    auto snapshot = makeActive({command(31), command(32)});

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services);
    return expect(static_cast<bool>(result)
                      && result.endEventSceneCalled
                      && result.scriptFuncStepCount == 3
                      && result.lastScriptStep ==
                          script::ScriptFuncStepStatus::active_script_ended,
                  "ScriptFunc consumes two synchronous commands and ends on the following limit check")
        && expect(snapshot.queue.activeEventIndex == -1,
                  "ScriptFuncEnd clears the final active event")
        && expect(callsAre(calls, {
                      "command:31", "command:32", "end-event", "message", "shake",
                      "map-scroll", "effect", "fade", "tone"
                  }),
                  "EventCtrl follows ScriptFunc, MessageFunc, Shake, MapScroll, Effect, Fade, Tone order");
}

bool testEventCtrlChecksSelectStateAfterMessageFunc() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls);
    commandHost.results = {1};
    RecordingEventCtrlServices services(calls);
    services.setSelectStateFromMessage = true;
    services.clearSelectState = true;
    auto snapshot = makeActive({command(0)});

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services);
    return expect(static_cast<bool>(result)
                      && result.lastScriptStep ==
                          script::ScriptFuncStepStatus::command_handler_yielded
                      && result.selectFuncCalled
                      && snapshot.queue.operationState == -1,
                  "SelectFunc is gated by the operation state after MessageFunc has run")
        && expect(callsAre(calls, {
                      "command:0", "message", "select", "shake",
                      "map-scroll", "effect", "fade", "tone"
                  }),
                  "SelectFunc is inserted after MessageFunc and before ShakeFunc");
}

bool testEventCtrlStillRunsPresentationServicesOnUnsupportedCommand() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls); // no handler result -> unsupported
    RecordingEventCtrlServices services(calls);
    auto snapshot = makeActive({command(9)});

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services);
    return expect(result.status ==
                      script::ScriptEventControllerStatus::script_step_incomplete
                      && result.lastScriptStep ==
                          script::ScriptFuncStepStatus::command_handler_unavailable,
                  "an unimplemented opcode is reported without pretending it executed")
        && expect(callsAre(calls, {
                      "command:9", "message", "shake", "map-scroll",
                      "effect", "fade", "tone"
                  }),
                  "MessageFunc and the remaining EventCtrl services still run after ScriptFunc returns");
}

bool testEventCtrlBoundsSynchronousGotoLoops() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls);
    commandHost.results = {0};
    RecordingEventCtrlServices services(calls);
    auto snapshot = makeActive({command(38), command(38)});

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services, 1);
    return expect(result.status ==
                      script::ScriptEventControllerStatus::synchronous_step_budget_exhausted
                      && result.scriptFuncStepCount == 1
                      && snapshot.queue.commandCursor == 1,
                  "the portable budget stops an unbounded same-pass synchronous branch loop")
        && expect(callsAre(calls, {
                      "command:38", "message", "shake", "map-scroll",
                      "effect", "fade", "tone"
                  }),
                  "the event controller still runs post-ScriptFunc services when its guard trips");
}

bool testEventCtrlRejectsZeroBudgetButKeepsServiceOrder() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls);
    RecordingEventCtrlServices services(calls);
    auto snapshot = makeActive({command(31)});

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services, 0);
    return expect(result.status ==
                      script::ScriptEventControllerStatus::invalid_step_budget
                      && result.scriptFuncStepCount == 0
                      && snapshot.queue.commandCursor == 0,
                  "zero budget does not enter ScriptFunc or mutate the command cursor")
        && expect(callsAre(calls, {
                      "message", "shake", "map-scroll", "effect", "fade", "tone"
                  }),
                  "post-ScriptFunc EventCtrl services remain in their exact order");
}

bool testEventCtrlSelectGateAlsoHandlesAnExistingState36() {
    std::vector<std::string> calls;
    RecordingCommandHost commandHost(calls);
    RecordingEventCtrlServices services(calls);
    auto snapshot = makeActive({command(31)});
    snapshot.queue.operationState = 36;

    const auto result =
        script::runScriptEventController(snapshot, commandHost, services);
    return expect(static_cast<bool>(result)
                      && result.lastScriptStep ==
                          script::ScriptFuncStepStatus::blocked_by_operation_state
                      && result.selectFuncCalled,
                  "pre-existing operation state 36 blocks ScriptFunc but still enters SelectFunc after MessageFunc")
        && expect(callsAre(calls, {
                      "message", "select", "shake", "map-scroll",
                      "effect", "fade", "tone"
                  }),
                  "the selector-dependent update path preserves EventCtrl order");
}

} // namespace

int main() {
    const bool passed =
        testEventCtrlRunsSynchronousCommandsThenNativeServiceOrder()
        && testEventCtrlChecksSelectStateAfterMessageFunc()
        && testEventCtrlStillRunsPresentationServicesOnUnsupportedCommand()
        && testEventCtrlBoundsSynchronousGotoLoops()
        && testEventCtrlRejectsZeroBudgetButKeepsServiceOrder()
        && testEventCtrlSelectGateAlsoHandlesAnExistingState36();
    if (!passed) return 1;
    std::cout << "[PASS] 6 Script EventCtrl controller tests\n";
}
