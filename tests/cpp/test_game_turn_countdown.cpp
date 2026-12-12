#include "../../core/game/turn_end_func_runtime.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testFreshLocalTurnEndOccursOnThe407thPass() {
    game::GameTurnCountdownRuntime runtime;
    runtime.seedFromGameStart(false);
    if (!expect(runtime.value() == 0, "GameStart(false) seeds +0xA744 with zero")) {
        return false;
    }

    for (std::int32_t pass = 1; pass < 407; ++pass) {
        const auto result = runtime.advancePass(0, false);
        if (!expect(result.status == game::TurnEndCountdownPassStatus::advanced
                        && !result.logicalTurnEndRequested,
                    "fresh local countdown does not end a turn before pass 407")) {
            return false;
        }
        if (pass == 7 &&
            !expect(result.negativeBootstrapRolloverApplied
                        && result.counterAfterDecrement == -7
                        && result.counterAfterPass == 400
                        && runtime.value() == 400,
                    "the seventh negative pass rolls over to 400 at the method tail")) {
            return false;
        }
    }

    if (!expect(runtime.value() == 1,
                "pass 406 leaves exactly one countdown pass")) {
        return false;
    }
    const auto turn = runtime.advancePass(0, false);
    return expect(turn.logicalTurnEndRequested
                      && turn.counterAfterDecrement == 0
                      && turn.counterAfterPass == 0
                      && !turn.networkTurnEndSendRequested,
                  "the 407th local pass requests one logical turnEnd at exact zero");
}

bool testSubsequentLocalTurnEndsRemain407PassesApart() {
    game::GameTurnCountdownRuntime runtime;
    runtime.seedFromGameStart(false);

    for (std::int32_t pass = 0; pass < 407; ++pass) {
        const auto result = runtime.advancePass(0, false);
        if (pass == 406 &&
            !expect(result.logicalTurnEndRequested,
                    "first logical turn-end is reached at pass 407")) {
            return false;
        }
    }

    for (std::int32_t pass = 1; pass < 407; ++pass) {
        const auto result = runtime.advancePass(0, false);
        if (!expect(!result.logicalTurnEndRequested,
                    "subsequent logical turn-end waits for the full native interval")) {
            return false;
        }
    }
    const auto nextTurn = runtime.advancePass(0, false);
    return expect(nextTurn.logicalTurnEndRequested
                      && nextTurn.counterAfterDecrement == 0,
                  "the next logical turn-end is exactly 407 passes later");
}

bool testNetworkClientReturnsBeforeCountdownMutation() {
    game::GameTurnCountdownRuntime runtime;
    runtime.restoreSuspendValue(1);
    const auto result = runtime.advancePass(
        game::kGameNetworkModeSelector, false);

    return expect(result.status ==
                      game::TurnEndCountdownPassStatus::skipped_network_client,
                  "network client returns at the native isServer guard")
        && expect(result.counterBefore == 1
                      && result.counterAfterDecrement == 1
                      && result.counterAfterPass == 1
                      && runtime.value() == 1,
                  "network client does not decrement or roll over +0xA744")
        && expect(!result.logicalTurnEndRequested
                      && !result.networkTurnEndSendRequested,
                  "network client requests neither turnEnd nor sendTurnEnd");
}

bool testNetworkServerRequestsSendOnlyAtTheZeroBoundary() {
    game::GameTurnCountdownRuntime runtime;
    runtime.restoreSuspendValue(1);

    const auto first = runtime.advancePass(
        game::kGameNetworkModeSelector, true);
    if (!expect(first.logicalTurnEndRequested
                    && first.networkTurnEndSendRequested
                    && first.counterAfterDecrement == 0
                    && first.counterAfterPass == 0,
                "network server requests turnEnd at zero and sendTurnEnd at the tail")) {
        return false;
    }

    const auto following = runtime.advancePass(
        game::kGameNetworkModeSelector, true);
    return expect(!following.logicalTurnEndRequested
                      && !following.networkTurnEndSendRequested
                      && following.counterAfterDecrement == -1
                      && following.counterAfterPass == -1,
                  "server message request is not repeated on nonzero countdown passes");
}

