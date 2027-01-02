#pragma once

// Native Game::UseItem category-8 Field HQ setup for the existing turnEnd owner.
#include "map_route_runtime.hpp"

#include <cstdint>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeFieldHqItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    invalid_item_tier,
    target_base_unavailable,
    target_base_not_owned,
    main_head_unavailable,
    target_is_primary_headquarters,
    field_hq_already_active,
    item_use_counter_unavailable,
    field_hq_update_failed
};

struct NativeFieldHqItemUseResult {
    NativeFieldHqItemUseStatus status{
        NativeFieldHqItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemTier{-1};
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t mainHeadBaseIndex{-1};
    std::int32_t logicalTurnsAdded{0};
    std::int32_t previousTargetBaseIndex{-1};
    std::int32_t previousDuration{0};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeFieldHqItemUseStatus::success;
    }
};

// The native category-8 UseItem branch installs a secondary headquarters.
// Logical-turn reinforcement is performed later by MapRouteRuntime's existing
// applyTurnEndReinforcementPass(), which calls AddSoldier for the primary and
// Field HQ with the same per-turn amount and clears +0x10 when duration expires.
[[nodiscard]] inline NativeFieldHqItemUseResult applyNativeFieldHqItemUse(
    MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t targetBaseIndex,
    std::int32_t itemId) noexcept {
    NativeFieldHqItemUseResult result{};
    result.itemId = itemId;
    result.itemTier = itemId >= 0 ? itemId / 10 : -1;
    result.stateIndex = stateIndex;
    result.targetBaseIndex = targetBaseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeFieldHqItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeFieldHqItemUseStatus::invalid_item_id;
        return result;
    }
    if (itemId % 10 != 8) {
        result.status = NativeFieldHqItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeFieldHqItemUseStatus::invalid_item_tier;
        return result;
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeFieldHqItemUseStatus::target_base_unavailable;
        return result;
    }

    const BaseRuntimeRecord* target = runtime.baseRuntime().base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        result.status = NativeFieldHqItemUseStatus::target_base_unavailable;
        return result;
    }
    if (target->ownerStateIndex != stateIndex) {
        result.status = NativeFieldHqItemUseStatus::target_base_not_owned;
        return result;
    }

    const auto mainHead =
        runtime.stateDataRuntime().mainHeadBaseIndex(stateIndex);
    if (!mainHead.has_value()) {
        result.status = NativeFieldHqItemUseStatus::main_head_unavailable;
        return result;
    }
    result.mainHeadBaseIndex = *mainHead;
    if (*mainHead == targetBaseIndex) {
        result.status = NativeFieldHqItemUseStatus::target_is_primary_headquarters;
        return result;
    }

    const auto previousTarget =
        runtime.stateDataRuntime().fieldHqBaseIndex(stateIndex);
    const auto previousDuration =
        runtime.stateDataRuntime().fieldHqDurationSlot8(stateIndex);
    if (!previousTarget.has_value() || !previousDuration.has_value()) {
        result.status = NativeFieldHqItemUseStatus::field_hq_already_active;
        return result;
    }
    result.previousTargetBaseIndex = *previousTarget;
    result.previousDuration = *previousDuration;
    if (*previousTarget != -1) {
        result.status = NativeFieldHqItemUseStatus::field_hq_already_active;
        return result;
    }

    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(stateIndex, 8u);
    if (!oldUseCounter.has_value()) {
        result.status = NativeFieldHqItemUseStatus::item_use_counter_unavailable;
        return result;
    }
    result.itemUseCounterBefore = *oldUseCounter;
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});
    result.logicalTurnsAdded = 3 + result.itemTier;

    MapRouteRuntime staged = runtime;
    if (!staged.stateDataRuntime().setFieldHqTargetAndDuration(
            stateIndex, targetBaseIndex, result.logicalTurnsAdded) ||
        !staged.stateDataRuntime().setItemUseCounter(
            stateIndex, 8u, result.itemUseCounterAfter)) {
        result.status = NativeFieldHqItemUseStatus::field_hq_update_failed;
        return result;
    }

    runtime = std::move(staged);
    result.status = NativeFieldHqItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
