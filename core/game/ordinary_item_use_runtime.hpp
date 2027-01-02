#pragma once

// Native Game::UseItem effects for the ordinary timed item categories 0..3.
#include "map_route_runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeOrdinaryItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    item_use_counter_unavailable,
    effect_timer_unavailable,
    army_data_unavailable,
    army_speed_update_failed
};

struct NativeOrdinaryItemUseResult {
    NativeOrdinaryItemUseStatus status{
        NativeOrdinaryItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t itemTier{-1};
    std::int32_t stateIndex{-1};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};
    std::int32_t effectTimerBefore{-1};
    std::int32_t effectTimerAfter{-1};
    std::int32_t timerAdded{0};
    std::size_t speedUpdatedArmyCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeOrdinaryItemUseStatus::success;
    }
};

// Applies the shared Speed-up/Battle/Offense/Defense branch of Game::UseItem.
// The caller owns the preceding EventCheck(4,0,itemID,0), ItemUsed presentation,
// and inventory-consumption condition. The state runtime owns the native +0x84
// per-category usage counter and +0x3C timer; Speed-up additionally recalculates
// each moving same-owner army with SetArmySpeed(index,false).
[[nodiscard]] inline NativeOrdinaryItemUseResult applyNativeOrdinaryItemUse(
    MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t itemId) noexcept {
    NativeOrdinaryItemUseResult result{};
    result.itemId = itemId;
    result.stateIndex = stateIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeOrdinaryItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeOrdinaryItemUseStatus::invalid_item_id;
        return result;
    }

    result.itemCategory = itemId % 10;
    result.itemTier = itemId / 10;
    if (result.itemCategory < 0 || result.itemCategory > 3) {
        result.status = NativeOrdinaryItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeOrdinaryItemUseStatus::invalid_item_id;
        return result;
    }

    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(
            stateIndex, static_cast<std::size_t>(result.itemCategory));
    const auto oldTimer =
        runtime.stateDataRuntime().processPassEffectCounter(
            stateIndex, static_cast<std::size_t>(result.itemCategory));
    if (!oldUseCounter.has_value()) {
        result.status =
            NativeOrdinaryItemUseStatus::item_use_counter_unavailable;
        return result;
    }
    if (!oldTimer.has_value()) {
        result.status = NativeOrdinaryItemUseStatus::effect_timer_unavailable;
        return result;
    }

    result.itemUseCounterBefore = *oldUseCounter;
    result.effectTimerBefore = *oldTimer;
    result.timerAdded = 600 + 300 * result.itemTier;

    const std::int64_t timerSum =
        static_cast<std::int64_t>(*oldTimer) + result.timerAdded;
    result.effectTimerAfter = static_cast<std::int32_t>(
        std::min<std::int64_t>(timerSum, 1800));
    // Native int arithmetic wraps at 32 bits. The use counter is normally
    // small, but preserve that behavior rather than risking signed overflow.
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});

    MapRouteRuntime staged = runtime;
    if (!staged.stateDataRuntime().setItemUseCounter(
            stateIndex,
            static_cast<std::size_t>(result.itemCategory),
            result.itemUseCounterAfter) ||
        !staged.stateDataRuntime().setProcessPassEffectCounter(
            stateIndex,
            static_cast<std::size_t>(result.itemCategory),
            result.effectTimerAfter)) {
        result.status = NativeOrdinaryItemUseStatus::effect_timer_unavailable;
        return result;
    }

    if (result.itemCategory == 0) {
        if (!staged.hasCompleteNativeArmyDataSnapshot()) {
            result.status = NativeOrdinaryItemUseStatus::army_data_unavailable;
            return result;
        }
        for (std::size_t armySlot = 0;
             armySlot < kNativeArmyDataRecordCount; ++armySlot) {
            const ArmyRouteState* army = staged.armyRoute(armySlot);
            if (army == nullptr) {
                result.status = NativeOrdinaryItemUseStatus::army_data_unavailable;
                return result;
            }
            if (army->ownerStateIndex != stateIndex ||
                army->movementProgress.rawValue() < 0) {
                continue;
            }

            const ArmySpeedCalculationResult speed =
                staged.updateArmySpeed(
                    armySlot, result.effectTimerAfter, false);
            if (!speed) {
                result.status =
                    NativeOrdinaryItemUseStatus::army_speed_update_failed;
                return result;
            }
            ++result.speedUpdatedArmyCount;
        }
    }

    runtime = std::move(staged);
    result.status = NativeOrdinaryItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
