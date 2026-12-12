#include "../../core/script/script_event_text_command.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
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

script::ScriptEventNestedCommandRaw command(
    std::uint8_t opcode, std::vector<std::uint8_t> payload) {
    script::ScriptEventNestedCommandRaw result{};
    result.markerByte = opcode;
    result.signedPayloadLength = static_cast<std::int8_t>(payload.size());
    result.payloadBytes = payload;
    result.rawWireBytes.push_back(opcode);
    result.rawWireBytes.push_back(static_cast<std::uint8_t>(payload.size()));
    result.rawWireBytes.insert(result.rawWireBytes.end(), payload.begin(), payload.end());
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


class RecordingSentenceEndingHost final : public script::ScriptSentenceEndingHost {
public:
    std::optional<bool> ownOnlyAlive{false};
    std::vector<std::string> calls{};
    std::int32_t cursorSeenByEnding{-1};

    [[nodiscard]] std::optional<bool> isOwnOnlyAlive(
        const script::ScriptEventRuntimeSnapshot& snapshot) const override {
        const_cast<RecordingSentenceEndingHost*>(this)->calls.push_back("is-own-only-alive");
        const_cast<RecordingSentenceEndingHost*>(this)->cursorSeenByEnding =
            snapshot.queue.commandCursor.value_or(-1);
        return ownOnlyAlive;
    }
    void toEndingProcess(script::ScriptEventRuntimeSnapshot& snapshot) override {
        calls.push_back("to-ending");
        cursorSeenByEnding = snapshot.queue.commandCursor.value_or(-1);
    }
};

bool testSentenceScriptAlwaysGetsDoubleCursorAdvanceOutsideStoryEndingGate() {
    RecordingSentenceEndingHost unusedHost{};
    script::ScriptSentenceCommandHost freeModeHost(1, 23, &unusedHost);
    auto freeMode = makeActive({command(2, {0xAA, 0xBB}), command(15, {})});
    const auto freeResult = script::runScriptFuncStep(freeMode, &freeModeHost);

    script::ScriptSentenceCommandHost storyNonFinalHost(0, 8, &unusedHost);
    auto storyNonFinal = makeActive({command(2, {}), command(15, {})});
    const auto storyResult =
        script::runScriptFuncStep(storyNonFinal, &storyNonFinalHost);

    return expect(freeResult.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && freeMode.queue.commandCursor == 2,
                  "non-Story sentenceScript ignores payload and advances cursor twice")
        && expect(storyResult.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && storyNonFinal.queue.commandCursor == 2,
                  "Story stages other than index 9 keep the same double-advance behavior")
        && expect(unusedHost.calls.empty(),
                  "the terminal survivor predicate is not queried outside Story stage 9");
}

bool testSentenceScriptFinalStoryCallsEndingOnlyForSoleSurvivor() {
    RecordingSentenceEndingHost host{};
    host.ownOnlyAlive = false;
    script::ScriptSentenceCommandHost handler(0, 9, &host);
    auto snapshot = makeActive({command(2, {})});
    const auto result = script::runScriptFuncStep(snapshot, &handler);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && snapshot.queue.commandCursor == 2,
                  "final Story sentenceScript performs the native double cursor advance")
        && expect(host.calls == std::vector<std::string>({"is-own-only-alive"})
                      && host.cursorSeenByEnding == 1,
                  "isOwnOnlyAlive runs after the handler's first cursor increment; false does not enter Ending");
}

bool testSentenceScriptSoleSurvivorTriggersEndingAtNativeCursor() {
    RecordingSentenceEndingHost host{};
    host.ownOnlyAlive = true;
    script::ScriptSentenceCommandHost handler(0, 9, &host);
    auto snapshot = makeActive({command(2, {})});
    const auto result = script::runScriptFuncStep(snapshot, &handler);
    return expect(result.status ==
                      script::ScriptFuncStepStatus::synchronous_command_completed
                      && snapshot.queue.commandCursor == 2,
                  "ending transition does not change sentenceScript's double cursor advance")
        && expect(host.calls ==
                      std::vector<std::string>({"is-own-only-alive", "to-ending"})
                      && host.cursorSeenByEnding == 1,
                  "only the sole-survivor predicate invokes toEndingProcess after cursor +1");
}

bool testSentenceScriptKeepsUnknownFinalStoryPredicateExplicit() {
    script::ScriptSentenceCommandHost noHost(0, 9, nullptr);
    auto noService = makeActive({command(2, {})});
    const auto unavailable = script::runScriptFuncStep(noService, &noHost);

    RecordingSentenceEndingHost unknownHost{};
    unknownHost.ownOnlyAlive.reset();
    script::ScriptSentenceCommandHost unknown(0, 9, &unknownHost);
    auto unknownState = makeActive({command(2, {})});
    const auto unknownResult = script::runScriptFuncStep(unknownState, &unknown);

    return expect(unavailable.status ==
                      script::ScriptFuncStepStatus::command_handler_unavailable
                      && noService.queue.commandCursor == 0,
                  "final Story selector 9 does not invent a missing survivor predicate service")
        && expect(unknownResult.status ==
                      script::ScriptFuncStepStatus::command_handler_unavailable
                      && unknownState.queue.commandCursor == 0
                      && unknownHost.calls ==
                          std::vector<std::string>({"is-own-only-alive"}),
                  "unknown sole-survivor result fails closed without committing cursor or ending side effects");
}

