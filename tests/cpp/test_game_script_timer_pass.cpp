#include "../../core/game/game_script_timer_pass.hpp"
#include "../../core/script/script_event_runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <limits>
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

bool testTimerOffSkipsMutationAndTypeFiveEventCheck() {
    const auto result = game::advanceGameScriptTimerPass(0x00u, 42);
    return expect(result.status == game::GameScriptTimerPassStatus::timer_off,
                  "timer-off flag returns before timer work")
        && expect(result.timerBefore == 42 && result.timerAfter == 42,
                  "timer-off path preserves Game +0x14")
        && expect(!result.eventCheckRequested,
                  "timer-off path skips EventCheck(5,0,0,0)");
}

bool testCountUpIncrementsAndRequestsTypeFiveEventCheck() {
    const auto result = game::advanceGameScriptTimerPass(0x03u, 20);
    return expect(result.status == game::GameScriptTimerPassStatus::updated
                      && result.countUp,
                  "timer-on bit plus count-up bit selects increment")
        && expect(result.timerBefore == 20 && result.timerAfter == 21
                      && !result.clampedToMaximum && !result.clampedToZero,
                  "count-up increments once without reaching the supplied maximum")
        && expect(result.eventCheckRequested,
                  "timer-on pass requests EventCheck(5,0,0,0) after the write");
}

bool testCountUpClampsOnlyWhenIncrementExceedsNativeMaximum() {
    static_assert(game::kNativeScriptTimerMaximum == 0x001340CA);
    const auto atMaximum = game::advanceGameScriptTimerPass(
        0x03u, game::kNativeScriptTimerMaximum);
    const auto belowMaximum = game::advanceGameScriptTimerPass(
        0x03u, game::kNativeScriptTimerMaximum - 1);
    return expect(atMaximum.timerAfter == game::kNativeScriptTimerMaximum
                      && atMaximum.clampedToMaximum,
                  "increment beyond the native 1,261,770 maximum clamps back to the constant")
        && expect(belowMaximum.timerAfter == game::kNativeScriptTimerMaximum
                      && !belowMaximum.clampedToMaximum,
                  "increment exactly to the native maximum does not take the clamp branch");
}

bool testNativeMaximumIsTheSameLiteralForArmV6AndArmV7() {
    constexpr std::int32_t armv7Literal = 0x001340CA;
    constexpr std::int32_t armv6Literal = 0x001340CA;
    static_assert(game::kNativeScriptTimerMaximum == armv7Literal);
    static_assert(game::kNativeScriptTimerMaximum == armv6Literal);
    return expect(armv7Literal == armv6Literal
                      && game::kNativeScriptTimerMaximum == 1261770,
                  "both native slices return the same unconditional Script::getTimerMax literal");
}

bool testCountDownDecrementsAndClampsAtZero() {
    const auto positive = game::advanceGameScriptTimerPass(0x01u, 2);
    const auto one = game::advanceGameScriptTimerPass(0x01u, 1);
    const auto zero = game::advanceGameScriptTimerPass(0x01u, 0);
    return expect(!positive.countUp && positive.timerAfter == 1
                      && !positive.clampedToZero,
                  "count-down subtracts exactly one from a positive value")
        && expect(one.timerAfter == 0 && !one.clampedToZero,
                  "one decrements naturally to zero without underflow clamp")
        && expect(zero.timerAfter == 0 && zero.clampedToZero,
                  "zero decrements negative then clamps back to zero")
        && expect(positive.eventCheckRequested && one.eventCheckRequested
                      && zero.eventCheckRequested,
                  "each timer-on count-down pass requests the type-five event check");
}

