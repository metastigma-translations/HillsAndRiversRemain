#include "../../core/script/script_event_text_command.hpp"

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

class RecordingScriptRandom final : public script::ScriptCommonRandomHost {
public:
    std::vector<std::uint32_t> outputs;
    mutable std::size_t cursor{0};

    [[nodiscard]] std::optional<std::uint32_t>
    nextScriptMt19937Output() override {
        if (cursor >= outputs.size()) return std::nullopt;
        return outputs[cursor++];
    }

    [[nodiscard]] std::size_t calls() const noexcept {
        return cursor;
    }
};

class RecordingTextSink final : public script::ScriptEventTextSink {
public:
    void setSkipable(bool value) override { skipable = value; }
    void addEventText(const script::ScriptEventTextArguments&) override {
        ++calls;
    }
    bool skipable{false};
    std::size_t calls{0};
};

class RecordingFallback final : public script::ScriptCommandExecutionHost {
public:
    std::optional<std::int32_t> returnValue{0};
    std::size_t calls{0};

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t,
        std::uint8_t,
        const std::vector<std::uint8_t>&,
        script::ScriptEventRuntimeSnapshot&) override {
        ++calls;
        return returnValue;
    }
};

std::vector<std::uint8_t> action6Command(
    std::uint16_t destination,
    std::int8_t operation,
    std::int32_t rhs,
    bool rhsIsExpression = false,
    std::int8_t expressionType = 6) {
    const std::uint32_t bits = static_cast<std::uint32_t>(rhs);
    return {
        3u,
        6u,
        static_cast<std::uint8_t>(destination >> 8u),
        static_cast<std::uint8_t>(destination & 0xFFu),
        static_cast<std::uint8_t>(operation),
        static_cast<std::uint8_t>(rhsIsExpression ? 1 : 0),
        static_cast<std::uint8_t>(expressionType),
        static_cast<std::uint8_t>(bits >> 24u),
        static_cast<std::uint8_t>((bits >> 16u) & 0xFFu),
        static_cast<std::uint8_t>((bits >> 8u) & 0xFFu),
        static_cast<std::uint8_t>(bits & 0xFFu)
    };
}

bool testImmediateAssignmentEstablishesAnUnknownSlot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(4, 0, -123456), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::none,
                  "expressionScript action 6 returns synchronously on assignment")
        && expect(snapshot.scriptSubstitutionSlots[4] ==
                      std::optional<std::int32_t>{-123456}
                      && !snapshot.scriptSubstitutionSlots[3].has_value(),
                  "assignment establishes only its selected previously unknown signed slot")
        && expect(snapshot.queue.commandCursor ==
                      std::optional<std::int32_t>{0},
                  "action-6 handler leaves the common ScriptFunc cursor postamble to its caller");
}

bool testVariableRhsReadsTheCurrentScriptSnapshot() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 2;
    snapshot.scriptSubstitutionSlots[3] = 77;
    script::ScriptExpressionVariableInputs inputs{};
    // This older copied value must not override the live Script snapshot.
    inputs.scriptSubstitutionSlots[3] = -900;

    script::ScriptExpressionAction6CommandHost host(inputs);
    const auto result = host.executeCommand(
        0, 2, 3, action6Command(4, 0, 3, true, 6), snapshot);

    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[4] ==
                          std::optional<std::int32_t>{77},
                  "type-6 RHS is resolved from the current Script snapshot, not stale copied inputs")
        && expect(snapshot.scriptSubstitutionSlots[3] ==
                      std::optional<std::int32_t>{77},
                  "variable RHS resolution does not mutate its source slot");
}

bool testVariableRhsCanResolveExistingGameExpressionOwners() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptExpressionVariableInputs inputs{};
    inputs.turnCountA7F8 = 91;
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(0, 0, 1, true, 0), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[0] ==
                          std::optional<std::int32_t>{91},
                  "action 6 variable RHS reuses the established Game turn-count expression provider");
}

bool testAddAndSubtractRequireKnownDestinationAndWrapToInt32() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.scriptSubstitutionSlots[0] =
        std::numeric_limits<std::int32_t>::max();
    snapshot.scriptSubstitutionSlots[1] =
        std::numeric_limits<std::int32_t>::min();
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto add = host.executeCommand(
        0, 0, 3,
        action6Command(0, 1, 1), snapshot);
    if (!expect(add == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[0] ==
                        std::optional<std::int32_t>{
                            std::numeric_limits<std::int32_t>::min()},
                "32-bit addition wraps INT32_MAX + 1 to INT32_MIN")) {
        return false;
    }

    const auto subtract = host.executeCommand(
        0, 0, 3,
        action6Command(1, 2, 1), snapshot);
    return expect(subtract == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[1] ==
                          std::optional<std::int32_t>{
                              std::numeric_limits<std::int32_t>::max()},
                  "32-bit subtraction wraps INT32_MIN - 1 to INT32_MAX");
}

