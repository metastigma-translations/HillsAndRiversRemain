#pragma once

// Native Game::UseItem category-9 Draft effect through AddSoldier().
#include "map_route_runtime.hpp"

#include <cstdint>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeDraftItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    invalid_item_tier,
    target_base_unavailable,
    target_base_not_owned,
    army_data_unavailable,
    item_use_counter_unavailable,
    add_soldier_failed,
    draft_update_failed
};

struct NativeDraftItemUseResult {
    NativeDraftItemUseStatus status{NativeDraftItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemTier{-1};
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t requestedSoldiers{0};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};
    std::optional<NativeAddSoldierResult> addSoldier{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeDraftItemUseStatus::success;
    }

    [[nodiscard]] std::int32_t soldiersAdded() const noexcept {
        return addSoldier.has_value()
            ? addSoldier->finalSoldierCount - addSoldier->oldSoldierCount
            : 0;
    }
};

// Applies the category-9 Draft branch after ItemUsed completion and
// EventCheck(4,0,itemID,0). Draft is immediate: it calls the native
// AddSoldier(selectedBase,itemState,10+5*tier) path and owns no timer.
[[nodiscard]] inline NativeDraftItemUseResult applyNativeDraftItemUse(
    MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t targetBaseIndex,
    std::int32_t itemId,
    std::int32_t gameModeSelector,
    const SallyModeRuntimeState& sallyMode) noexcept {
    NativeDraftItemUseResult result{};
    result.itemId = itemId;
    result.itemTier = itemId >= 0 ? itemId / 10 : -1;
    result.stateIndex = stateIndex;
    result.targetBaseIndex = targetBaseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeDraftItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeDraftItemUseStatus::invalid_item_id;
        return result;
    }
    if (itemId % 10 != 9) {
        result.status = NativeDraftItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeDraftItemUseStatus::invalid_item_tier;
        return result;
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeDraftItemUseStatus::target_base_unavailable;
        return result;
    }

    const BaseRuntimeRecord* target = runtime.baseRuntime().base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        result.status = NativeDraftItemUseStatus::target_base_unavailable;
        return result;
    }
    if (target->ownerStateIndex != stateIndex) {
        result.status = NativeDraftItemUseStatus::target_base_not_owned;
        return result;
    }

    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(stateIndex, 9u);
    if (!oldUseCounter.has_value()) {
        result.status = NativeDraftItemUseStatus::item_use_counter_unavailable;
        return result;
    }
    result.itemUseCounterBefore = *oldUseCounter;
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});
    result.requestedSoldiers = 10 + 5 * result.itemTier;

    std::array<AddSoldierArmyRecordSnapshot, kAddSoldierArmyRecordCount>
        armySnapshot{};
    MapRouteRuntime staged = runtime;
    if (!staged.copyAddSoldierArmySnapshot(armySnapshot)) {
        result.status = NativeDraftItemUseStatus::army_data_unavailable;
        return result;
    }

    result.addSoldier = staged.applyNativeAddSoldier(
        targetBaseIndex, stateIndex, result.requestedSoldiers,
        gameModeSelector, sallyMode, armySnapshot);
    if (!result.addSoldier.has_value() ||
        !static_cast<bool>(*result.addSoldier)) {
        result.status = NativeDraftItemUseStatus::add_soldier_failed;
        return result;
    }

    if (!staged.stateDataRuntime().setItemUseCounter(
            stateIndex, 9u, result.itemUseCounterAfter)) {
        result.status = NativeDraftItemUseStatus::draft_update_failed;
        return result;
    }

    runtime = std::move(staged);
    result.status = NativeDraftItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
