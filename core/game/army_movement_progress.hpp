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

    // ARMY_DATA +0x20: current route end threshold.
    [[nodiscard]] constexpr std::int32_t progressLimit() const noexcept {
        return progressLimit_;
    }

    // ARMY_DATA +0x24: first/last path segment span.
    [[nodiscard]] constexpr std::int32_t segmentSpan() const noexcept {
        return segmentSpan_;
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

    // SetArmySpeed calculates these values from route geometry and speed.
    // This projection stores the supplied signed results without recalculation.
    constexpr void setRouteThresholds(
        std::int32_t progressLimit,
        std::int32_t segmentSpan) noexcept {
        progressLimit_ = progressLimit;
        segmentSpan_ = segmentSpan;
    }

    constexpr void restoreRawValues(
        std::int32_t rawProgress,
        std::int32_t rawProgressLimit,
        std::int32_t rawSegmentSpan) noexcept {
        rawValue_ = rawProgress;
        progressLimit_ = rawProgressLimit;
        segmentSpan_ = rawSegmentSpan;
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
    std::int32_t progressLimit_{0};
    std::int32_t segmentSpan_{1};
};

} // namespace hills_and_rivers::game