bool testGameStartFalseResetsTruePreservesAndSuspendRestoresRawValue() {
    game::GameTurnCountdownRuntime runtime;
    runtime.restoreSuspendValue(77);
    runtime.seedFromGameStart(true);
    if (!expect(runtime.value() == 77,
                "GameStart(true) skips the A744 reset and leaves the existing word untouched")) {
        return false;
    }

    runtime.seedFromGameStart(false);
    if (!expect(runtime.value() == 0,
                "GameStart(false) resets A744 to zero after successful LoadMapData")) {
        return false;
    }

    runtime.restoreSuspendValue(123);
    if (!expect(runtime.value() == 123,
                "suspend restore writes the saved raw A744 word independently")) {
        return false;
    }

    for (std::int32_t pass = 0; pass < 122; ++pass) {
        const auto result = runtime.advancePass(0, false);
        if (!expect(!result.logicalTurnEndRequested,
                    "restored counter does not trigger before its exact zero pass")) {
            return false;
        }
    }
    const auto restoredTurn = runtime.advancePass(0, false);
    return expect(restoredTurn.logicalTurnEndRequested
                      && restoredTurn.counterAfterDecrement == 0,
                  "restored raw value 123 requests turnEnd on its 123rd pass");
}

bool testRolloverThresholdAndNativeSignedWrapAreExact() {
    game::GameTurnCountdownRuntime runtime;
    runtime.restoreSuspendValue(-6);
    const auto threshold = runtime.advancePass(0, false);
    if (!expect(threshold.counterAfterDecrement == -7
                    && threshold.negativeBootstrapRolloverApplied
                    && threshold.counterAfterPass == 400,
                "post-decrement value equal to -7 rolls over to 400")) {
        return false;
    }

    runtime.restoreSuspendValue(-8);
    const auto below = runtime.advancePass(0, false);
    if (!expect(below.counterAfterDecrement == -9
                    && below.negativeBootstrapRolloverApplied
                    && below.counterAfterPass == 400,
                "values already below -7 also roll over to 400")) {
        return false;
    }

    runtime.restoreSuspendValue(std::numeric_limits<std::int32_t>::min());
    const auto wrapped = runtime.advancePass(0, false);
    return expect(wrapped.counterAfterDecrement ==
                      std::numeric_limits<std::int32_t>::max()
                      && wrapped.counterAfterPass ==
                      std::numeric_limits<std::int32_t>::max()
                      && !wrapped.negativeBootstrapRolloverApplied,
                  "native 32-bit decrement wraps INT32_MIN to INT32_MAX without C++ UB");
}

struct RecordingTurnEndFuncHost final : game::TurnEndFuncHost {
    std::vector<std::string> calls;
    game::MapRouteRuntime* timerMutationTarget{nullptr};
    [[nodiscard]] bool executeLogicalTurnEnd() override {
        calls.push_back("turn-end");
        if (timerMutationTarget != nullptr) {
            (void)timerMutationTarget->stateDataRuntime()
                .setProcessPassEffectCounter(0, 0, 5);
            (void)timerMutationTarget->setBaseShieldDuration30(0, 3);
        }
        return true;
    }
    void writeScriptTimerValue(std::int32_t value) override {
        calls.push_back("script-value-" + std::to_string(value));
    }
    void eventCheckTimerTypeFive() override { calls.push_back("event-check-5"); }
    void sendTurnEnd() override { calls.push_back("send-turn-end"); }
};

bool callsAre(const RecordingTurnEndFuncHost& host,
              std::initializer_list<const char*> expected) {
    if (host.calls.size() != expected.size()) return false;
    std::size_t index = 0;
    for (const char* item : expected) {
        if (host.calls[index++] != item) return false;
    }
    return true;
}

game::NativeArmyDataSnapshot emptyArmyDataSnapshot() {
    game::NativeArmyDataSnapshot snapshot{};
    const auto emptyRow = game::ArmyRouteState{}.rawWords();
    for (auto& row : snapshot) row = emptyRow;
    return snapshot;
}

bool testCountdownBeginAndFinishExposeNativeTailOrder() {
    game::GameTurnCountdownRuntime runtime;
    runtime.restoreSuspendValue(-6);
    auto pass = runtime.beginPass(0, false);
    if (!expect(pass.status == game::TurnEndCountdownPassStatus::advanced
                    && pass.counterAfterDecrement == -7
                    && pass.counterAfterPass == -7
                    && !pass.negativeBootstrapRolloverApplied
                    && runtime.value() == -7,
                "beginPass exposes the decremented raw word before the native tail")) {
        return false;
    }
    runtime.finishPass(pass);
    return expect(pass.negativeBootstrapRolloverApplied
                      && pass.counterAfterPass == 400
                      && runtime.value() == 400,
                  "finishPass applies the -7 to 400 rollover only at the tail");
}