bool testUnknownRhsAndUnknownExistingDestinationFailAtomically() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 4;
    snapshot.scriptSubstitutionSlots[2] = 333;
    const auto original = snapshot;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto unknownRhs = host.executeCommand(
        0, 4, 3, action6Command(5, 0, 7, true, 6), snapshot);
    if (!expect(!unknownRhs.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction6Error::expression_rhs_unavailable,
                "unknown in-range type-6 RHS remains unavailable")) {
        return false;
    }
    if (!expect(snapshot.scriptSubstitutionSlots ==
                    original.scriptSubstitutionSlots
                    && snapshot.queue.commandCursor == original.queue.commandCursor,
                "unknown RHS leaves Script slots and cursor unchanged")) {
        return false;
    }

    const auto unknownDestination = host.executeCommand(
        0, 4, 3, action6Command(6, 1, 1), snapshot);
    return expect(!unknownDestination.has_value()
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::destination_value_unknown,
                  "add refuses to treat an unknown old destination as zero")
        && expect(snapshot.scriptSubstitutionSlots ==
                      original.scriptSubstitutionSlots
                      && snapshot.queue.commandCursor ==
                          original.queue.commandCursor,
                  "unknown add destination fails without a partial slot/cursor mutation");
}

bool testUnsupportedOperationIsNativeSynchronousNoOp() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.scriptSubstitutionSlots[0] = 123;
    const auto original = snapshot.scriptSubstitutionSlots;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(0, -1, 999), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::none,
                  "unsupported signed operation returns synchronously")
        && expect(snapshot.scriptSubstitutionSlots == original,
                  "unsupported operation does not change any destination slot");
}

bool testInvalidDestinationIsSynchronousNoOp() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(20, 0, 555), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && !snapshot.scriptSubstitutionSlots[0].has_value()
                      && !snapshot.scriptSubstitutionSlots[19].has_value(),
                  "destination index 20 returns natively without writing any slot");
}

bool testOperationThreeUsesExactlyOneScriptLocalRawOutput() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    RecordingScriptRandom random;
    random.outputs = {0x12345670u, 0xABCDEF00u};
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs, &random);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(9, 3, 10), snapshot);
    const std::int32_t expected = static_cast<std::int32_t>(
        (0x12345670u >> 4u) % 11u);

    return expect(result == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[9] ==
                          std::optional<std::int32_t>{expected},
                  "operation 3 assigns the native (raw_output >> 4) % (rhs+1) result")
        && expect(random.calls() == 1u && host.rngCalls() == 1u,
                  "positive bound consumes exactly one Script-local MT output");
}

bool testOperationThreeBoundNonPositiveReturnsZeroWithoutRngHost() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto zeroBound = host.executeCommand(
        0, 0, 3, action6Command(0, 3, -1), snapshot);
    if (!expect(zeroBound == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[0] ==
                        std::optional<std::int32_t>{0}
                    && host.rngCalls() == 0u,
                "bound zero returns native zero without an RNG host or draw")) {
        return false;
    }

    const auto negativeBound = host.executeCommand(
        0, 0, 3, action6Command(1, 3, -2), snapshot);
    return expect(negativeBound == std::optional<std::int32_t>{0}
                      && snapshot.scriptSubstitutionSlots[1] ==
                          std::optional<std::int32_t>{0}
                      && host.rngCalls() == 0u,
                  "negative Common::Random bound returns zero without consuming MT state");
}

bool testOperationThreeRequiresHostForPositiveBoundAndIsFailureAtomic() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.scriptSubstitutionSlots[3] = 90;
    const auto original = snapshot;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(4, 3, 5), snapshot);
    return expect(!result.has_value()
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::script_rng_host_missing,
                  "positive randomized bound without the Script-local RNG host is explicitly unavailable")
        && expect(snapshot.scriptSubstitutionSlots ==
                      original.scriptSubstitutionSlots
                      && snapshot.queue.commandCursor ==
                          original.queue.commandCursor,
                  "missing RNG host leaves the entire Script substitution state unchanged");
}

bool testRngHostOutputUnavailableDoesNotMutateDestination() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    RecordingScriptRandom random; // No output available.
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs, &random);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(4, 3, 5), snapshot);
    return expect(!result.has_value()
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::script_rng_output_unavailable,
                  "an RNG service without an output cannot silently manufacture a random value")
        && expect(!snapshot.scriptSubstitutionSlots[4].has_value()
                      && random.calls() == 0u,
                  "missing raw MT output preserves destination and records no completed draw");
}

bool testRngDrawPrecedesInvalidDestinationNoOp() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    RecordingScriptRandom random;
    random.outputs = {0xFFFFFFFFu};
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs, &random);

    const auto result = host.executeCommand(
        0, 0, 3, action6Command(20, 3, 5), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                      && random.calls() == 1u,
                  "native randomization runs before action-6 destination bounds and still consumes one output")
        && expect(!snapshot.scriptSubstitutionSlots[19].has_value(),
                  "invalid destination remains an array no-op after the native pre-dispatch draw");
}

