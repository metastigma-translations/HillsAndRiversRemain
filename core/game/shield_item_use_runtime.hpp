#pragma once

// Native Game::UseItem category-5 Shield effect on one owned BASE_DATA row.
#include "map_route_runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeShieldItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    invalid_item_tier,
    target_base_unavailable,
    target_base_not_owned,
    shield_duration_unavailable,
    item_use_counter_unavailable,
    shield_update_failed
};

struct NativeShieldItemUseResult {
    NativeShieldItemUseStatus status{
        NativeShieldItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t itemTier{-1};
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};
    std::int32_t shieldDurationBefore{-1};
    std::int32_t shieldDurationAfter{-1};
    std::int32_t durationAdded{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeShieldItemUseStatus::success;
    }
};

// Applies the category-5 Shield part of Game::UseItem after the caller has
// completed ItemUsed and EventCheck(4,0,itemID,0). The native effect is stored
// per base at BASE_DATA +0x30; it is not a STATE_DATA process-pass timer.
// Item IDs 5/15/25 add 900/1200/1500 update counts, capped at 1800.
[[nodiscard]] inline NativeShieldItemUseResult applyNativeShieldItemUse(
    MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t targetBaseIndex,
    std::int32_t itemId) noexcept {
    NativeShieldItemUseResult result{};
    result.itemId = itemId;
    result.itemCategory = itemId >= 0 ? itemId % 10 : -1;
    result.itemTier = itemId >= 0 ? itemId / 10 : -1;
    result.stateIndex = stateIndex;
    result.targetBaseIndex = targetBaseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeShieldItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeShieldItemUseStatus::invalid_item_id;
        return result;
    }
    if (result.itemCategory != 5) {
        result.status = NativeShieldItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeShieldItemUseStatus::invalid_item_tier;
        return result;
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeShieldItemUseStatus::target_base_unavailable;
        return result;
    }

    const BaseRuntimeRecord* target =
        runtime.baseRuntime().base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        result.status = NativeShieldItemUseStatus::target_base_unavailable;
        return result;
    }
    if (target->ownerStateIndex != stateIndex) {
        result.status = NativeShieldItemUseStatus::target_base_not_owned;
        return result;
    }
    if (!target->shieldDuration30.has_value()) {
        result.status = NativeShieldItemUseStatus::shield_duration_unavailable;
        return result;
    }

    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(stateIndex, 5u);
    if (!oldUseCounter.has_value()) {
        result.status = NativeShieldItemUseStatus::item_use_counter_unavailable;
        return result;
    }

    result.shieldDurationBefore = *target->shieldDuration30;
    result.itemUseCounterBefore = *oldUseCounter;
    result.durationAdded = 900 + 300 * result.itemTier;
    const std::int64_t durationSum =
        static_cast<std::int64_t>(result.shieldDurationBefore) +
        result.durationAdded;
    result.shieldDurationAfter = static_cast<std::int32_t>(
        std::min<std::int64_t>(durationSum, 1800));
    // The native category-use counter is a signed 32-bit increment.
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});

    MapRouteRuntime staged = runtime;
    if (!staged.baseRuntime().setShieldDuration30(
            targetBaseIndex, result.shieldDurationAfter) ||
        !staged.stateDataRuntime().setItemUseCounter(
            stateIndex, 5u, result.itemUseCounterAfter)) {
        result.status = NativeShieldItemUseStatus::shield_update_failed;
        return result;
    }

    runtime = std::move(staged);
    result.status = NativeShieldItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
