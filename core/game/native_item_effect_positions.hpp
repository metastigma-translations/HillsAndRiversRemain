#pragma once

// Native Game::getHoldPositions / getShieldPositions projections.
// Hold positions are owned ARMY_DATA rows whose owner's Hold timer is active,
// including stationary rows. Shield positions are BASE_DATA records with +0x30 > 0.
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

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemEffectPositionStatus::success;
    }
};

// Game::getHoldPositions walks ARMY_DATA in row order, ignores only owner -1,
// checks that owner's STATE_DATA Hold timer, then calls native GetArmyPoint.
// It does not gate on the soldier-count word; an owned row with an unusable
// route fails closed rather than being silently omitted.
[[nodiscard]] inline NativeItemEffectPositionResult
collectNativeHoldEffectPositions(
    const MapRouteRuntime& runtime) {
    NativeItemEffectPositionResult result{};
    if (!runtime.hasCompleteNativeArmyDataSnapshot() ||
        runtime.armySlotCount() != kNativeArmyDataRecordCount) {
        result.status = NativeItemEffectPositionStatus::army_data_unavailable;
        return result;
    }

    for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
        const ArmyRouteState* army = runtime.armyRoute(slot);
        if (army == nullptr) {
            result.status = NativeItemEffectPositionStatus::army_data_unavailable;
            result.origins.clear();
            return result;
        }
        if (army->ownerStateIndex == -1) continue;
        if (army->ownerStateIndex < 0 ||
            army->ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = NativeItemEffectPositionStatus::hold_timer_unavailable;
            result.origins.clear();
            return result;
        }
        const auto holdDuration =
            runtime.stateDataRuntime().processPassEffectCounter(
                army->ownerStateIndex, 4u);
        if (!holdDuration.has_value()) {
            result.status = NativeItemEffectPositionStatus::hold_timer_unavailable;
            result.origins.clear();
            return result;
        }
        if (*holdDuration <= 0) continue;

        // Match the native unconditional GetArmyPoint call for each owned
        // army row under Hold. Missing route fields are an unavailable native
        // position, not evidence that the row should be silently skipped.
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
        if (base == nullptr) continue;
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
// ARMv7 Game::UseItem selectors 0..4 build a vector by scanning BASE_DATA
// in row order and appending +0x84/+0x88 for every row whose owner +0x04
// matches the acting state. These origins are not base centers or army points.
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


[[nodiscard]] inline NativeItemEffectPositionResult
collectNativeSingleBaseItemEffectPosition(
    const MapRouteRuntime& runtime,
    std::int32_t baseIndex) {
    NativeItemEffectPositionResult result{};
    if (baseIndex < 0 ||
        baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeItemEffectPositionStatus::base_position_unavailable;
        return result;
    }
    const auto position = runtime.baseNativePosition(baseIndex);
    if (!position.has_value()) {
        result.status = NativeItemEffectPositionStatus::base_position_unavailable;
        return result;
    }
    result.origins.push_back({
        position->worldX84,
        position->worldY88
    });
    return result;
}

} // namespace hills_and_rivers::game