bool testMalformedWireAndStaleCursorAreRejectedBeforeMutation() {
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 3;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost host(inputs);

    const auto shortCommand = host.executeCommand(
        0, 3, 3, {3u, 6u, 0u, 0u}, snapshot);
    if (!expect(!shortCommand.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction6Error::command_too_short,
                "short action-6 native string is rejected")) {
        return false;
    }

    const auto mismatched = host.executeCommand(
        0, 2, 3, action6Command(0, 0, 1), snapshot);
    if (!expect(!mismatched.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction6Error::script_command_cursor_mismatch,
                "stale command index cannot mutate the Script slot")) {
        return false;
    }
    snapshot.queue.commandCursor =
        std::numeric_limits<std::int32_t>::max();
    const auto overflow = host.executeCommand(
        0, std::numeric_limits<std::int32_t>::max(),
        3, action6Command(0, 0, 1), snapshot);
    return expect(!overflow.has_value()
                      && host.lastError() ==
                          script::ScriptExpressionAction6Error::script_command_cursor_overflow
                      && !snapshot.scriptSubstitutionSlots[0].has_value(),
                  "cursor overflow is rejected before slot mutation");
}


class RecordingExpressionAction5Runtime final
    : public script::ScriptExpressionAction5RuntimeHost {
public:
    using Words = script::ScriptExpressionAction5ArmyWords;
    std::optional<std::int32_t> eventArmyIndex{6};
    std::array<std::optional<Words>, 30> rows{};
    std::array<std::optional<std::int32_t>, 4> totals{};
    std::optional<std::int32_t> neutralTotal{0};
    std::size_t commits{0};
    std::size_t refreshes{0};
    bool routeReleased{false};
    bool armyInitialized{false};
    bool allowCommit{true};

    [[nodiscard]] std::optional<std::int32_t>
    currentEventArmyIndex() const noexcept override { return eventArmyIndex; }

    [[nodiscard]] std::optional<Words>
    armyRecordRawWords(std::size_t armyIndex) const noexcept override {
        if (armyIndex >= rows.size()) return std::nullopt;
        return rows[armyIndex];
    }

    [[nodiscard]] std::optional<std::int32_t>
    nativeGetSoldierCount(std::int32_t ownerStateIndex) const noexcept override {
        if (ownerStateIndex < -1 || ownerStateIndex >= 4) return 0;
        return ownerStateIndex == -1
            ? neutralTotal
            : totals[static_cast<std::size_t>(ownerStateIndex)];
    }

    [[nodiscard]] bool commitArmyMutation(
        std::size_t armyIndex, const Words& words,
        bool initializeArmy) noexcept override {
        if (!allowCommit || armyIndex >= rows.size() || !rows[armyIndex].has_value()) {
            return false;
        }
        rows[armyIndex] = words;
        ++commits;
        if (initializeArmy) {
            routeReleased = true;
            armyInitialized = true;
            (*rows[armyIndex])[0] = -1;
            (*rows[armyIndex])[1] = -1;
            (*rows[armyIndex])[2] = 0;
            if (eventArmyIndex == static_cast<std::int32_t>(armyIndex)) {
                eventArmyIndex = -1;
            }
        }
        return true;
    }

    void refreshExpressionVariableInputs(
        script::ScriptExpressionVariableInputs& inputs) override {
        ++refreshes;
        inputs.eventArmyIndexA800 = eventArmyIndex;
        inputs.eventArmyArguments = {};
        if (!eventArmyIndex.has_value() || *eventArmyIndex < 0 ||
            *eventArmyIndex >= static_cast<std::int32_t>(rows.size())) return;
        const auto& row = rows[static_cast<std::size_t>(*eventArmyIndex)];
        if (!row.has_value()) return;
        inputs.eventArmyArguments[0] = (*row)[0];
        inputs.eventArmyArguments[1] = (*row)[2];
        inputs.eventArmyArguments[2] = (*row)[5];
    }
};

std::vector<std::uint8_t> action5Command(
    std::uint16_t subselector, std::int8_t operation, std::int32_t rhs,
    bool rhsIsExpression = false, std::int8_t expressionType = 5) {
    const std::uint32_t bits = static_cast<std::uint32_t>(rhs);
    return {
        3u, 5u,
        static_cast<std::uint8_t>(subselector >> 8u),
        static_cast<std::uint8_t>(subselector & 0xFFu),
        static_cast<std::uint8_t>(operation),
        static_cast<std::uint8_t>(rhsIsExpression ? 1 : 0),
        static_cast<std::uint8_t>(expressionType),
        static_cast<std::uint8_t>(bits >> 24u),
        static_cast<std::uint8_t>(bits >> 16u),
        static_cast<std::uint8_t>(bits >> 8u),
        static_cast<std::uint8_t>(bits)
    };
}

