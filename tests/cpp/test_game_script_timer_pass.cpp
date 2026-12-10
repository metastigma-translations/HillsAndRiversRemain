#include "../../core/game/game_script_timer_pass.hpp"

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

bool testTimerOffSkipsMutationAndTypeFiveEventCheck() {
    const auto result = game::advanceGameScriptTimerPass(0x00u, 42, 100);
    return expect(result.status == game::GameScriptTimerPassStatus::timer_off,
                  "timer-off flag returns before timer work")
        && expect(result.timerBefore == 42 && result.timerAfter == 42,
                  "timer-off path preserves Game +0x14")
        && expect(!result.eventCheckRequested,
                  "timer-off path skips EventCheck(5,0,0,0)");
}

bool testCountUpIncrementsAndRequestsTypeFiveEventCheck() {
    const auto result = game::advanceGameScriptTimerPass(0x03u, 20, 100);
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
    const auto atMaximum = game::advanceGameScriptTimerPass(0x03u, 100, 100);
    const auto belowMaximum = game::advanceGameScriptTimerPass(0x03u, 99, 100);
    return expect(atMaximum.timerAfter == 100
                      && atMaximum.clampedToMaximum,
                  "increment beyond getTimerMax clamps back to the supplied maximum")
        && expect(belowMaximum.timerAfter == 100
                      && !belowMaximum.clampedToMaximum,
                  "increment exactly to getTimerMax does not take the clamp branch");
}

bool testCountDownDecrementsAndClampsAtZero() {
    const auto positive = game::advanceGameScriptTimerPass(0x01u, 2, 100);
    const auto one = game::advanceGameScriptTimerPass(0x01u, 1, 100);
    const auto zero = game::advanceGameScriptTimerPass(0x01u, 0, 100);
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
    const auto result = game::advanceGameScriptTimerPass(0xF3u, 7, 20);
    const auto countUpOnlyButOff =
        game::advanceGameScriptTimerPass(0xF2u, 7, 20);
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
        0x03u, std::numeric_limits<std::int32_t>::max(),
        std::numeric_limits<std::int32_t>::max());
    const auto down = game::advanceGameScriptTimerPass(
        0x01u, std::numeric_limits<std::int32_t>::min(), 0);
    return expect(up.timerAfter == std::numeric_limits<std::int32_t>::min()
                      && !up.clampedToMaximum,
                  "count-up increment wraps at 32 bits before the signed max comparison")
        && expect(down.timerAfter == std::numeric_limits<std::int32_t>::max()
                      && !down.clampedToZero,
                  "count-down decrement wraps at 32 bits before the signed zero comparison");
}

} // namespace

int main() {
    const bool passed =
        testTimerOffSkipsMutationAndTypeFiveEventCheck()
        && testCountUpIncrementsAndRequestsTypeFiveEventCheck()
        && testCountUpClampsOnlyWhenIncrementExceedsNativeMaximum()
        && testCountDownDecrementsAndClampsAtZero()
        && testOnlyTheTwoLowTimerFlagBitsControlThePass()
        && testNativeSigned32ArithmeticWrapIsPreserved();

    if (!passed) return 1;
    std::cout << "[PASS] 6 GameScriptTimerPass test groups\n";
}