bool testOnlyTheTwoLowTimerFlagBitsControlThePass() {
    const auto result = game::advanceGameScriptTimerPass(0xF3u, 7);
    const auto countUpOnlyButOff =
        game::advanceGameScriptTimerPass(0xF2u, 7);
    return expect(result.countUp && result.timerAfter == 8
                      && result.eventCheckRequested,
                  "upper flag bits do not change timer-on/count-up behavior")
        && expect(countUpOnlyButOff.status ==
                      game::GameScriptTimerPassStatus::timer_off
                      && countUpOnlyButOff.timerAfter == 7
                      && !countUpOnlyButOff.eventCheckRequested,
                  "count-up bit alone does not activate a timer");
}

bool testNativeSigned32ArithmeticWrapIsPreserved() {
    const auto up = game::advanceGameScriptTimerPass(
        0x03u, std::numeric_limits<std::int32_t>::max());
    const auto down = game::advanceGameScriptTimerPass(
        0x01u, std::numeric_limits<std::int32_t>::min());
    return expect(up.timerAfter == std::numeric_limits<std::int32_t>::min()
                      && !up.clampedToMaximum,
                  "count-up increment wraps at 32 bits before the signed max comparison")
        && expect(down.timerAfter == std::numeric_limits<std::int32_t>::max()
                      && !down.clampedToZero,
                  "count-down decrement wraps at 32 bits before the signed zero comparison");
}


struct RecordingScriptEventHost final : script::ScriptEventPredicateHost {
    std::vector<std::optional<bool>> appearanceResults{};
    mutable std::vector<std::size_t> appearanceCalls{};
    std::optional<bool> otherPredicateResult{true};
    mutable std::vector<std::int32_t> otherPredicateEvents{};

    [[nodiscard]] std::optional<bool> isEventAppearing(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState&) const override {
        appearanceCalls.push_back(eventIndex);
        if (eventIndex >= appearanceResults.size()) return std::nullopt;
        return appearanceResults[eventIndex];
    }

    [[nodiscard]] std::optional<bool> checkOtherEventPredicate(
        std::size_t eventIndex,
        const script::ScriptEventDescriptorState&,
        const script::ScriptEventCheckRequest&) const override {
        otherPredicateEvents.push_back(static_cast<std::int32_t>(eventIndex));
        return otherPredicateResult;
    }
};

script::ScriptEventDescriptorState eventDescriptor(
    std::int8_t type,
    std::int8_t selector) {
    script::ScriptEventDescriptorState descriptor{};
    descriptor.eventType = type;
    descriptor.selector = selector;
    return descriptor;
}

script::ScriptEventCheckRequest eventCheckRequest(
    std::int32_t type,
    std::int32_t selector,
    std::int32_t predicate,
    std::int32_t auxiliary = 0) {
    script::ScriptEventCheckRequest request{};
    request.eventType = type;
    request.descriptorSelector = selector;
    request.predicateValue = predicate;
    request.auxiliaryValue = auxiliary;
    request.hasWinner = false;
    return request;
}

bool testScriptEventQueueActivatesThenUsesFirstFreeNativeSlot() {
    script::ScriptEventQueueRuntime queue{};
    const auto active = queue.reserveScript(4);
    if (!expect(active.status == script::ScriptEventQueueStatus::activated
                    && active.eventIndex == std::optional<std::int32_t>{4},
                "ReserveScript activates directly when Script +0x108 is -1")) {
        return false;
    }
    const auto queuedA = queue.reserveScript(9);
    const auto queuedB = queue.reserveScript(12);
    const auto state = queue.copyState();
    return expect(queuedA.status == script::ScriptEventQueueStatus::queued
                      && queuedA.queueSlot == std::optional<std::size_t>{0}
                      && queuedB.status == script::ScriptEventQueueStatus::queued
                      && queuedB.queueSlot == std::optional<std::size_t>{1},
                  "active Script retains new events in the first free +0xC8 queue slots")
        && expect(state.activeEventIndex == 4
                      && state.pendingEventIndices[0] == 9
                      && state.pendingEventIndices[1] == 12
                      && state.pendingEventIndices[2] == -1,
                  "ordinary reservation never replaces the active event");
}