bool testActionFiveOwnerSetterClampsAndRefreshesTypeFiveInputs() {
    RecordingExpressionAction5Runtime runtime;
    RecordingScriptRandom random;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction5CommandHost host(inputs, runtime, &random);
    RecordingExpressionAction5Runtime::Words row{{
        1, -1, 47, 8, 2, 12, 3, 10, 100, 4, 5, 6, 7, 1
    }};
    runtime.rows[6] = row;

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto variableAssign = host.executeCommand(
        0, 0, 3, action5Command(0, 0, 1, true, 5), snapshot);
    if (!expect(variableAssign == std::optional<std::int32_t>{0}
                    && (*runtime.rows[6])[0] == 3
                    && runtime.refreshes == 2,
                "selector-5 owner assignment resolves the current type-5 row and caps at 3")) {
        return false;
    }
    snapshot.queue.commandCursor = 1;
    const auto add = host.executeCommand(
        0, 1, 3, action5Command(0, 1, 8), snapshot);
    if (!expect(add == std::optional<std::int32_t>{0}
                    && (*runtime.rows[6])[0] == 3,
                "selector-5 owner addition applies the native upper cap")) {
        return false;
    }
    snapshot.queue.commandCursor = 2;
    const auto subtract = host.executeCommand(
        0, 2, 3, action5Command(0, 2, 9), snapshot);
    return expect(subtract == std::optional<std::int32_t>{0}
                    && (*runtime.rows[6])[0] == 0
                    && runtime.commits == 3
                    && host.lastUpdatedArmyIndex() == std::optional<std::size_t>{6},
                  "selector-5 owner subtraction clamps at zero");
}

bool testActionFiveSoldierSetterAppliesGetSoldierGlobalCap() {
    RecordingExpressionAction5Runtime runtime;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction5CommandHost host(inputs, runtime);
    RecordingExpressionAction5Runtime::Words row{{
        1, 0, 300, 8, 2, 12, 3, 10, 100, 4, 5, 6, 7, 1
    }};
    runtime.rows[6] = row;
    runtime.totals[1] = 1200;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = host.executeCommand(
        0, 0, 3, action5Command(1, 0, 500), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                    && (*runtime.rows[6])[2] == 99
                    && !runtime.armyInitialized,
                  "selector-5 soldier assignment subtracts GetSoldier excess to leave total 999");
}

bool testActionFiveZeroSoldiersReleasesAndRunsArmyInit() {
    RecordingExpressionAction5Runtime runtime;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction5CommandHost host(inputs, runtime);
    RecordingExpressionAction5Runtime::Words row{{
        1, 0, 10, 5, 2, 8, 3, 10, 100, 4, 5, 6, 7, 1
    }};
    runtime.rows[6] = row;
    runtime.totals[1] = 10;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = host.executeCommand(
        0, 0, 3, action5Command(1, 0, 0), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                    && runtime.routeReleased
                    && runtime.armyInitialized
                    && runtime.eventArmyIndex == std::optional<std::int32_t>{-1}
                    && (*runtime.rows[6])[0] == -1
                    && (*runtime.rows[6])[1] == -1
                    && (*runtime.rows[6])[2] == 0
                    && (*runtime.rows[6])[3] == 5,
                  "zero selector-5 soldiers releases its route then runs partial ArmyInit");
}

bool testActionFiveRouteReversalKeepsOtherWordsAndConsumesRandomPrelude() {
    RecordingExpressionAction5Runtime runtime;
    RecordingScriptRandom random;
    random.outputs = {0xA0u};
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction5CommandHost host(inputs, runtime, &random);
    RecordingExpressionAction5Runtime::Words row{{
        1, 6, 11, 4, 1, 7, 2, 30, 100, 55, 66, 77, 88, 3
    }};
    runtime.rows[8] = row;
    runtime.eventArmyIndex = 8;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = host.executeCommand(
        0, 0, 3, action5Command(2, 3, 5), snapshot);
    if (!expect(result == std::optional<std::int32_t>{0}
                    && host.rngCalls() == 1
                    && random.calls() == 1,
                "selector-5 route reversal consumes its common operation-3 RNG prelude")) {
        return false;
    }
    const auto& reversed = *runtime.rows[8];
    return expect(reversed[1] == -1
                    && reversed[3] == 7
                    && reversed[4] == 2
                    && reversed[5] == 4
                    && reversed[6] == 1
                    && reversed[7] == 70
                    && reversed[8] == 100
                    && reversed[9] == 55
                    && reversed[10] == 66
                    && reversed[13] == 3,
                  "selector-5 reversal reflects route fields and preserves unspecified words");
}

bool testActionFiveUnknownAndAbsentSelectorsStayDistinct() {
    RecordingExpressionAction5Runtime runtime;
    RecordingScriptRandom random;
    random.outputs = {0x30u};
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction5CommandHost host(inputs, runtime, &random);
    runtime.eventArmyIndex.reset();
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto unknown = host.executeCommand(
        0, 0, 3, action5Command(0, 0, 1), snapshot);
    if (!expect(!unknown.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction5Error::current_event_army_unknown
                    && runtime.commits == 0,
                "unknown Game +0xA800 prevents selector-5 mutation")) {
        return false;
    }
    runtime.eventArmyIndex = -1;
    snapshot.queue.commandCursor = 1;
    const auto absent = host.executeCommand(
        0, 1, 3, action5Command(0, 3, 5), snapshot);
    return expect(absent == std::optional<std::int32_t>{0}
                    && random.calls() == 1
                    && runtime.commits == 0,
                  "known -1 selector is a native no-op after the common random prelude");
}

