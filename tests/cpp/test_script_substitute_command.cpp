#include "../../core/script/script_event_text_command.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace hills_and_rivers;

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

class RecordingTextSink final : public script::ScriptEventTextSink {
public:
    void setSkipable(bool) override {}
    void addEventText(const script::ScriptEventTextArguments&) override {
        ++calls;
    }
    std::size_t calls{0};
};

class RecordingFallback final : public script::ScriptCommandExecutionHost {
public:
    std::size_t calls{0};

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        ++calls;
        return 0;
    }
};

script::ScriptSubstituteInputs makeInputs() {
    script::ScriptSubstituteInputs inputs{};
    inputs.baseSoldierCounts[7] = {
        10, 20, 30, 40, 50
    };
    inputs.baseOwnerStateIndices[7] = 2;
    inputs.activeStateIndex = 3;
    inputs.selectedBaseIndex = 7;
    inputs.sallyModeFlag = 1;
    inputs.stateTeamIndices[2] = 5;
    inputs.stateTeamIndices[3] = 5;
    inputs.provisionalArmyIndex = 5;
    inputs.armySoldierCounts[5] = 20;
    return inputs;
}

std::vector<std::uint8_t> substituteCommand(
    std::uint8_t baseIndex,
    std::int8_t soldierSelector,
    std::uint8_t destination) {
    return {
        5u,
        baseIndex,
        static_cast<std::uint8_t>(soldierSelector),
        destination
    };
}

bool testSelectorsZeroThroughThreeReadTheirMatchingSignedBaseWord() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag = 0; // Isolate the BASE_DATA selector read from Sally addition.
    for (std::int32_t selector = 0; selector < 4; ++selector) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        snapshot.queue.commandCursor = 0;
        script::ScriptSubstituteCommandHost host(inputs);

        const auto result = host.executeCommand(
            0, 0, 5,
            substituteCommand(7, static_cast<std::int8_t>(selector), 3),
            snapshot);
        if (!expect(result == std::optional<std::int32_t>{0}
                        && snapshot.scriptSubstitutionSlots[3] ==
                            std::optional<std::int32_t>{
                                inputs.baseSoldierCounts[7][
                                    static_cast<std::size_t>(selector)].value()},
                    "selector " + std::to_string(selector) +
                        " reads BASE_DATA +0x08 + 4*selector")) {
            return false;
        }
    }
    return true;
}

bool testSelectorFourSumsAllFiveSignedWordsAndChecksSally() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag = 0; // IsSallyBase returns false before other Sally inputs.
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 6), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[6] ==
                          std::optional<std::int32_t>{150},
                  "selector 4 sums every signed BASE_DATA soldier word")
        && expect(host.lastSallyPredicateWasEvaluated()
                      && host.lastSallyPredicate() ==
                          std::optional<bool>{false},
                  "selector 4 always evaluates the native Sally predicate");
}

bool testSelectorMinusOneReadsNeutralSlotAndSkipsSally() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag.reset();
    inputs.selectedBaseIndex.reset();
    inputs.activeStateIndex.reset();
    inputs.provisionalArmyIndex.reset();
    inputs.baseSoldierCounts[7][4] = -55;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, -1, 0), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[0] ==
                          std::optional<std::int32_t>{-55},
                  "selector -1 reads the neutral +0x18 word as a signed value")
        && expect(!host.lastSallyPredicateWasEvaluated()
                      && !host.lastSallyPredicate().has_value(),
                  "selector -1 does not enter the Sally predicate path");
}

bool testDestinationGreaterThanNineteenReturnsBeforeAnyBaseRead() {
    script::ScriptSubstituteInputs inputs{}; // No BASE_DATA values known.
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(255, 0, 20), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastError() ==
                          script::ScriptSubstituteCommandError::none,
                  "native destination check accepts a synchronous no-op before source indexing")
        && expect(!host.lastWrittenValue().has_value()
                      && std::none_of(
                          snapshot.scriptSubstitutionSlots.begin(),
                          snapshot.scriptSubstitutionSlots.end(),
                          [](const auto& value) { return value.has_value(); }),
                  "invalid destination does not inspect missing BASE_DATA or mutate any slot");
}