bool testScriptFuncEndPromotesQueueHeadAndShiftsFifoEntries() {
    script::ScriptEventQueueRuntime queue{};
    (void)queue.reserveScript(2);
    (void)queue.reserveScript(7);
    (void)queue.reserveScript(8);
    (void)queue.reserveScript(11);

    const auto endFirst = queue.finishActiveScript();
    auto state = queue.copyState();
    if (!expect(endFirst.status == script::ScriptEventQueueStatus::active_event_ended
                    && endFirst.eventIndex == std::optional<std::int32_t>{2}
                    && endFirst.endEventSceneRequested
                    && state.activeEventIndex == 7
                    && state.commandCursor == std::optional<std::int32_t>{0},
                "ScriptFuncEnd promotes queue slot zero through the idle activation path")) {
        return false;
    }
    if (!expect(state.pendingEventIndices[0] == 8
                    && state.pendingEventIndices[1] == 11
                    && state.pendingEventIndices[2] == -1
                    && state.pendingEventIndices.back() == -1,
                "promotion shifts all remaining queue entries left and clears slot fifteen")) {
        return false;
    }
    const auto endSecond = queue.finishActiveScript();
    state = queue.copyState();
    return expect(endSecond.eventIndex == std::optional<std::int32_t>{7}
                      && state.activeEventIndex == 8
                      && state.pendingEventIndices[0] == 11,
                  "successive ScriptFuncEnd calls preserve native FIFO order");
}

bool testScriptEventQueueFullUsesNativeDirectActivationFallback() {
    script::ScriptEventQueueSnapshot snapshot{};
    snapshot.activeEventIndex = 33;
    snapshot.commandCursor = 6;
    snapshot.operationState = 28;
    for (std::size_t slot = 0; slot < snapshot.pendingEventIndices.size(); ++slot) {
        snapshot.pendingEventIndices[slot] = static_cast<std::int32_t>(100 + slot);
    }
    script::ScriptEventQueueRuntime queue{};
    queue.restoreState(snapshot);

    const auto result = queue.reserveScript(999);
    const auto after = queue.copyState();
    return expect(result.status ==
                      script::ScriptEventQueueStatus::activated_queue_full_fallback
                      && result.queueFullFallbackUsed,
                  "full sixteen-slot queue reports the native direct-activation fallback")
        && expect(after.activeEventIndex == 999
                      && after.commandCursor == std::optional<std::int32_t>{0}
                      && after.operationState == -1
                      && after.skipTarget11C == -1,
                  "fallback replaces the active script and resets the native Script cursor/state")
        && expect(after.pendingEventIndices == snapshot.pendingEventIndices,
                  "fallback leaves every one of the sixteen pending indices untouched");
}

bool testScriptEventResetClearsOnlyConfirmedStackFields() {
    script::ScriptEventQueueSnapshot snapshot{};
    snapshot.activeEventIndex = 8;
    snapshot.pendingEventIndices[0] = 9;
    snapshot.commandCursor = 17;
    snapshot.operationState = 28;
    snapshot.deferredStartIndex = 6;
    script::ScriptEventQueueRuntime queue{};
    queue.restoreState(snapshot);
    queue.resetForMapLoad();

    const auto after = queue.copyState();
    return expect(after.activeEventIndex == -1
                      && after.pendingEventIndices ==
                         script::ScriptEventQueueSnapshot{}.pendingEventIndices
                      && after.operationState == -1
                      && after.deferredStartIndex == -1,
                  "ScriptStackClear clears active, sixteen pending entries, operation state and +0x118")
        && expect(after.commandCursor == std::optional<std::int32_t>{17},
                  "ScriptStackClear does not invent a write to the unlisted +0x10C cursor");
}

