#pragma once

#include "state_data_runtime.hpp"

#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

enum class NativeItemDropReplacementStatus {
    replaced,
    invalid_owner_state,
    invalid_slot,
    invalid_reward_item,
    inventory_unavailable,
    inventory_not_full,
    inventory_slot_empty,
    inventory_write_failed
};

struct NativeItemDropReplacementResult {
    NativeItemDropReplacementStatus status{
        NativeItemDropReplacementStatus::inventory_unavailable};
    std::int32_t ownerStateIndex{-1};
    std::size_t inventorySlot{0u};
    std::int32_t previousItemId{-1};
    std::int32_t replacementItemId{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeItemDropReplacementStatus::replaced;
    }
};

// Native ReplaceItem commits the raw inventory slot only after the user
// confirms a replacement. The SDL caller keeps cancellation as a no-write
// path and passes the selected raw slot here; visible-list indices are not
// substituted for STATE_DATA +0x28..+0x38 slot indices.
[[nodiscard]] inline NativeItemDropReplacementResult
replaceNativeItemDropInventorySlot(
    StateDataRuntime& stateData,
    std::int32_t ownerStateIndex,
    std::size_t rawInventorySlot,
    std::int32_t replacementItemId) noexcept {
    NativeItemDropReplacementResult result{};
    result.ownerStateIndex = ownerStateIndex;
    result.inventorySlot = rawInventorySlot;
    result.replacementItemId = replacementItemId;

    if (ownerStateIndex < 0 ||
        ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeItemDropReplacementStatus::invalid_owner_state;
        return result;
    }
    if (rawInventorySlot >= kItemInventorySlotCount) {
        result.status = NativeItemDropReplacementStatus::invalid_slot;
        return result;
    }
    if (replacementItemId < 0) {
        result.status = NativeItemDropReplacementStatus::invalid_reward_item;
        return result;
    }

    const auto inventory = stateData.copyItemInventorySnapshot();
    if (!inventory.has_value()) {
        result.status = NativeItemDropReplacementStatus::inventory_unavailable;
        return result;
    }

    const auto& row =
        (*inventory)[static_cast<std::size_t>(ownerStateIndex)];
    for (const std::int32_t itemId : row) {
        if (itemId < 0) {
            result.status = NativeItemDropReplacementStatus::inventory_not_full;
            return result;
        }
    }

    const std::int32_t previousItemId = row[rawInventorySlot];
    if (previousItemId < 0) {
        result.status = NativeItemDropReplacementStatus::inventory_slot_empty;
        return result;
    }
    result.previousItemId = previousItemId;

    if (!stateData.setItemInventorySlot(
            ownerStateIndex, rawInventorySlot, replacementItemId)) {
        result.status = NativeItemDropReplacementStatus::inventory_write_failed;
        return result;
    }

    result.status = NativeItemDropReplacementStatus::replaced;
    return result;
}

} // namespace hills_and_rivers::game
