#pragma once

// Caller-driven projection of the native Game +0xA744 TurnEndFunc countdown.
// This models only the countdown/server gates; turnEnd(), per-state effects,
// and sendTurnEnd() remain explicit caller operations.

#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

inline constexpr std::int32_t kGameNetworkModeSelector = 5;
inline constexpr std::int32_t kTurnEndCountdownRolloverThreshold = -7;
inline constexpr std::int32_t kTurnEndCountdownRolloverValue = 400;

enum class TurnEndCountdownPassStatus {
    advanced,
    skipped_network_client
};

struct TurnEndCountdownPassResult {
    TurnEndCountdownPassStatus status{
        TurnEndCountdownPassStatus::skipped_network_client};
    std::int32_t counterBefore{0};
    std::int32_t counterAfterDecrement{0};
    std::int32_t counterAfterPass{0};
    bool logicalTurnEndRequested{false};
    bool networkTurnEndSendRequested{false};
    bool negativeBootstrapRolloverApplied{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TurnEndCountdownPassStatus::advanced;
    }
};

namespace turn_end_countdown_detail {

// ARM SUB writes the low 32 bits. Preserve that signed bit pattern without
// invoking C++ signed-overflow undefined behavior.
[[nodiscard]] inline std::int32_t subtractOneNativeInt32(
    std::int32_t value) noexcept {
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) - std::uint32_t{1};
    std::int32_t result = 0;
    static_assert(sizeof(result) == sizeof(resultBits),
                  "native 32-bit arithmetic requires 32-bit int storage");
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

} // namespace turn_end_countdown_detail

// Narrow Game +0xA744 state owner. After LoadMapData succeeds, GameStart(false)
// resets this field to zero; GameStart(true) skips the reset and leaves it untouched.
// The displayed turn counter at Game +0xA7F8 is deliberately not included.
class GameTurnCountdownRuntime {
public:
    GameTurnCountdownRuntime() = default;

    // Mirrors GameStart(bool)'s A744 side effect after LoadMapData succeeds.
    // false executes the reset block and writes zero; true skips that block
    // and performs no A744 write, preserving the current projected word.
    void seedFromGameStart(bool startValue) noexcept {
        if (!startValue) countdownValue_ = 0;
    }

    // suspendLoad later restores saved vector entry 28 as a separate write.
    // The caller supplies that decoded raw word; GameStart(true) did not seed 1.
    void restoreSuspendValue(std::int32_t rawValue) noexcept {
        countdownValue_ = rawValue;
    }

    [[nodiscard]] std::int32_t value() const noexcept {
        return countdownValue_;
    }

    // Begin one TurnEndFunc invocation. This deliberately stops after the
    // native decrement: the caller must run turnEnd() on exact zero, then the
    // process-pass timer work, before applying the -7 -> 400 tail rollover.
    [[nodiscard]] TurnEndCountdownPassResult beginPass(
        std::int32_t gameModeSelector,
        bool networkIsServer) noexcept {
        TurnEndCountdownPassResult result{};
        result.counterBefore = countdownValue_;
        result.counterAfterDecrement = countdownValue_;
        result.counterAfterPass = countdownValue_;

        if (gameModeSelector == kGameNetworkModeSelector &&
            !networkIsServer) {
            result.status =
                TurnEndCountdownPassStatus::skipped_network_client;
            return result;
        }

        const std::int32_t decremented =
            turn_end_countdown_detail::subtractOneNativeInt32(countdownValue_);
        countdownValue_ = decremented;

        result.status = TurnEndCountdownPassStatus::advanced;
        result.counterAfterDecrement = decremented;
        result.counterAfterPass = decremented;
        result.logicalTurnEndRequested = decremented == 0;
        result.networkTurnEndSendRequested =
            gameModeSelector == kGameNetworkModeSelector && decremented == 0;
        return result;
    }

    // Native TurnEndFunc applies the negative bootstrap rollover at its tail,
    // after logical turn-end and all per-pass timer work has completed.
    void finishPass(TurnEndCountdownPassResult& result) noexcept {
        if (result.status != TurnEndCountdownPassStatus::advanced) return;
        if (!result.negativeBootstrapRolloverApplied &&
            result.counterAfterDecrement <= kTurnEndCountdownRolloverThreshold) {
            countdownValue_ = kTurnEndCountdownRolloverValue;
            result.negativeBootstrapRolloverApplied = true;
        }
        result.counterAfterPass = countdownValue_;
    }

    // Convenience form for isolated arithmetic tests/callers that do not need
    // to interleave logical turn-end and per-pass operations.
    [[nodiscard]] TurnEndCountdownPassResult advancePass(
        std::int32_t gameModeSelector,
        bool networkIsServer) noexcept {
        TurnEndCountdownPassResult result =
            beginPass(gameModeSelector, networkIsServer);
        finishPass(result);
        return result;
    }

private:
    std::int32_t countdownValue_{0};
};

} // namespace hills_and_rivers::game