bool testEventCheckScansFromIndexZeroAndContinuesAfterTimerPredicateMiss() {
    script::ScriptEventRuntime runtime{};
    std::vector<script::ScriptEventDescriptorState> descriptors(3);
    descriptors[0] = eventDescriptor(5, 0);
    descriptors[0].intervalEnabled21 = 0;
    descriptors[0].timerTarget22 = -1;
    descriptors[0].timerFired24 = 0;
    descriptors[1] = eventDescriptor(4, 1);
    descriptors[1].signedWord19 = 17;
    descriptors[2] = eventDescriptor(5, 0);
    descriptors[2].intervalEnabled21 = 0;
    descriptors[2].timerTarget22 = 0;
    descriptors[2].timerFired24 = 0;

    RecordingScriptEventHost host;
    host.appearanceResults = {true, true, true};
    auto request = eventCheckRequest(5, 0, 0);
    request.timerFlags = static_cast<std::uint8_t>(0);
    request.timerValue = 0;

    const auto result = runtime.eventCheck(descriptors, request, host);
    const auto queue = runtime.queue().copyState();
    return expect(result.status == script::ScriptEventCheckStatus::reserved_active
                      && result.matchedEventIndex == std::optional<std::size_t>{2}
                      && result.timerDescriptorMutated,
                  "EventCheck continues after a failed type-five predicate and reserves the first passing record")
        && expect(host.appearanceCalls == std::vector<std::size_t>{0, 1, 2},
                  "GetTargetEvent search starts at descriptor zero and checks appearance in list order")
        && expect(descriptors[0].timerFired24 == std::optional<std::int8_t>{0}
                      && descriptors[2].timerFired24 == std::optional<std::int8_t>{1},
                  "only the passing one-shot descriptor is marked fired")
        && expect(queue.activeEventIndex == 2,
                  "the passing event becomes active immediately when the Script queue is idle");
}

bool testEventCheckOneShotMutationOccursBeforeWinnerSuppression() {
    script::ScriptEventRuntime runtime{};
    std::vector<script::ScriptEventDescriptorState> descriptors(1);
    descriptors[0] = eventDescriptor(5, 0);
    descriptors[0].intervalEnabled21 = 0;
    descriptors[0].timerTarget22 = 0;
    descriptors[0].timerFired24 = 0;
    RecordingScriptEventHost host;
    host.appearanceResults = {true};
    auto request = eventCheckRequest(5, 0, 0);
    request.hasWinner = true;
    request.timerFlags = static_cast<std::uint8_t>(0);
    request.timerValue = 0;

    const auto result = runtime.eventCheck(descriptors, request, host);
    return expect(result.status == script::ScriptEventCheckStatus::winner_present
                      && result.timerDescriptorMutated
                      && descriptors[0].timerFired24 == std::optional<std::int8_t>{1},
                  "CheckTimerEvent mutates one-shot +0x24 before EventCheck tests hasWinner")
        && expect(runtime.queue().state().activeEventIndex == -1,
                  "a winner suppresses reservation without undoing the descriptor's native one-shot mutation");
}

