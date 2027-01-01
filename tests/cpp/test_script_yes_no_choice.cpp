#include "../../core/script/script_yes_no_choice.hpp"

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

script::ScriptEventRuntimeSnapshot makeWaitingSnapshot(
    std::size_t commandCount = 12u) {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.activeEventIndex = 0;
    snapshot.queue.commandCursor = 3;
    snapshot.queue.operationState = 36;
    snapshot.nestedCommandsByEvent.emplace_back(commandCount);
    snapshot.yesNoBranchTargets = script::ScriptYesNoBranchTargets{8, 4};
    return snapshot;
}

bool testDecodePreservesNativeSelectionToTargetMapping() {
    const std::vector<std::uint8_t> bytes{36u, 0x00u, 0x04u, 0x00u, 0x08u};
    const auto decoded = script::decodeScriptYesNoBranchTargets(bytes);
    return expect(decoded.has_value(), "valid opcode36 command is decoded")
        && expect(decoded->selectionZeroTarget == 8,
                  "selection0 uses the second signed BE16 field at +0x740")
        && expect(decoded->selectionOneTarget == 4,
                  "selection1 uses the first signed BE16 field at +0x73C");
}

bool testDecodeUsesSignedBigEndianTargets() {
    const std::vector<std::uint8_t> bytes{36u, 0xFFu, 0xFEu, 0x80u, 0x01u};
    const auto decoded = script::decodeScriptYesNoBranchTargets(bytes);
    return expect(decoded.has_value(), "signed target fixture is decoded")
        && expect(decoded->selectionOneTarget == -2,
                  "the +0x73C field is read as signed BE16")
        && expect(decoded->selectionZeroTarget == -32767,
                  "the +0x740 field is read as signed BE16");
}

bool testChoiceZeroCommitsSecondBranchAndClearsWaitState() {
    auto snapshot = makeWaitingSnapshot();
    const auto result = script::applyScriptYesNoChoice(snapshot, 0);
    return expect(static_cast<bool>(result), "choice0 commits")
        && expect(result.branchTarget == 8, "choice0 uses +0x740")
        && expect(snapshot.queue.commandCursor == 8,
                  "the selected native branch becomes Script +0x10C")
        && expect(snapshot.queue.operationState == -1,
                  "SelectFunc clears Script +0x110")
        && expect(!snapshot.yesNoBranchTargets.has_value(),
                  "consumed branch targets are no longer pending");
}

bool testChoiceOneCommitsFirstBranch() {
    auto snapshot = makeWaitingSnapshot();
    const auto result = script::applyScriptYesNoChoice(snapshot, 1);
    return expect(static_cast<bool>(result), "choice1 commits")
        && expect(result.branchTarget == 4, "choice1 uses +0x73C")
        && expect(snapshot.queue.commandCursor == 4,
                  "the first native branch is selected");
}

bool testMalformedCommandIsRejected() {
    const std::vector<std::uint8_t> tooShort{36u, 0x00u, 0x04u, 0x00u};
    const std::vector<std::uint8_t> wrongOpcode{35u, 0x00u, 0x04u, 0x00u, 0x08u};
    return expect(!script::decodeScriptYesNoBranchTargets(tooShort).has_value(),
                  "truncated opcode36 command is rejected")
        && expect(!script::decodeScriptYesNoBranchTargets(wrongOpcode).has_value(),
                  "another opcode cannot be decoded as yes/no");
}

bool testInvalidChoiceDoesNotMutateSnapshot() {
    auto snapshot = makeWaitingSnapshot();
    const auto result = script::applyScriptYesNoChoice(snapshot, 2);
    return expect(result.status == script::ScriptYesNoChoiceStatus::invalid_choice,
                  "only numeric selections 0 and 1 are accepted")
        && expect(snapshot.queue.commandCursor == 3 &&
                      snapshot.queue.operationState == 36 &&
                      snapshot.yesNoBranchTargets.has_value(),
                  "invalid selection leaves the waiting Script state unchanged");
}

bool testMissingOrInvalidTargetFailsClosed() {
    auto missing = makeWaitingSnapshot();
    missing.yesNoBranchTargets.reset();
    const auto missingResult = script::applyScriptYesNoChoice(missing, 0);

    auto invalid = makeWaitingSnapshot();
    invalid.yesNoBranchTargets->selectionZeroTarget = -1;
    const auto invalidResult = script::applyScriptYesNoChoice(invalid, 0);

    return expect(missingResult.status ==
                      script::ScriptYesNoChoiceStatus::branch_targets_unavailable,
                  "choice is not guessed when branch targets are unknown")
        && expect(invalidResult.status ==
                      script::ScriptYesNoChoiceStatus::branch_target_out_of_range,
                  "negative branch offsets fail closed")
        && expect(invalid.queue.operationState == 36 &&
                      invalid.queue.commandCursor == 3,
                  "invalid native branch does not advance the Script");
}

bool testOutOfRangeTargetAndWrongWaitStateAreRejected() {
    auto outOfRange = makeWaitingSnapshot();
    outOfRange.yesNoBranchTargets->selectionOneTarget = 13;
    const auto rangeResult = script::applyScriptYesNoChoice(outOfRange, 1);

    auto notWaiting = makeWaitingSnapshot();
    notWaiting.queue.operationState = -1;
    const auto waitResult = script::applyScriptYesNoChoice(notWaiting, 0);

    return expect(rangeResult.status ==
                      script::ScriptYesNoChoiceStatus::branch_target_out_of_range,
                  "branch beyond the loaded event command vector is rejected")
        && expect(waitResult.status ==
                      script::ScriptYesNoChoiceStatus::not_waiting_for_choice,
                  "a choice cannot alter Script outside operation state36")
        && expect(outOfRange.queue.commandCursor == 3 &&
                      notWaiting.queue.commandCursor == 3,
                  "rejected results preserve the original command cursor");
}

bool testEndOfEventCursorIsAllowed() {
    auto snapshot = makeWaitingSnapshot(8u);
    snapshot.yesNoBranchTargets->selectionZeroTarget = 8;
    const auto result = script::applyScriptYesNoChoice(snapshot, 0);
    return expect(static_cast<bool>(result) && result.branchTarget == 8,
                  "a branch target at the end of the command vector is allowed")
        && expect(snapshot.queue.commandCursor == 8,
                  "ScriptFunc can process the native end-of-event boundary");
}

} // namespace

int main() {
    const bool passed =
        testDecodePreservesNativeSelectionToTargetMapping()
        && testDecodeUsesSignedBigEndianTargets()
        && testChoiceZeroCommitsSecondBranchAndClearsWaitState()
        && testChoiceOneCommitsFirstBranch()
        && testMalformedCommandIsRejected()
        && testInvalidChoiceDoesNotMutateSnapshot()
        && testMissingOrInvalidTargetFailsClosed()
        && testOutOfRangeTargetAndWrongWaitStateAreRejected()
        && testEndOfEventCursorIsAllowed();
    if (!passed) return 1;
    std::cout << "[PASS] 9 native Script yes/no choice test groups\n";
}