bool testInvalidBaseAndUnsupportedSignedSelectorAreExplicit() {
    auto inputs = makeInputs();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto invalidBase = host.executeCommand(
        0, 0, 5, substituteCommand(100, 0, 0), snapshot);
    if (!expect(!invalidBase.has_value()
                    && host.lastError() ==
                        script::ScriptSubstituteCommandError::base_index_out_of_range,
                "BASE_DATA index 100 is rejected before the raw record read")) {
        return false;
    }

    const auto invalidSelector = host.executeCommand(
        0, 0, 5, substituteCommand(7, 5, 0), snapshot);
    return expect(!invalidSelector.has_value()
                      && host.lastError() ==
                          script::ScriptSubstituteCommandError::invalid_soldier_selector,
                  "positive soldier selector 5 is rejected rather than reading a non-soldier word")
        && expect(!snapshot.scriptSubstitutionSlots[0].has_value(),
                  "invalid base/selector paths do not partially write the destination");
}

bool testSelectorZeroSkipsSallyWhenItIsNotTheActiveState() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag.reset();
    inputs.selectedBaseIndex.reset();
    inputs.provisionalArmyIndex.reset();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 0, 2), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[2] ==
                          std::optional<std::int32_t>{10},
                  "selector 0 does not run Sally when Game +0xA7E8 is 3")
        && expect(!host.lastSallyPredicateWasEvaluated(),
                  "mismatched non-four selector bypasses the Sally predicate entirely");
}

bool testActiveSelectorAddsTheMatchingProvisionalArmyRow() {
    const auto inputs = makeInputs();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 3, 1), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[1] ==
                          std::optional<std::int32_t>{60},
                  "active-state selector 3 adds ARMY_DATA[Game +0xABB8].+0x08")
        && expect(host.lastSallyPredicateWasEvaluated()
                      && host.lastSallyPredicate() ==
                          std::optional<bool>{true},
                  "IsSallyBase true requires selected base and matching owner/active team indexes");
}

bool testSelectorFourAddsSallyProvisionalArmyWhenIsSallyBaseTrue() {
    const auto inputs = makeInputs();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 10), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[10] ==
                          std::optional<std::int32_t>{170},
                  "selector 4 adds the provisional army count after its five-word sum");
}

bool testSallyFalseOnModeOffSelectedBaseMismatchOrTeamMismatch() {
    auto modeOff = makeInputs();
    modeOff.sallyModeFlag = 0;

    auto selectedMismatch = makeInputs();
    selectedMismatch.selectedBaseIndex = 8;

    auto teamMismatch = makeInputs();
    teamMismatch.stateTeamIndices[3] = 6;

    for (const auto* inputs : {&modeOff, &selectedMismatch, &teamMismatch}) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        snapshot.queue.commandCursor = 0;
        script::ScriptSubstituteCommandHost host(*inputs);
        const auto result = host.executeCommand(
            0, 0, 5, substituteCommand(7, 4, 4), snapshot);
        if (!expect(result == std::optional<std::int32_t>{0}
                        && snapshot.scriptSubstitutionSlots[4] ==
                            std::optional<std::int32_t>{150}
                        && host.lastSallyPredicateWasEvaluated()
                        && host.lastSallyPredicate() ==
                            std::optional<bool>{false},
                    "native IsSallyBase false branch leaves the five-word sum unchanged")) {
            return false;
        }
    }
    return true;
}

bool testSallyPredicateChecksTeamsBeforeSelectedBase() {
    auto teamMismatchWithoutSelection = makeInputs();
    teamMismatchWithoutSelection.selectedBaseIndex.reset();
    teamMismatchWithoutSelection.stateTeamIndices[3] = 6;
    script::ScriptEventRuntimeSnapshot teamMismatchSnapshot{};
    teamMismatchSnapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost teamMismatchHost(
        teamMismatchWithoutSelection);
    const auto teamMismatchResult = teamMismatchHost.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 4), teamMismatchSnapshot);
    if (!expect(teamMismatchResult == std::optional<std::int32_t>{0}
                    && teamMismatchSnapshot.scriptSubstitutionSlots[4] ==
                        std::optional<std::int32_t>{150}
                    && teamMismatchHost.lastSallyPredicate() ==
                        std::optional<bool>{false},
                "native team mismatch returns false before reading selected-base identity")) {
        return false;
    }

    auto selectedMismatchWithUnknownTeam = makeInputs();
    selectedMismatchWithUnknownTeam.selectedBaseIndex = 8;
    selectedMismatchWithUnknownTeam.stateTeamIndices[2].reset();
    script::ScriptEventRuntimeSnapshot selectedMismatchSnapshot{};
    selectedMismatchSnapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost selectedMismatchHost(
        selectedMismatchWithUnknownTeam);
    const auto selectedMismatchResult = selectedMismatchHost.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 4), selectedMismatchSnapshot);
    return expect(!selectedMismatchResult.has_value()
                      && selectedMismatchHost.lastError() ==
                          script::ScriptSubstituteCommandError::sally_predicate_input_unavailable
                      && !selectedMismatchSnapshot.scriptSubstitutionSlots[4].has_value(),
                  "selected-base mismatch cannot mask an earlier unavailable owner-team lookup");
}

