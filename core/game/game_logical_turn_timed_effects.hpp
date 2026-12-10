#pragma once

// Caller-driven projection of the entered-state Bomb / Field-HQ timer block
// inside native turnEnd(). Animation and AddSoldier remain external requests.

#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

struct LogicalTurnTimedBaseEffectsSnapshot {
    std::array<std::int32_t,kStateCount> bombDurationSlot7{};
    std::array<std::int32_t,kStateCount> fieldHqDurationSlot8{};
    std::array<std::int32_t,kStateCount> bombTargetBaseIndex{};
    std::array<std::int32_t,kStateCount> fieldHqTargetBaseIndex{};
};

struct BombAnimationTargetRequest {
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
};

struct FieldHqReinforcementRequest {
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t reinforcementAmount{0};
};

struct LogicalTurnTimedBaseEffectsResult {
    LogicalTurnTimedBaseEffectsSnapshot next{};
    std::array<bool,kStateCount> bombDurationExpired{};
    std::array<bool,kStateCount> fieldHqDurationExpired{};
    std::array<BombAnimationTargetRequest,kStateCount> bombAnimationTargets{};
    std::size_t bombAnimationTargetCount{0};
    std::array<FieldHqReinforcementRequest,kStateCount> fieldHqReinforcements{};
    std::size_t fieldHqReinforcementCount{0};
};

// Models only the gated four-state Bomb/Field-HQ timer portion of turnEnd().
// The caller supplies raw targets and the already-calculated primary-HQ
// reinforcement amount for each state. No target is clamped or inferred.
//
// Native order per entered state:
//   1. decrement positive Bomb slot 7; at zero write -1 and collect a valid target;
//   2. if Field-HQ slot 8 is positive, request AddSoldier(target,state,amount),
//      decrement the duration, and clear the target to -1 when it reaches zero.
//
// The entire state loop is skipped unless Game +0xA850 == -1. BombAnimation
// starts only after the caller combines the collected target positions.
[[nodiscard]] inline LogicalTurnTimedBaseEffectsResult
advanceLogicalTurnTimedBaseEffects(
    const LogicalTurnTimedBaseEffectsSnapshot& snapshot,
    std::int32_t gameA850,
    std::uint32_t enteredStateMask,
    const std::array<std::int32_t,kStateCount>& reinforcementAmountByState) noexcept
{
    LogicalTurnTimedBaseEffectsResult result{};
    result.next = snapshot;
    for (std::size_t state = 0; state < kStateCount; ++state) {
        result.bombAnimationTargets[state] = {};
        result.fieldHqReinforcements[state] = {};
    }

    if (gameA850 != -1) return result;

    for (std::size_t state = 0; state < kStateCount; ++state) {
        const std::uint32_t stateBit =
            std::uint32_t{1} << static_cast<std::uint32_t>(state);
        if ((enteredStateMask & stateBit) == 0) continue;

        // Bomb countdown is checked before the Field-HQ duration.
        std::int32_t& bombDuration = result.next.bombDurationSlot7[state];
        if (bombDuration > 0) {
            --bombDuration;
            if (bombDuration == 0) {
                bombDuration = -1;
                result.bombDurationExpired[state] = true;
                const std::int32_t target =
                    snapshot.bombTargetBaseIndex[state];
                if (target != -1) {
                    result.bombAnimationTargets[
                        result.bombAnimationTargetCount++] = {
                            static_cast<std::int32_t>(state), target
                        };
                }
            }
        }

        std::int32_t& fieldHqDuration =
            result.next.fieldHqDurationSlot8[state];
        if (fieldHqDuration > 0) {
            result.fieldHqReinforcements[
                result.fieldHqReinforcementCount++] = {
                    static_cast<std::int32_t>(state),
                    snapshot.fieldHqTargetBaseIndex[state],
                    reinforcementAmountByState[state]
                };
            --fieldHqDuration;
            if (fieldHqDuration == 0) {
                result.next.fieldHqTargetBaseIndex[state] = -1;
                result.fieldHqDurationExpired[state] = true;
            }
        }
    }

    return result;
}

} // namespace hills_and_rivers::game