bool testActionFiveRouterDispatchesOnlyTheDedicatedSelector() {
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    RecordingTextSink sink;
    RecordingFallback fallback;
    RecordingExpressionAction5Runtime runtime;
    RecordingScriptRandom random;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost action6(inputs);
    script::ScriptExpressionAction5CommandHost action5(inputs, runtime, &random);
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback, nullptr, nullptr, nullptr, nullptr,
        &action6, nullptr, &action5);
    RecordingExpressionAction5Runtime::Words row{{
        0, -1, 50, 8, 2, 12, 3, 10, 100, 4, 5, 6, 7, 1
    }};
    runtime.rows[6] = row;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto action5Result = router.executeCommand(
        0, 0, 3, action5Command(0, 0, 2), snapshot);
    if (!expect(action5Result == std::optional<std::int32_t>{0}
                    && (*runtime.rows[6])[0] == 2
                    && fallback.calls == 0,
                "router dispatches outer selector 5 to current-army command host")) {
        return false;
    }
    snapshot.queue.commandCursor = 1;
    const auto action6Result = router.executeCommand(
        0, 1, 3, action6Command(3, 0, 444), snapshot);
    return expect(action6Result == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[3] ==
                        std::optional<std::int32_t>{444}
                    && fallback.calls == 0,
                  "router keeps outer selector 6 on the independent +0x78 writer");
}

bool testRouterRoutesOnlyActionSixAndFallsBackForOtherExpressionActions() {
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    RecordingTextSink sink;
    RecordingFallback fallback;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction6CommandHost expressionHost(inputs);
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback,
        nullptr, nullptr, nullptr, nullptr, &expressionHost);

    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto action6 = router.executeCommand(
        0, 0, 3, action6Command(1, 0, 222), snapshot);
    if (!expect(action6 == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[1] ==
                        std::optional<std::int32_t>{222}
                    && fallback.calls == 0,
                "router dispatches expression action 6 to the dedicated writer")) {
        return false;
    }

    auto otherAction = action6Command(2, 0, 333);
    otherAction[1] = 5; // Another expressionScript action selector.
    const auto fallbackResult = router.executeCommand(
        0, 1, 3, otherAction, snapshot);
    return expect(fallbackResult == std::optional<std::int32_t>{0}
                      && fallback.calls == 1
                      && !snapshot.scriptSubstitutionSlots[2].has_value(),
                  "other expressionScript action selectors remain delegated to the generic command host");
}

class RecordingExpressionAction3Runtime final
    : public script::ScriptExpressionAction3RuntimeHost {
public:
    std::array<std::optional<std::int32_t>, 4> teamIndices{};
    std::size_t writes{0};
    std::size_t betrayCalls{0};
    std::size_t refreshes{0};
    bool allowWrite{true};

    [[nodiscard]] bool applyExpressionSelector3(
        std::int32_t stateIndex,
        std::int32_t expectedOldTeam,
        std::int32_t newTeam) noexcept override {
        if (!allowWrite || stateIndex < 0 || stateIndex >= 4) return false;
        auto& current = teamIndices[static_cast<std::size_t>(stateIndex)];
        if (!current.has_value() || *current != expectedOldTeam) return false;
        if (expectedOldTeam != newTeam) ++betrayCalls;
        current = newTeam;
        ++writes;
        return true;
    }

    void refreshExpressionVariableInputs(
        script::ScriptExpressionVariableInputs& inputs) override {
        ++refreshes;
        inputs.teamIndexByState = teamIndices;
    }
};

std::vector<std::uint8_t> action3Command(
    std::uint16_t stateIndex,
    std::int8_t operation,
    std::int32_t rhs,
    bool rhsIsExpression = false,
    std::int8_t expressionType = 6,
    std::int32_t expressionArgument = 0) {
    const std::uint32_t bits = static_cast<std::uint32_t>(
        rhsIsExpression ? expressionArgument : rhs);
    return {
        3u, 3u,
        static_cast<std::uint8_t>(stateIndex >> 8u),
        static_cast<std::uint8_t>(stateIndex & 0xFFu),
        static_cast<std::uint8_t>(operation),
        static_cast<std::uint8_t>(rhsIsExpression ? 1 : 0),
        static_cast<std::uint8_t>(expressionType),
        static_cast<std::uint8_t>(bits >> 24u),
        static_cast<std::uint8_t>(bits >> 16u),
        static_cast<std::uint8_t>(bits >> 8u),
        static_cast<std::uint8_t>(bits)
    };
}