bool testMissingSallyInputsDoNotBecomeFalse() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag.reset();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto original = snapshot.scriptSubstitutionSlots;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 4), snapshot);
    return expect(!result.has_value()
                      && host.lastError() ==
                          script::ScriptSubstituteCommandError::sally_predicate_input_unavailable,
                  "missing Game +0xA698 does not fabricate Sally=false for selector 4")
        && expect(snapshot.scriptSubstitutionSlots == original,
                  "unknown Sally predicate leaves Script destination and every other slot unchanged");
}

bool testMissingActiveStateForPotentiallyActiveSelectorIsExplicit() {
    auto inputs = makeInputs();
    inputs.activeStateIndex.reset();
    inputs.sallyModeFlag = 1;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 5, substituteCommand(7, 3, 3), snapshot);
    return expect(!result.has_value()
                      && host.lastError() ==
                          script::ScriptSubstituteCommandError::active_state_index_unavailable,
                  "a non-neutral selector requires the Game active state to decide whether Sally runs")
        && expect(!snapshot.scriptSubstitutionSlots[3].has_value(),
                  "missing active state leaves the Script slot untouched");
}

bool testMissingBaseOwnerTeamOrActiveTeamFailsOnlyWhenNeeded() {
    auto ownerMissing = makeInputs();
    ownerMissing.baseOwnerStateIndices[7].reset();

    auto ownerTeamMissing = makeInputs();
    ownerTeamMissing.stateTeamIndices[2].reset();

    auto activeTeamMissing = makeInputs();
    activeTeamMissing.stateTeamIndices[3].reset();

    for (const auto* inputs : {&ownerMissing, &ownerTeamMissing, &activeTeamMissing}) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        snapshot.queue.commandCursor = 0;
        script::ScriptSubstituteCommandHost host(*inputs);
        const auto result = host.executeCommand(
            0, 0, 5, substituteCommand(7, 4, 4), snapshot);
        if (!expect(!result.has_value()
                        && host.lastError() ==
                            script::ScriptSubstituteCommandError::sally_predicate_input_unavailable
                        && !snapshot.scriptSubstitutionSlots[4].has_value(),
                    "unknown required IsSallyBase owner/team input fails without committing the Script slot")) {
            return false;
        }
    }
    return true;
}

bool testMissingProvisionalArmyIndexOrRowIsExplicit() {
    auto missingIndex = makeInputs();
    missingIndex.provisionalArmyIndex.reset();

    auto outOfRangeIndex = makeInputs();
    outOfRangeIndex.provisionalArmyIndex = 30;

    auto missingRow = makeInputs();
    missingRow.armySoldierCounts[5].reset();

    for (const auto* inputs : {&missingIndex, &outOfRangeIndex, &missingRow}) {
        script::ScriptEventRuntimeSnapshot snapshot{};
        snapshot.queue.commandCursor = 0;
        script::ScriptSubstituteCommandHost host(*inputs);
        const auto result = host.executeCommand(
            0, 0, 5, substituteCommand(7, 4, 11), snapshot);
        if (!expect(!result.has_value()
                        && !snapshot.scriptSubstitutionSlots[11].has_value(),
                    "missing/invalid provisional Army row leaves the destination unknown")) {
            return false;
        }
    }
    return expect(!missingIndex.provisionalArmyIndex.has_value(),
                  "the test includes a missing Game +0xABB8 index")
        && expect(outOfRangeIndex.provisionalArmyIndex == 30
                      && missingRow.armySoldierCounts[5] == std::nullopt,
                  "the test distinguishes invalid index from absent ARMY_DATA +0x08");
}

