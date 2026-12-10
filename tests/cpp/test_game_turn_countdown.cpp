#include "../../core/game/game_turn_countdown.hpp"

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
    runtime.seedFromGameStart(true);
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
    runtime.seedFromGameStart(true);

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

bool testGameStartSeedAndSuspendRestoreUseRawNativeValues() {
    game::GameTurnCountdownRuntime runtime;
    runtime.seedFromGameStart(true);
    if (!expect(runtime.value() == 1,
                "GameStart(true) temporarily seeds the countdown with one")) {
        return false;
    }

    runtime.restoreSuspendValue(123);
    if (!expect(runtime.value() == 123,
                "suspend restore replaces the temporary GameStart seed")) {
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

} // namespace

int main() {
    const bool passed =
        testFreshLocalTurnEndOccursOnThe407thPass()
        && testSubsequentLocalTurnEndsRemain407PassesApart()
        && testNetworkClientReturnsBeforeCountdownMutation()
        && testNetworkServerRequestsSendOnlyAtTheZeroBoundary()
        && testGameStartSeedAndSuspendRestoreUseRawNativeValues()
        && testRolloverThresholdAndNativeSignedWrapAreExact();

    if (!passed) return 1;
    std::cout << "[PASS] 6 GameTurnCountdownRuntime test groups\n";
}
