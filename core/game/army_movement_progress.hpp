#pragma once

#include <cstdint>

namespace hills_and_rivers::game {

enum class ArmyProgressUpdateStatus {
    updated,
    held,
    inactive
};

struct ArmyProgressUpdateResult {
    ArmyProgressUpdateStatus status{ArmyProgressUpdateStatus::inactive};
    std::int32_t previousValue{-1};
    std::int32_t currentValue{-1};

    [[nodiscard]] bool changed() const noexcept {
        return status == ArmyProgressUpdateStatus::updated &&
            previousValue != currentValue;
    }
};

// Value projection of ARMY_DATA +0x1C only. It deliberately contains no
// animation/playback state and does not calculate route geometry or speed.
class ArmyMovementProgress {
public:
    constexpr ArmyMovementProgress() noexcept = default;

    explicit constexpr ArmyMovementProgress(std::int32_t rawValue) noexcept
        : rawValue_(rawValue) {}

    [[nodiscard]] constexpr std::int32_t rawValue() const noexcept {
        return rawValue_;
    }

    [[nodiscard]] constexpr bool active() const noexcept {
        return rawValue_ >= 0;
    }

    // SetArmySpeed(index, true) starts a new route and resets +0x1C to zero.
    constexpr void startNewRoute() noexcept {
        rawValue_ = 0;
    }

    // Suspend/raw import path: preserve the complete signed value, including
    // negative inactive sentinels.
    constexpr void restoreRawValue(std::int32_t rawValue) noexcept {
        rawValue_ = rawValue;
    }

    // BattleFunc's progress arithmetic is supplied as a candidate by the
    // caller. This method models only the native active/Hold update gate:
    // inactive records are skipped; positive STATE_DATA +0x3C[4] skips the
    // progress write; otherwise the already-computed candidate is stored.
    [[nodiscard]] ArmyProgressUpdateResult applyBattleFuncCandidate(
        std::int32_t computedCandidate,
        std::int32_t holdTimer) noexcept
    {
        const std::int32_t previous = rawValue_;
        if (rawValue_ < 0) {
            return {ArmyProgressUpdateStatus::inactive, previous, previous};
        }
        if (holdTimer > 0) {
            return {ArmyProgressUpdateStatus::held, previous, previous};
        }
        rawValue_ = computedCandidate;
        return {ArmyProgressUpdateStatus::updated, previous, rawValue_};
    }

private:
    std::int32_t rawValue_{-1};
};

} // namespace hills_and_rivers::game