bool testTurnEndFuncCoordinatorPreservesTurnTimerScriptOrder() {
    game::MapState map{};
    map.bases[0].baseTypeIndex = 5;
    map.bases[0].ownerStateIndex = 0;
    game::MapRouteRuntime mapRuntime(
        std::move(map), game::kNativeArmyDataRecordCount);
    auto armySnapshot = emptyArmyDataSnapshot();
    armySnapshot[0] = game::ArmyRouteState::RawWords{{
        2, -1, 17, 0, 0, 1, 0, 20, 100, 8, -1, -1, 0, 2
    }};
    if (!expect(mapRuntime.restoreNativeArmyDataSnapshot(armySnapshot)
                    && mapRuntime.stateDataRuntime().setProcessPassEffectCounter(0, 0, 1)
                    && mapRuntime.stateDataRuntime().setProcessPassEffectCounter(1, 4, 3)
                    && mapRuntime.stateDataRuntime().setProcessPassEffectCounter(2, 0, 1)
                    && mapRuntime.setBaseShieldDuration30(0, 1)
                    && mapRuntime.setBaseShieldDuration30(17, 1),
                "TurnEndFunc coordinator timer/army fixture initializes")) {
        return false;
    }

    game::GameTurnCountdownRuntime countdown;
    countdown.restoreSuspendValue(1);
    RecordingTurnEndFuncHost host;
    host.timerMutationTarget = &mapRuntime;
    const game::TurnEndFuncScriptRawFields script{
        static_cast<std::uint8_t>(0x03), 9
    };
    const auto result = game::runTurnEndFuncPass(
        mapRuntime, countdown, 0, false, script, host);

    const auto refreshedArmy = mapRuntime.armyRecordRawWords(0);
    return expect(result.status == game::TurnEndFuncPassStatus::success
                      && result.countdown.logicalTurnEndRequested
                      && result.logicalTurnEndExecuted
                      && !result.processTimers.speedUpExpired[0]
                      && result.processTimers.speedUpExpired[2]
                      && result.speedUpArmyRefreshResults[2].status ==
                         game::SpeedUpExpiryArmyRefreshStatus::success
                      && result.speedUpArmyRefreshResults[2].candidateCount == 1
                      && result.speedUpArmyRefreshResults[2].appliedCount == 1
                      && result.expiredShieldCount == 1
                      && result.expiredShieldBaseIndices[0] == 17
                      && result.scriptTimer.eventCheckRequested
                      && result.scriptTimerValueAfter == std::optional<std::int32_t>{10}
                      && countdown.value() == 0,
                  "zero countdown, post-turnEnd timers, native Army refresh, Script timer and local tail complete")
        && expect(callsAre(host, {"turn-end", "script-value-10", "event-check-5"}),
                  "native Army SetArmySpeed runs internally before Script EventCheck")
        && expect(refreshedArmy.has_value()
                      && (*refreshedArmy)[8] > armySnapshot[0][8]
                      && (*refreshedArmy)[7] > 0,
                  "the expired state's matching moving ARMY_DATA row receives SetArmySpeed(false)")
        && expect(mapRuntime.stateDataRuntime().processPassEffectCounter(0, 0) ==
                       std::optional<std::int32_t>{4}
                      && mapRuntime.stateDataRuntime().processPassEffectCounter(1, 4) ==
                         std::optional<std::int32_t>{2}
                      && mapRuntime.stateDataRuntime().processPassEffectCounter(2, 0) ==
                         std::optional<std::int32_t>{0}
                      && mapRuntime.baseRuntime().shieldDuration30(0) ==
                         std::optional<std::int32_t>{2}
                      && mapRuntime.baseRuntime().shieldDuration30(17) ==
                         std::optional<std::int32_t>{0},
                  "per-pass timers consume the post-turnEnd StateData and Shield snapshot");
}

bool testTurnEndFuncNetworkClientReturnsBeforeAnyRequiredInputs() {
    game::MapRouteRuntime mapRuntime(game::MapState{}, 0);
    game::GameTurnCountdownRuntime countdown;
    countdown.restoreSuspendValue(1);
    RecordingTurnEndFuncHost host;
    const game::TurnEndFuncScriptRawFields missing{};

    const auto result = game::runTurnEndFuncPass(
        mapRuntime, countdown, game::kGameNetworkModeSelector, false, missing, host);
    return expect(result.status == game::TurnEndFuncPassStatus::skipped_network_client
                      && countdown.value() == 1
                      && host.calls.empty(),
                  "network client returns before script/timer preflight, callbacks or countdown mutation");
}