class RecordingExpressionAction4Runtime final
    : public script::ScriptExpressionAction4RuntimeHost {
public:
    std::array<std::optional<std::int32_t>, 4> generalIndices{};
    std::optional<std::int32_t> eventArmyIndex{6};
    std::array<std::optional<std::int32_t>, 3> eventArmyArguments{{2, 47, 11}};
    std::size_t writes{0};
    std::size_t refreshes{0};
    bool allowWrite{true};

    [[nodiscard]] bool setStateGeneralIndex(
        std::int32_t stateIndex, std::int32_t value) noexcept override {
        if (!allowWrite || stateIndex < 0 || stateIndex >= 4) return false;
        generalIndices[static_cast<std::size_t>(stateIndex)] = value;
        ++writes;
        return true;
    }

    void refreshExpressionVariableInputs(
        script::ScriptExpressionVariableInputs& inputs) override {
        ++refreshes;
        inputs.eventArmyIndexA800 = eventArmyIndex;
        inputs.eventArmyArguments = eventArmyArguments;
        for (std::size_t i = 0; i < generalIndices.size(); ++i) {
            inputs.generalIndexByState[i] = generalIndices[i];
        }
    }
};

std::vector<std::uint8_t> action4Command(
    std::uint16_t stateIndex,
    std::int8_t operation,
    std::int32_t rhs,
    bool rhsIsExpression = false,
    std::int8_t expressionType = 5,
    std::int32_t expressionArgument = 0) {
    const std::uint32_t bits = static_cast<std::uint32_t>(
        rhsIsExpression ? expressionArgument : rhs);
    return {
        3u, 4u,
        static_cast<std::uint8_t>(stateIndex >> 8u),
        static_cast<std::uint8_t>(stateIndex & 0xFFu),
        static_cast<std::uint8_t>(operation),
        static_cast<std::uint8_t>(rhsIsExpression ? 1 : 0),
        static_cast<std::uint8_t>(expressionType),
        static_cast<std::uint8_t>(bits >> 24u),
        static_cast<std::uint8_t>(bits >> 16u),
        static_cast<std::uint8_t>(bits >> 8u),
        static_cast<std::uint8_t>(bits)
    };
}

bool testActionThreeCallsBetrayOnlyForChangedTeamAndAlwaysCompletesFinalStore() {
    RecordingExpressionAction3Runtime runtime;
    runtime.teamIndices[1] = 0;
    script::ScriptExpressionVariableInputs inputs{};
    inputs.teamIndexByState = runtime.teamIndices;
    script::ScriptExpressionAction3CommandHost host(inputs, runtime);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;

    const auto changed = host.executeCommand(
        0, 0, 3, action3Command(1, 0, 2), snapshot);
    if (!expect(changed == std::optional<std::int32_t>{0}
                    && runtime.teamIndices[1] == std::optional<std::int32_t>{2}
                    && runtime.writes == 1
                    && runtime.betrayCalls == 1
                    && host.lastBetrayFuncCalled()
                    && host.lastOldTeamIndex() == std::optional<std::int32_t>{0},
                "selector 3 invokes BetrayFunc once when STATE_DATA +0x00 changes")) {
        return false;
    }

    snapshot.queue.commandCursor = 1;
    const auto unchanged = host.executeCommand(
        0, 1, 3, action3Command(1, 0, 2), snapshot);
    return expect(unchanged == std::optional<std::int32_t>{0}
                    && runtime.teamIndices[1] == std::optional<std::int32_t>{2}
                    && runtime.writes == 2
                    && runtime.betrayCalls == 1
                    && !host.lastBetrayFuncCalled()
                    && host.lastWrittenValue() == std::optional<std::int32_t>{2},
                  "equal old/new team skips BetrayFunc but retains the selector's final +0x00 store");
}

bool testActionThreeRejectsRhsAndStateIndexAfterCommonPrelude() {
    RecordingExpressionAction3Runtime runtime;
    runtime.teamIndices[1] = 0;
    script::ScriptExpressionVariableInputs inputs{};
    inputs.teamIndexByState = runtime.teamIndices;
    RecordingScriptRandom random;
    random.outputs = {0x20u};
    script::ScriptExpressionAction3CommandHost host(inputs, runtime, &random);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;

    const auto rhsOutOfRange = host.executeCommand(
        0, 0, 3, action3Command(1, 0, 4), snapshot);
    if (!expect(rhsOutOfRange == std::optional<std::int32_t>{0}
                    && runtime.writes == 0,
                "selector 3 treats unsigned RHS outside 0..3 as a synchronous no-op")) {
        return false;
    }

    snapshot.queue.commandCursor = 1;
    const auto invalidIndex = host.executeCommand(
        0, 1, 3, action3Command(4, 3, 6), snapshot);
    return expect(!invalidIndex.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction3Error::invalid_state_index
                    && random.calls() == 1
                    && runtime.writes == 0,
                  "selector-3 operation-three RNG runs before safe rejection of an invalid four-row index");
}

