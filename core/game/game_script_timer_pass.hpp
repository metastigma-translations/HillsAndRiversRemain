#pragma once

// Caller-driven projection of the Script timer sub-operation at the tail of
// TurnEndFunc(). EventCheck remains an explicit caller callback.

#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

inline constexpr std::uint8_t kScriptTimerOnFlag = 0x01u;
inline constexpr std::uint8_t kScriptTimerCountUpFlag = 0x02u;
// Script::getTimerMax() returns this unconditional literal in both native slices.
inline constexpr std::int32_t kNativeScriptTimerMaximum = 0x001340CA;

enum class GameScriptTimerPassStatus {
    updated,
    timer_off
};

struct GameScriptTimerPassResult {
    GameScriptTimerPassStatus status{
        GameScriptTimerPassStatus::timer_off};
    std::int32_t timerBefore{0};
    std::int32_t timerAfter{0};
    bool countUp{false};
    bool clampedToMaximum{false};
    bool clampedToZero{false};
    // When true, the caller executes EventCheck(5,0,0,0) after committing
    // timerAfter. Timer-off passes do not request the type-5 event check.
    bool eventCheckRequested{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GameScriptTimerPassStatus::updated;
    }
};

namespace game_script_timer_detail {

[[nodiscard]] inline std::int32_t addOneNativeInt32(
    std::int32_t value) noexcept {
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) + std::uint32_t{1};
    std::int32_t result = 0;
    static_assert(sizeof(result) == sizeof(resultBits),
                  "native 32-bit arithmetic requires 32-bit int storage");
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t subtractOneNativeInt32(
    std::int32_t value) noexcept {
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) - std::uint32_t{1};
    std::int32_t result = 0;
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

} // namespace game_script_timer_detail

// timerFlags is Script +0x0C (aliased to Game +0x10); timerValue is
// Script +0x10 (aliased to Game +0x14). The maximum is the native
// Script::getTimerMax() constant shared by ARMv6 and ARMv7.
[[nodiscard]] inline GameScriptTimerPassResult advanceGameScriptTimerPass(
    std::uint8_t timerFlags,
    std::int32_t timerValue) noexcept
{
    GameScriptTimerPassResult result{};
    result.timerBefore = timerValue;
    result.timerAfter = timerValue;

    if ((timerFlags & kScriptTimerOnFlag) == 0) {
        result.status = GameScriptTimerPassStatus::timer_off;
        return result;
    }

    result.status = GameScriptTimerPassStatus::updated;
    result.countUp = (timerFlags & kScriptTimerCountUpFlag) != 0;

    if (result.countUp) {
        const std::int32_t incremented =
            game_script_timer_detail::addOneNativeInt32(timerValue);
        if (incremented > kNativeScriptTimerMaximum) {
            result.timerAfter = kNativeScriptTimerMaximum;
            result.clampedToMaximum = true;
        } else {
            result.timerAfter = incremented;
        }
    } else {
        const std::int32_t decremented =
            game_script_timer_detail::subtractOneNativeInt32(timerValue);
        if (decremented < 0) {
            result.timerAfter = 0;
            result.clampedToZero = true;
        } else {
            result.timerAfter = decremented;
        }
    }

    result.eventCheckRequested = true;
    return result;
}

} // namespace hills_and_rivers::game