bool testBaseSumAndSallyAdditionUseNativeInt32Wrap() {
    auto inputs = makeInputs();
    inputs.baseSoldierCounts[7] = {
        std::numeric_limits<std::int32_t>::max(),
        1, 0, 0, 0
    };
    inputs.sallyModeFlag = 0;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto baseSum = host.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 9), snapshot);
    if (!expect(baseSum == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[9] ==
                        std::optional<std::int32_t>{
                            std::numeric_limits<std::int32_t>::min()},
                "sum of five BASE_DATA words wraps as a native signed 32-bit accumulation")) {
        return false;
    }

    inputs = makeInputs();
    inputs.baseSoldierCounts[7] = {
        std::numeric_limits<std::int32_t>::max(), 0, 0, 0, 0
    };
    inputs.armySoldierCounts[5] = 1;
    script::ScriptEventRuntimeSnapshot sallySnapshot{};
    sallySnapshot.queue.commandCursor = 0;
    script::ScriptSubstituteCommandHost sallyHost(inputs);
    const auto combined = sallyHost.executeCommand(
        0, 0, 5, substituteCommand(7, 4, 12), sallySnapshot);
    return expect(combined == std::optional<std::int32_t>{0}
                      && sallySnapshot.scriptSubstitutionSlots[12] ==
                          std::optional<std::int32_t>{
                              std::numeric_limits<std::int32_t>::min()},
                  "provisional Army +0x08 addition also uses native int32 wrap");
}

bool testSynchronousCompletionLeavesScriptCursorForCommonPostamble() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag = 0;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 7;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 7, 5, substituteCommand(7, -1, 0), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.queue.commandCursor ==
                          std::optional<std::int32_t>{7}
                      && snapshot.scriptSubstitutionSlots[0] ==
                          std::optional<std::int32_t>{50},
                  "successful substituteScript returns synchronously and leaves cursor +1 to ScriptFunc");
}

bool testMalformedWireAndStaleCursorAreRejected() {
    auto inputs = makeInputs();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    script::ScriptSubstituteCommandHost host(inputs);

    const auto shortCommand = host.executeCommand(0, 3, 5, {5u, 7u, 0u}, snapshot);
    if (!expect(!shortCommand.has_value()
                    && host.lastError() ==
                        script::ScriptSubstituteCommandError::command_too_short,
                "three-byte command cannot be decoded as native substituteScript")) {
        return false;
    }
    const auto mismatch = host.executeCommand(
        0, 2, 5, substituteCommand(7, 0, 0), snapshot);
    return expect(!mismatch.has_value()
                      && host.lastError() ==
                          script::ScriptSubstituteCommandError::script_command_cursor_mismatch
                      && !snapshot.scriptSubstitutionSlots[0].has_value(),
                  "stale command index cannot mutate the Script destination");
}

bool testRouterRoutesOpcodeFiveBeforeGenericFallback() {
    auto inputs = makeInputs();
    inputs.sallyModeFlag = 0;
    script::ScriptSubstituteCommandHost substituteHost(inputs);
    RecordingTextSink sink;
    RecordingFallback fallback;
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback,
        nullptr, nullptr, nullptr, nullptr, nullptr, &substituteHost);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = router.executeCommand(
        0, 0, 5, substituteCommand(7, 2, 4), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[4] ==
                          std::optional<std::int32_t>{30},
                  "router sends opcode 5 to the dedicated substitute writer")
        && expect(fallback.calls == 0 && sink.calls == 0,
                  "opcode 5 does not fall through to generic command or EventText sink");
}

} // namespace

int main() {
    const bool passed =
        testSelectorsZeroThroughThreeReadTheirMatchingSignedBaseWord()
        && testSelectorFourSumsAllFiveSignedWordsAndChecksSally()
        && testSelectorMinusOneReadsNeutralSlotAndSkipsSally()
        && testDestinationGreaterThanNineteenReturnsBeforeAnyBaseRead()
        && testInvalidBaseAndUnsupportedSignedSelectorAreExplicit()
        && testSelectorZeroSkipsSallyWhenItIsNotTheActiveState()
        && testActiveSelectorAddsTheMatchingProvisionalArmyRow()
        && testSelectorFourAddsSallyProvisionalArmyWhenIsSallyBaseTrue()
        && testSallyFalseOnModeOffSelectedBaseMismatchOrTeamMismatch()
        && testSallyPredicateChecksTeamsBeforeSelectedBase()
        && testMissingSallyInputsDoNotBecomeFalse()
        && testMissingActiveStateForPotentiallyActiveSelectorIsExplicit()
        && testMissingBaseOwnerTeamOrActiveTeamFailsOnlyWhenNeeded()
        && testMissingProvisionalArmyIndexOrRowIsExplicit()
        && testBaseSumAndSallyAdditionUseNativeInt32Wrap()
        && testSynchronousCompletionLeavesScriptCursorForCommonPostamble()
        && testMalformedWireAndStaleCursorAreRejected()
        && testRouterRoutesOpcodeFiveBeforeGenericFallback();
    if (!passed) return 1;
    std::cout << "[PASS] 18 Script substituteScript command groups\n";
}