bool testActionThreeResolvesExpressionRhsAndUsesScriptLocalRandom() {
    RecordingExpressionAction3Runtime runtime;
    runtime.teamIndices[2] = 0;
    script::ScriptExpressionVariableInputs inputs{};
    inputs.teamIndexByState = runtime.teamIndices;
    script::ScriptExpressionAction3CommandHost host(inputs, runtime);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    snapshot.scriptSubstitutionSlots[0] = 3;
    inputs.scriptSubstitutionSlots = snapshot.scriptSubstitutionSlots;

    const auto expression = host.executeCommand(
        0, 0, 3, action3Command(2, 0, 0, true, 6, 0), snapshot);
    if (!expect(expression == std::optional<std::int32_t>{0}
                    && runtime.teamIndices[2] == std::optional<std::int32_t>{3}
                    && runtime.betrayCalls == 1,
                "selector-3 resolves its RHS from the current Script substitution slot")) {
        return false;
    }

    RecordingExpressionAction3Runtime randomRuntime;
    randomRuntime.teamIndices[0] = 0;
    script::ScriptExpressionVariableInputs randomInputs{};
    randomInputs.teamIndexByState = randomRuntime.teamIndices;
    RecordingScriptRandom random;
    random.outputs = {0x20u};
    script::ScriptExpressionAction3CommandHost randomHost(
        randomInputs, randomRuntime, &random);
    snapshot.queue.commandCursor = 1;
    const auto randomResult = randomHost.executeCommand(
        0, 1, 3, action3Command(0, 3, 6), snapshot);
    return expect(randomResult == std::optional<std::int32_t>{0}
                    && randomRuntime.teamIndices[0] ==
                        std::optional<std::int32_t>{2}
                    && random.calls() == 1
                    && randomHost.lastWrittenValue() ==
                        std::optional<std::int32_t>{2},
                  "selector-3 operation three uses one Script-local MT output and writes its bounded team value");
}

bool testActionThreeRouterDispatchesDedicatedSelectorWithoutStealingFourFiveSix() {
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    RecordingTextSink sink;
    RecordingFallback fallback;
    RecordingExpressionAction3Runtime runtime3;
    runtime3.teamIndices[0] = 0;
    script::ScriptExpressionVariableInputs inputs{};
    inputs.teamIndexByState = runtime3.teamIndices;
    script::ScriptExpressionAction3CommandHost action3(inputs, runtime3);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;

    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, &action3);

    const auto three = router.executeCommand(
        0, 0, 3, action3Command(0, 0, 2), snapshot);
    return expect(three == std::optional<std::int32_t>{0}
                    && runtime3.teamIndices[0] ==
                        std::optional<std::int32_t>{2}
                    && runtime3.betrayCalls == 1
                    && fallback.calls == 0,
                  "router sends only outer selector 3 to the dedicated Betray runtime host");
}

bool testActionFourWritesNativeGeneralIndexAndRejectsRhsOutsideZeroToEleven() {
    RecordingExpressionAction4Runtime runtime;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction4CommandHost host(inputs, runtime);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;

    const auto eleven = host.executeCommand(
        0, 0, 3, action4Command(3, 0, 11), snapshot);
    if (!expect(eleven == std::optional<std::int32_t>{0}
                    && runtime.generalIndices[3] == std::optional<std::int32_t>{11}
                    && host.lastStateIndex() == std::optional<std::int32_t>{3},
                "selector-4 writes the inclusive upper native value 11 to STATE_DATA +0x14")) {
        return false;
    }

    snapshot.queue.commandCursor = 1;
    const auto twelve = host.executeCommand(
        0, 1, 3, action4Command(2, 0, 12), snapshot);
    snapshot.queue.commandCursor = 2;
    const auto negative = host.executeCommand(
        0, 2, 3, action4Command(2, 0, -1), snapshot);
    return expect(twelve == std::optional<std::int32_t>{0}
                    && negative == std::optional<std::int32_t>{0}
                    && !runtime.generalIndices[2].has_value()
                    && runtime.writes == 1,
                  "selector-4 preserves native unsigned range guard and no-op values outside 0..11");
}

bool testActionFourResolvesExpressionRhsFromCurrentGameInputs() {
    RecordingExpressionAction4Runtime runtime;
    runtime.eventArmyArguments[0] = 3;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction4CommandHost host(inputs, runtime);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = host.executeCommand(
        0, 0, 3, action4Command(2, 1, 0, true, 5, 0), snapshot);
    return expect(result == std::optional<std::int32_t>{0}
                    && runtime.generalIndices[2] == std::optional<std::int32_t>{3}
                    && runtime.refreshes == 2,
                  "selector-4 expression RHS reads current type-5 army data then refreshes shared inputs after write");
}

bool testActionFourOperationThreeUsesScriptLocalRandomBeforeStateValidation() {
    RecordingExpressionAction4Runtime runtime;
    RecordingScriptRandom random;
    random.outputs = {0xA0u, 0xA0u};
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction4CommandHost host(inputs, runtime, &random);
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto result = host.executeCommand(
        0, 0, 3, action4Command(1, 3, 6), snapshot);
    if (!expect(result == std::optional<std::int32_t>{0}
                    && runtime.generalIndices[1] == std::optional<std::int32_t>{3}
                    && host.rngCalls() == 1
                    && random.calls() == 1,
                "selector-4 operation three uses one Script-local random output and stores the bounded value")) {
        return false;
    }
    snapshot.queue.commandCursor = 1;
    const auto badState = host.executeCommand(
        0, 1, 3, action4Command(4, 3, 6), snapshot);
    return expect(!badState.has_value()
                    && host.lastError() ==
                        script::ScriptExpressionAction4Error::invalid_state_index
                    && random.calls() == 2
                    && runtime.writes == 1,
                  "selector-4 consumes operation-three RNG before rejecting an unsafe STATE_DATA row index");
}

