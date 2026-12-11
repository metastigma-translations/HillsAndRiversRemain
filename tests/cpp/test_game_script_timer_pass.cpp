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

} // namespace

int main() {
    const bool passed =
        testTimerOffSkipsMutationAndTypeFiveEventCheck()
        && testCountUpIncrementsAndRequestsTypeFiveEventCheck()
        && testCountUpClampsOnlyWhenIncrementExceedsNativeMaximum()
        && testNativeMaximumIsTheSameLiteralForArmV6AndArmV7()
        && testCountDownDecrementsAndClampsAtZero()
        && testOnlyTheTwoLowTimerFlagBitsControlThePass()
        && testNativeSigned32ArithmeticWrapIsPreserved();

    if (!passed) return 1;
    std::cout << "[PASS] 7 GameScriptTimerPass test groups\n";
}