bool testTimerIntervalBranchesUseNativeDirectionAndTerminalChecks() {
    script::ScriptEventRuntime countUpRuntime{};
    std::vector<script::ScriptEventDescriptorState> upDescriptors(1);
    upDescriptors[0] = eventDescriptor(5, 0);
    upDescriptors[0].intervalEnabled21 = 1;
    upDescriptors[0].signedWord19 = 2;
    upDescriptors[0].timerTarget22 = 3;
    upDescriptors[0].timerFired24 = 0;
    RecordingScriptEventHost upHost;
    upHost.appearanceResults = {true};
    auto upRequest = eventCheckRequest(5, 0, 0);
    upRequest.timerFlags = static_cast<std::uint8_t>(script::kScriptTimerCountUpFlag);
    upRequest.timerValue = 90;
    const auto up = countUpRuntime.eventCheck(upDescriptors, upRequest, upHost);

    script::ScriptEventRuntime countDownRuntime{};
    std::vector<script::ScriptEventDescriptorState> downDescriptors(1);
    downDescriptors[0] = eventDescriptor(5, 0);
    downDescriptors[0].intervalEnabled21 = 1;
    downDescriptors[0].signedWord19 = 2;
    downDescriptors[0].timerTarget22 = 1;
    downDescriptors[0].timerFired24 = 0;
    RecordingScriptEventHost downHost;
    downHost.appearanceResults = {true};
    auto downRequest = eventCheckRequest(5, 0, 0);
    downRequest.timerFlags = static_cast<std::uint8_t>(0);
    downRequest.timerValue = 30;
    const auto down = countDownRuntime.eventCheck(
        downDescriptors, downRequest, downHost);

    script::ScriptEventRuntime terminalRuntime{};
    std::vector<script::ScriptEventDescriptorState> terminalDescriptors(1);
    terminalDescriptors[0] = eventDescriptor(5, 0);
    terminalDescriptors[0].intervalEnabled21 = 1;
    terminalDescriptors[0].signedWord19 = 15000;
    terminalDescriptors[0].timerTarget22 = 30000;
    terminalDescriptors[0].timerFired24 = 0;
    RecordingScriptEventHost terminalHost;
    terminalHost.appearanceResults = {true};
    auto terminalRequest = eventCheckRequest(5, 0, 0);
    terminalRequest.timerFlags = static_cast<std::uint8_t>(script::kScriptTimerCountUpFlag);
    terminalRequest.timerValue = 1261770;
    const auto terminal = terminalRuntime.eventCheck(
        terminalDescriptors, terminalRequest, terminalHost);

    return expect(up.status == script::ScriptEventCheckStatus::reserved_active
                      && upDescriptors[0].timerTarget22 == std::optional<std::int16_t>{5}
                      && upDescriptors[0].timerFired24 == std::optional<std::int8_t>{0},
                  "count-up interval increments the BE16 target while below the native terminal")
        && expect(down.status == script::ScriptEventCheckStatus::reserved_active
                      && downDescriptors[0].timerTarget22 == std::optional<std::int16_t>{-1}
                      && downDescriptors[0].timerFired24 == std::optional<std::int8_t>{1},
                  "count-down interval subtracts and marks +0x24 when the target becomes negative")
        && expect(terminal.status == script::ScriptEventCheckStatus::reserved_active
                      && terminalDescriptors[0].timerTarget22 ==
                         std::optional<std::int16_t>{script::script_event_detail::wrapSignedInt16(45000)}
                      && terminalDescriptors[0].timerFired24 ==
                         std::optional<std::int8_t>{1},
                  "count-up interval marks +0x24 after exceeding 0xA44B and stores signed BE16 wrap");
}

bool testExtraEventSelectorsZeroAndOneUseTheirDistinctNativeInputs() {
    script::ScriptEventRuntime itemRuntime{};
    std::vector<script::ScriptEventDescriptorState> itemDescriptors(1);
    itemDescriptors[0] = eventDescriptor(4, 0);
    itemDescriptors[0].signedByte19 = 5;
    RecordingScriptEventHost itemHost;
    itemHost.appearanceResults = {true};
    const auto itemRequest = eventCheckRequest(4, 0, 5);
    const auto item = itemRuntime.eventCheck(itemDescriptors, itemRequest, itemHost);

    script::ScriptEventRuntime turnRuntime{};
    std::vector<script::ScriptEventDescriptorState> turnDescriptors(1);
    turnDescriptors[0] = eventDescriptor(4, 1);
    turnDescriptors[0].signedWord19 = 8;
    RecordingScriptEventHost turnHost;
    turnHost.appearanceResults = {true};
    auto turnRequest = eventCheckRequest(4, 1, 0);
    turnRequest.turnCount = 8;
    const auto turn = turnRuntime.eventCheck(turnDescriptors, turnRequest, turnHost);

    script::ScriptEventRuntime sentinelRuntime{};
    std::vector<script::ScriptEventDescriptorState> sentinelDescriptors(1);
    sentinelDescriptors[0] = eventDescriptor(4, 1);
    sentinelDescriptors[0].signedWord19 =
        script::kScriptExtraEventAlwaysMatchTurn;
    RecordingScriptEventHost sentinelHost;
    sentinelHost.appearanceResults = {true};
    const auto sentinel = sentinelRuntime.eventCheck(
        sentinelDescriptors, eventCheckRequest(4, 1, 0), sentinelHost);

    return expect(item.status == script::ScriptEventCheckStatus::reserved_active,
                  "type-four selector zero compares signed descriptor byte +19 with predicateValue")
        && expect(turn.status == script::ScriptEventCheckStatus::reserved_active,
                  "type-four selector one compares signed BE16 +19 with Game +0xA7F8")
        && expect(sentinel.status == script::ScriptEventCheckStatus::reserved_active,
                  "type-four selector one accepts native sentinel 0x270F without a turn-count input");
}