bool testOpcode28ComputesTwiceUnsignedArgument() {
    const auto zero = script::buildScriptWait({28, 0});
    const auto ten = script::buildScriptWait({28, 10});
    const auto max = script::buildScriptWait({28, 255});
    return expect(static_cast<bool>(zero) && zero.updatePassCount == 0,
                  "waitScript argument zero stores zero, which still consumes one wait update")
        && expect(static_cast<bool>(ten) && ten.updatePassCount == 20,
                  "waitScript stores twice the unsigned +1 argument")
        && expect(static_cast<bool>(max) && max.updatePassCount == 510,
                  "waitScript handles the complete unsigned byte domain");
}

bool testOpcode28HostSetsWaitStateAndUsesSelfCursorIncrement() {
    script::ScriptWaitCommandHost host{};
    auto snapshot = makeActive({
        command(28, {10}),
        command(15, {})
    });
    const auto result = script::runScriptFuncStep(snapshot, &host);
    return expect(result.status == script::ScriptFuncStepStatus::command_handler_yielded,
                  "opcode 28 returns nonzero and yields ScriptFunc")
        && expect(snapshot.queue.operationState == 28
                      && snapshot.queue.waitRemainder114 == 20
                      && snapshot.queue.commandCursor == 1,
                  "waitScript stores opstate 28, wait remainder 20 and increments cursor itself")
        && expect(snapshot.queue.activeEventIndex == 0,
                  "waitScript leaves the active Script event unchanged");
}

bool testWaitState28DecrementsOncePerScriptFuncCallThenResumes() {
    script::ScriptWaitCommandHost host{};
    auto snapshot = makeActive({
        command(28, {2}),
        command(15, {})
    });
    const auto waitStart = script::runScriptFuncStep(snapshot, &host);
    if (!expect(waitStart.status == script::ScriptFuncStepStatus::command_handler_yielded,
                "waitScript enters the wait state")) {
        return false;
    }

    std::vector<std::int32_t> remainders;
    for (int i = 0; i < 4; ++i) {
        const auto step = script::runScriptFuncStep(snapshot);
        if (!expect(step.status == script::ScriptFuncStepStatus::wait_step_completed,
                    "state-28 ScriptFunc call consumes one wait remainder")) {
            return false;
        }
        remainders.push_back(*snapshot.queue.waitRemainder114);
    }
    const auto cursorAfterWait = snapshot.queue.commandCursor;
    const auto stateAfterWait = snapshot.queue.operationState;
    const auto resume = script::runScriptFuncStep(snapshot);
    return expect(remainders == std::vector<std::int32_t>({3, 2, 1, 0}),
                  "the stored wait counter decrements 4→3→2→1→0")
        && expect(stateAfterWait == -1 && cursorAfterWait == 1,
                  "the wait clears operation state without advancing command cursor")
        && expect(resume.status == script::ScriptFuncStepStatus::shared_command_advanced
                      && snapshot.queue.commandCursor == 2,
                  "the next ScriptFunc call resumes the command following waitScript");
}

bool testOpcode28ZeroArgumentStillConsumesOneWaitCall() {
    script::ScriptWaitCommandHost host{};
    auto snapshot = makeActive({command(28, {0})});
    const auto start = script::runScriptFuncStep(snapshot, &host);
    const auto wait = script::runScriptFuncStep(snapshot);
    return expect(start.status == script::ScriptFuncStepStatus::command_handler_yielded
                      && snapshot.queue.waitRemainder114 == -1
                      && snapshot.queue.operationState == -1,
                  "zero wait is not skipped: first wait call post-decrements zero to minus one")
        && expect(wait.status == script::ScriptFuncStepStatus::wait_step_completed,
                  "the zero duration still consumes one ScriptFunc wait update");
}

bool testOpcode28RejectsMissingArgumentAndWrongMarker() {
    const auto shortCommand = script::buildScriptWait({28});
    const auto wrong = script::buildScriptWait({29, 10});
    return expect(shortCommand.error == script::ScriptWaitBuildError::command_too_short,
                  "waitScript requires argument byte +1")
        && expect(wrong.error == script::ScriptWaitBuildError::wrong_opcode,
                  "waitScript parser accepts only opcode 28");
}

} // namespace

int main() {
    const bool passed =
        testSentenceScriptAlwaysGetsDoubleCursorAdvanceOutsideStoryEndingGate()
        && testSentenceScriptFinalStoryCallsEndingOnlyForSoleSurvivor()
        && testSentenceScriptSoleSurvivorTriggersEndingAtNativeCursor()
        && testSentenceScriptKeepsUnknownFinalStoryPredicateExplicit()
        && testOpcode28ComputesTwiceUnsignedArgument()
        && testOpcode28HostSetsWaitStateAndUsesSelfCursorIncrement()
        && testWaitState28DecrementsOncePerScriptFuncCallThenResumes()
        && testOpcode28ZeroArgumentStillConsumesOneWaitCall()
        && testOpcode28RejectsMissingArgumentAndWrongMarker();
    if (!passed) return 1;
    std::cout << "[PASS] 9 Script opcode 2/28 control tests\n";
}
