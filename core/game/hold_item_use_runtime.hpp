#pragma once

// Native Game::UseItem category-4 Hold effect across opposing non-union factions.
#include "map_route_runtime.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeHoldItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    invalid_item_tier,
    team_data_unavailable,
    effect_timer_unavailable,
    item_use_counter_unavailable,
    hold_update_failed
};

struct NativeHoldItemUseResult {
    NativeHoldItemUseStatus status{NativeHoldItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemTier{-1};
    std::int32_t targetStateIndex{-1};
    std::int32_t durationAdded{0};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};
    std::uint32_t affectedStateMask{0};
    std::array<std::int32_t, kStateCount> durationBefore{{-1, -1, -1, -1}};
    std::array<std::int32_t, kStateCount> durationAfter{{-1, -1, -1, -1}};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeHoldItemUseStatus::success;
    }

    [[nodiscard]] std::int32_t affectedStateCount() const noexcept {
        std::int32_t count = 0;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            if ((affectedStateMask &
                 (std::uint32_t{1} << static_cast<unsigned int>(state))) != 0u) {
                ++count;
            }
        }
        return count;
    }
};

// Native Hold calls IsUnion for each of the four STATE_DATA rows. It cannot
// classify a missing team word as "enemy"; require all four identities before
// allowing the UI to begin ItemUsed, rather than inventing one-team-per-state.
[[nodiscard]] inline bool nativeHoldItemUseTeamDataAvailable(
    const MapRouteRuntime& runtime) noexcept {
    for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
        if (!runtime.stateDataRuntime().teamIndex(
                static_cast<std::int32_t>(stateIndex)).has_value()) {
            return false;
        }
    }
    return true;
}

// The native category-4 branch skips the selected faction and every faction
// whose STATE_DATA +0x00 team equals the selected faction's team. Remaining
// factions receive 450 + 150*tier additional process-pass units in +0x3C[4],
// capped at 900. This is not a logical-turn duration.
[[nodiscard]] inline NativeHoldItemUseResult applyNativeHoldItemUse(
    MapRouteRuntime& runtime,
    std::int32_t targetStateIndex,
    std::int32_t itemId) noexcept {
    NativeHoldItemUseResult result{};
    result.itemId = itemId;
    result.itemTier = itemId >= 0 ? itemId / 10 : -1;
    result.targetStateIndex = targetStateIndex;

    if (targetStateIndex < 0 ||
        targetStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeHoldItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeHoldItemUseStatus::invalid_item_id;
        return result;
    }
    if (itemId % 10 != 4) {
        result.status = NativeHoldItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeHoldItemUseStatus::invalid_item_tier;
        return result;
    }
    if (!nativeHoldItemUseTeamDataAvailable(runtime)) {
        result.status = NativeHoldItemUseStatus::team_data_unavailable;
        return result;
    }

    const auto targetTeam =
        runtime.stateDataRuntime().teamIndex(targetStateIndex);
    if (!targetTeam.has_value()) {
        result.status = NativeHoldItemUseStatus::team_data_unavailable;
        return result;
    }
    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(targetStateIndex, 4u);
    if (!oldUseCounter.has_value()) {
        result.status = NativeHoldItemUseStatus::item_use_counter_unavailable;
        return result;
    }

    result.durationAdded = 450 + 150 * result.itemTier;
    result.itemUseCounterBefore = *oldUseCounter;
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});

    for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
        const std::int32_t state = static_cast<std::int32_t>(stateIndex);
        if (state == targetStateIndex) continue;
        const auto team = runtime.stateDataRuntime().teamIndex(state);
        if (!team.has_value()) {
            result.status = NativeHoldItemUseStatus::team_data_unavailable;
            return result;
        }
        if (*team == *targetTeam) continue;

        const auto oldDuration =
            runtime.stateDataRuntime().processPassEffectCounter(state, 4u);
        if (!oldDuration.has_value()) {
            result.status = NativeHoldItemUseStatus::effect_timer_unavailable;
            return result;
        }
        result.durationBefore[stateIndex] = *oldDuration;
        result.durationAfter[stateIndex] = std::min(
            900, *oldDuration + result.durationAdded);
        result.affectedStateMask |=
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
    }

    MapRouteRuntime staged = runtime;
    for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
        if ((result.affectedStateMask &
             (std::uint32_t{1} << static_cast<unsigned int>(stateIndex))) == 0u) {
            continue;
        }
        if (!staged.stateDataRuntime().setProcessPassEffectCounter(
                static_cast<std::int32_t>(stateIndex), 4u,
                result.durationAfter[stateIndex])) {
            result.status = NativeHoldItemUseStatus::hold_update_failed;
            return result;
        }
    }
    if (!staged.stateDataRuntime().setItemUseCounter(
            targetStateIndex, 4u, result.itemUseCounterAfter)) {
        result.status = NativeHoldItemUseStatus::hold_update_failed;
        return result;
    }

    runtime = std::move(staged);
    result.status = NativeHoldItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