bool testOtherEventPredicatesRemainInjectedAndUnknownIsNotFalse() {
    script::ScriptEventRuntime runtime{};
    std::vector<script::ScriptEventDescriptorState> descriptors(1);
    descriptors[0] = eventDescriptor(3, 0);
    RecordingScriptEventHost host;
    host.appearanceResults = {true};
    host.otherPredicateResult = true;
    const auto request = eventCheckRequest(3, 0, 12, 0);
    const auto matched = runtime.eventCheck(descriptors, request, host);
    if (!expect(matched.status == script::ScriptEventCheckStatus::reserved_active
                    && host.otherPredicateEvents == std::vector<std::int32_t>{0},
                "type-three CheckAreaEvent remains a typed injected predicate")) {
        return false;
    }

    script::ScriptEventRuntime unknownRuntime{};
    RecordingScriptEventHost unknownHost;
    unknownHost.appearanceResults = {true};
    unknownHost.otherPredicateResult = std::nullopt;
    const auto unknown = unknownRuntime.eventCheck(descriptors, request, unknownHost);
    return expect(unknown.status == script::ScriptEventCheckStatus::predicate_unavailable
                      && unknownRuntime.queue().state().activeEventIndex == -1,
                  "an unavailable type-two/three predicate is never treated as a successful match");
}

bool testEventCheckReportsUnknownTimerAndDescriptorInputsExplicitly() {
    script::ScriptEventRuntime unknownTimerRuntime{};
    std::vector<script::ScriptEventDescriptorState> timerDescriptors(1);
    timerDescriptors[0] = eventDescriptor(5, 0);
    timerDescriptors[0].intervalEnabled21 = 0;
    timerDescriptors[0].timerTarget22 = 0;
    timerDescriptors[0].timerFired24 = 0;
    RecordingScriptEventHost timerHost;
    timerHost.appearanceResults = {true};
    const auto missingTimer = unknownTimerRuntime.eventCheck(
        timerDescriptors, eventCheckRequest(5, 0, 0), timerHost);

    script::ScriptEventRuntime incompleteRuntime{};
    std::vector<script::ScriptEventDescriptorState> incompleteDescriptors(1);
    incompleteDescriptors[0] = eventDescriptor(5, 0);
    incompleteDescriptors[0].intervalEnabled21 = 0;
    incompleteDescriptors[0].timerFired24 = 0;
    RecordingScriptEventHost incompleteHost;
    incompleteHost.appearanceResults = {true};
    auto request = eventCheckRequest(5, 0, 0);
    request.timerFlags = static_cast<std::uint8_t>(0);
    request.timerValue = 0;
    const auto incomplete = incompleteRuntime.eventCheck(
        incompleteDescriptors, request, incompleteHost);

    return expect(missingTimer.status == script::ScriptEventCheckStatus::unknown_timer_state
                      && unknownTimerRuntime.queue().state().activeEventIndex == -1,
                  "missing Script timer flags/value leave the event queue untouched")
        && expect(incomplete.status ==
                      script::ScriptEventCheckStatus::incomplete_timer_descriptor
                      && incompleteRuntime.queue().state().activeEventIndex == -1,
                  "missing native descriptor target is not defaulted to zero");
}