bool testActionFourRouterDispatchDoesNotStealActionFiveOrSix() {
    std::array<std::optional<std::int32_t>, 4> generalIds{};
    RecordingTextSink sink;
    RecordingFallback fallback;
    RecordingExpressionAction4Runtime runtime4;
    RecordingExpressionAction5Runtime runtime5;
    RecordingScriptRandom random;
    script::ScriptExpressionVariableInputs inputs{};
    script::ScriptExpressionAction4CommandHost action4(inputs, runtime4, &random);
    script::ScriptExpressionAction5CommandHost action5(inputs, runtime5, &random);
    script::ScriptExpressionAction6CommandHost action6(inputs);
    script::ScriptEventTextCommandRouter router(
        generalIds, sink, fallback, nullptr, nullptr, nullptr, nullptr,
        &action6, nullptr, &action5, &action4);

    RecordingExpressionAction5Runtime::Words currentArmy{{
        0, -1, 50, 8, 2, 12, 3, 10, 100, 4, 5, 6, 7, 1
    }};
    runtime5.rows[6] = currentArmy;
    script::ScriptEventRuntimeSnapshot snapshot{};
    snapshot.queue.commandCursor = 0;
    const auto four = router.executeCommand(
        0, 0, 3, action4Command(1, 0, 8), snapshot);
    if (!expect(four == std::optional<std::int32_t>{0}
                    && runtime4.generalIndices[1] == std::optional<std::int32_t>{8}
                    && runtime5.commits == 0
                    && fallback.calls == 0,
                "router dispatches outer selector 4 to STATE_DATA +0x14 writer")) {
        return false;
    }
    snapshot.queue.commandCursor = 1;
    const auto five = router.executeCommand(
        0, 1, 3, action5Command(0, 0, 2), snapshot);
    if (!expect(five == std::optional<std::int32_t>{0}
                    && (*runtime5.rows[6])[0] == 2,
                "router retains outer selector 5 current-army mutation")) {
        return false;
    }
    snapshot.queue.commandCursor = 2;
    const auto six = router.executeCommand(
        0, 2, 3, action6Command(2, 0, 444), snapshot);
    return expect(six == std::optional<std::int32_t>{0}
                    && snapshot.scriptSubstitutionSlots[2] ==
                        std::optional<std::int32_t>{444}
                    && fallback.calls == 0,
                  "router retains outer selector 6 Script +0x78 mutation");
}

} // namespace

int main() {
    const bool passed =
        testImmediateAssignmentEstablishesAnUnknownSlot()
        && testVariableRhsReadsTheCurrentScriptSnapshot()
        && testVariableRhsCanResolveExistingGameExpressionOwners()
        && testAddAndSubtractRequireKnownDestinationAndWrapToInt32()
        && testUnknownRhsAndUnknownExistingDestinationFailAtomically()
        && testUnsupportedOperationIsNativeSynchronousNoOp()
        && testInvalidDestinationIsSynchronousNoOp()
        && testOperationThreeUsesExactlyOneScriptLocalRawOutput()
        && testOperationThreeBoundNonPositiveReturnsZeroWithoutRngHost()
        && testOperationThreeRequiresHostForPositiveBoundAndIsFailureAtomic()
        && testRngHostOutputUnavailableDoesNotMutateDestination()
        && testRngDrawPrecedesInvalidDestinationNoOp()
        && testMalformedWireAndStaleCursorAreRejectedBeforeMutation()
        && testActionFiveOwnerSetterClampsAndRefreshesTypeFiveInputs()
        && testActionFiveSoldierSetterAppliesGetSoldierGlobalCap()
        && testActionFiveZeroSoldiersReleasesAndRunsArmyInit()
        && testActionFiveRouteReversalKeepsOtherWordsAndConsumesRandomPrelude()
        && testActionFiveUnknownAndAbsentSelectorsStayDistinct()
        && testActionFiveRouterDispatchesOnlyTheDedicatedSelector()
        && testActionFourWritesNativeGeneralIndexAndRejectsRhsOutsideZeroToEleven()
        && testActionFourResolvesExpressionRhsFromCurrentGameInputs()
        && testActionFourOperationThreeUsesScriptLocalRandomBeforeStateValidation()
        && testActionFourRouterDispatchDoesNotStealActionFiveOrSix()
        && testRouterRoutesOnlyActionSixAndFallsBackForOtherExpressionActions()

        && testActionThreeCallsBetrayOnlyForChangedTeamAndAlwaysCompletesFinalStore()
        && testActionThreeRejectsRhsAndStateIndexAfterCommonPrelude()
        && testActionThreeResolvesExpressionRhsAndUsesScriptLocalRandom()
        && testActionThreeRouterDispatchesDedicatedSelectorWithoutStealingFourFiveSix();
    if (!passed) return 1;
    std::cout << "[PASS] 28 expressionScript action-3/action-4/action-5/action-6 command groups\n";
}