bool testTurnEndFuncNetworkServerSendsOnlyAfterTailAndSortedRefresh() {
    game::MapRouteRuntime mapRuntime(
        game::MapState{}, game::kNativeArmyDataRecordCount);
    if (!mapRuntime.restoreNativeArmyDataSnapshot(emptyArmyDataSnapshot())) return false;
    game::GameTurnCountdownRuntime countdown;
    countdown.restoreSuspendValue(1);
    RecordingTurnEndFuncHost host;
    const game::TurnEndFuncScriptRawFields script{
        static_cast<std::uint8_t>(0x01), 1
    };

    const auto result = game::runTurnEndFuncPass(
        mapRuntime, countdown, game::kGameNetworkModeSelector, true, script, host);
    return expect(result.status == game::TurnEndFuncPassStatus::success
                      && result.countdown.networkTurnEndSendRequested
                      && result.networkTurnEndSent
                      && mapRuntime.sortedBaseDataInitialized(),
                  "network server zero pass refreshes SortedBaseData and requests send")
        && expect(callsAre(host, {"turn-end", "script-value-0", "event-check-5", "send-turn-end"}),
                  "network send occurs after logical turn-end, timer poll and tail refresh");
}

bool testTurnEndFuncRejectsPotentialSpeedUpRefreshBeforeCountdownWithoutCompleteArmyImage() {
    game::MapRouteRuntime mapRuntime(game::MapState{}, 0);
    if (!mapRuntime.stateDataRuntime().setProcessPassEffectCounter(0, 0, 1)) return false;
    game::GameTurnCountdownRuntime countdown;
    countdown.restoreSuspendValue(1);
    RecordingTurnEndFuncHost host;
    const game::TurnEndFuncScriptRawFields script{
        static_cast<std::uint8_t>(0), std::nullopt
    };

    const auto result = game::runTurnEndFuncPass(
        mapRuntime, countdown, 0, false, script, host);
    return expect(result.status == game::TurnEndFuncPassStatus::army_speed_refresh_failed,
                  "potential Speed-up expiry rejects the incomplete ARMY_DATA image")
        && expect(countdown.value() == 1
                      && mapRuntime.stateDataRuntime().processPassEffectCounter(0, 0) ==
                         std::optional<std::int32_t>{1}
                      && host.calls.empty(),
                  "incomplete army input fails before countdown, timer commit or host callbacks");
}

bool testTurnEndFuncScriptPreflightDoesNotPartiallyMutateRuntime() {
    game::MapRouteRuntime mapRuntime(game::MapState{}, 0);
    if (!mapRuntime.stateDataRuntime().setProcessPassEffectCounter(0, 0, 5)) return false;
    game::GameTurnCountdownRuntime countdown;
    countdown.restoreSuspendValue(1);
    RecordingTurnEndFuncHost host;
    const game::TurnEndFuncScriptRawFields missingFlags{};

    const auto result = game::runTurnEndFuncPass(
        mapRuntime, countdown, 0, false, missingFlags, host);
    return expect(result.status ==
                      game::TurnEndFuncPassStatus::unknown_script_timer_flags
                  && countdown.value() == 1
                  && mapRuntime.stateDataRuntime().processPassEffectCounter(0, 0) ==
                     std::optional<std::int32_t>{5}
                  && host.calls.empty(),
                  "unknown Script fields reject the pass before countdown or map timer writes");
}

} // namespace

int main() {
    const bool passed =
        testFreshLocalTurnEndOccursOnThe407thPass()
        && testSubsequentLocalTurnEndsRemain407PassesApart()
        && testNetworkClientReturnsBeforeCountdownMutation()
        && testNetworkServerRequestsSendOnlyAtTheZeroBoundary()
        && testGameStartFalseResetsTruePreservesAndSuspendRestoresRawValue()
        && testRolloverThresholdAndNativeSignedWrapAreExact()
        && testCountdownBeginAndFinishExposeNativeTailOrder()
        && testTurnEndFuncCoordinatorPreservesTurnTimerScriptOrder()
        && testTurnEndFuncNetworkClientReturnsBeforeAnyRequiredInputs()
        && testTurnEndFuncNetworkServerSendsOnlyAfterTailAndSortedRefresh()
        && testTurnEndFuncScriptPreflightDoesNotPartiallyMutateRuntime()
        && testTurnEndFuncRejectsPotentialSpeedUpRefreshBeforeCountdownWithoutCompleteArmyImage();

    if (!passed) return 1;
    std::cout << "[PASS] 12 GameTurnCountdownRuntime and TurnEndFuncRuntime test groups\n";
}