bool testEventCheckWinnerUnknownAppearanceAndUnsupportedTypeRemainExplicit() {
    script::ScriptEventRuntime winnerRuntime{};
    std::vector<script::ScriptEventDescriptorState> descriptors(1);
    descriptors[0] = eventDescriptor(4, 0);
    descriptors[0].signedByte19 = 3;
    RecordingScriptEventHost winnerHost;
    winnerHost.appearanceResults = {true};
    auto winnerRequest = eventCheckRequest(4, 0, 3);
    winnerRequest.hasWinner.reset();
    const auto winnerUnknown =
        winnerRuntime.eventCheck(descriptors, winnerRequest, winnerHost);

    script::ScriptEventRuntime appearanceRuntime{};
    RecordingScriptEventHost appearanceHost;
    appearanceHost.appearanceResults = {std::nullopt};
    const auto appearanceUnknown = appearanceRuntime.eventCheck(
        descriptors, winnerRequest, appearanceHost);

    script::ScriptEventRuntime unsupportedRuntime{};
    const auto unsupported = unsupportedRuntime.eventCheck(
        descriptors, eventCheckRequest(1, 0, 0), appearanceHost);

    script::ScriptEventRuntime noMatchRuntime{};
    RecordingScriptEventHost noMatchHost;
    noMatchHost.appearanceResults = {true};
    const auto noMatch = noMatchRuntime.eventCheck(
        descriptors, eventCheckRequest(4, 0, 7), noMatchHost);

    return expect(winnerUnknown.status ==
                      script::ScriptEventCheckStatus::unknown_winner_state
                      && winnerRuntime.queue().state().activeEventIndex == -1,
                  "hasWinner remains a required Game host input after a passing predicate")
        && expect(appearanceUnknown.status ==
                      script::ScriptEventCheckStatus::unknown_appearance_result,
                  "an unknown IsEventAppear result is not treated as false or true")
        && expect(unsupported.status ==
                      script::ScriptEventCheckStatus::unsupported_event_type,
                  "EventCheck event types outside the confirmed 2..5 dispatch are not guessed")
        && expect(noMatch.status == script::ScriptEventCheckStatus::not_found,
                  "a completed search with no passing candidate reports no match");
}


} // namespace

int main() {
    const bool passed =
        testTimerOffSkipsMutationAndTypeFiveEventCheck()
        && testCountUpIncrementsAndRequestsTypeFiveEventCheck()
        && testCountUpClampsOnlyWhenIncrementExceedsNativeMaximum()
        && testNativeMaximumIsTheSameLiteralForArmV6AndArmV7()
        && testCountDownDecrementsAndClampsAtZero()
        && testOnlyTheTwoLowTimerFlagBitsControlThePass()
        && testNativeSigned32ArithmeticWrapIsPreserved()
        && testScriptEventQueueActivatesThenUsesFirstFreeNativeSlot()
        && testScriptFuncEndPromotesQueueHeadAndShiftsFifoEntries()
        && testScriptEventQueueFullUsesNativeDirectActivationFallback()
        && testScriptEventResetClearsOnlyConfirmedStackFields()
        && testEventCheckScansFromIndexZeroAndContinuesAfterTimerPredicateMiss()
        && testEventCheckOneShotMutationOccursBeforeWinnerSuppression()
        && testTimerIntervalBranchesUseNativeDirectionAndTerminalChecks()
        && testExtraEventSelectorsZeroAndOneUseTheirDistinctNativeInputs()
        && testOtherEventPredicatesRemainInjectedAndUnknownIsNotFalse()
        && testEventCheckReportsUnknownTimerAndDescriptorInputsExplicitly()
        && testEventCheckWinnerUnknownAppearanceAndUnsupportedTypeRemainExplicit();

    if (!passed) return 1;
    std::cout << "[PASS] 18 GameScriptTimerPass and ScriptEventRuntime test groups\n";
}
