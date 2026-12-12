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
        && testRouterRoutesOnlyActionSixAndFallsBackForOtherExpressionActions();
    if (!passed) return 1;
    std::cout << "[PASS] 14 expressionScript action-6 command groups\n";
}
