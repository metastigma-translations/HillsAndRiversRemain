#pragma once

// Native Game::getHoldPositions / getShieldPositions projections.
// Hold positions are moving armies belonging to a state whose Hold timer is
// active. Shield positions are BASE_DATA records with +0x30 > 0.
#include "map_route_runtime.hpp"
#include "../resources/yas_frame_draw_plan.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hills_and_rivers::game {

enum class NativeItemEffectPositionStatus {
    success,
    army_data_unavailable,
    hold_timer_unavailable,
    army_position_unavailable,
    shield_duration_unavailable,
    base_position_unavailable
};

struct NativeItemEffectPositionResult {
    NativeItemEffectPositionStatus status{
        NativeItemEffectPositionStatus::success};
    std::vector<resources::YasAnimationDrawOrigin> origins{};
    std::size_t skippedStationaryArmies{0u};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemEffectPositionStatus::success;
    }
};

// Game::getHoldPositions checks each of the four STATE_DATA Hold timers,
// then obtains the native GetArmyPoint for each active moving army belonging
// to a held state. Stationary rows are not GetArmyPoint route positions.
[[nodiscard]] inline NativeItemEffectPositionResult
collectNativeHoldEffectPositions(
    const MapRouteRuntime& runtime) {
    NativeItemEffectPositionResult result{};
    if (!runtime.hasCompleteNativeArmyDataSnapshot() ||
        runtime.armySlotCount() != kNativeArmyDataRecordCount) {
        result.status = NativeItemEffectPositionStatus::army_data_unavailable;
        return result;
    }

    std::array<bool, kStateCount> heldStates{};
    for (std::size_t state = 0; state < kStateCount; ++state) {
        const auto duration = runtime.stateDataRuntime().processPassEffectCounter(
            static_cast<std::int32_t>(state), 4u);
        if (!duration.has_value()) {
            result.status = NativeItemEffectPositionStatus::hold_timer_unavailable;
            return result;
        }
        heldStates[state] = *duration > 0;
    }

    for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
        const ArmyRouteState* army = runtime.armyRoute(slot);
        if (army == nullptr) {
            result.status = NativeItemEffectPositionStatus::army_data_unavailable;
            result.origins.clear();
            return result;
        }
        if (army->ownerStateIndex < 0 ||
            army->ownerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            !heldStates[static_cast<std::size_t>(army->ownerStateIndex)] ||
            army->soldierCount <= 0) {
            continue;
        }

        // Game::getHoldPositions asks GetArmyPoint only for an active route.
        // An army whose route sentinel is absent has no marching visual point.
        if (army->sourceBaseIndex < 0 || army->nextBaseIndex < 0) {
            ++result.skippedStationaryArmies;
            continue;
        }

        const NativeArmyPointResult point = runtime.nativeArmyPoint(slot);
        if (!point) {
            result.status = NativeItemEffectPositionStatus::army_position_unavailable;
            result.origins.clear();
            return result;
        }
        result.origins.push_back({point.point.x, point.point.y});
    }
    return result;
}

// Game::getShieldPositions scans the complete 100-record BASE_DATA array;
// each positive Shield duration contributes the raw +0x84/+0x88 position.
[[nodiscard]] inline NativeItemEffectPositionResult
collectNativeShieldEffectPositions(
    const MapRouteRuntime& runtime) {
    NativeItemEffectPositionResult result{};
    for (std::size_t index = 0; index < kBaseCount; ++index) {
        const BaseRuntimeRecord* base =
            runtime.baseRuntime().base(static_cast<std::int32_t>(index));
        if (base == nullptr || !base->occupied()) continue;
        if (!base->shieldDuration30.has_value()) {
            result.status =
                NativeItemEffectPositionStatus::shield_duration_unavailable;
            result.origins.clear();
            return result;
        }
        if (*base->shieldDuration30 <= 0) continue;
        if (!base->nativePosition84_88.has_value()) {
            result.status =
                NativeItemEffectPositionStatus::base_position_unavailable;
            result.origins.clear();
            return result;
        }
        result.origins.push_back({
            base->nativePosition84_88->worldX84,
            base->nativePosition84_88->worldY88
        });
    }
    return result;
}


//
// The ARMv7 Game::UseItem generic ItemEffect branch for selectors 1..4
// appends BASE_DATA +0x84/+0x88 for each row whose owner +0x04 matches the
// acting state. It does not substitute a base-center or army route point.
[[nodiscard]] inline NativeItemEffectPositionResult
collectNativeOwnedBaseItemEffectPositions(
    const MapRouteRuntime& runtime,
    std::int32_t stateIndex) {
    NativeItemEffectPositionResult result{};
    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeItemEffectPositionStatus::base_position_unavailable;
        return result;
    }

    for (std::size_t index = 0; index < kBaseCount; ++index) {
        const BaseRuntimeRecord* base =
            runtime.baseRuntime().base(static_cast<std::int32_t>(index));
        if (base == nullptr || base->ownerStateIndex != stateIndex) continue;
        if (!base->nativePosition84_88.has_value()) {
            result.status =
                NativeItemEffectPositionStatus::base_position_unavailable;
            result.origins.clear();
            return result;
        }
        result.origins.push_back({
            base->nativePosition84_88->worldX84,
            base->nativePosition84_88->worldY88
        });
    }
    return result;
}

} // namespace hills_and_rivers::game
