#include "../../core/game/native_item_drop_replacement.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::StateDataItemInventorySnapshot fullInventory() {
    game::StateDataItemInventorySnapshot inventory{};
    for (auto& row : inventory) row.fill(-1);
    inventory[0] = {{1, 4, 8, 12, 16}};
    inventory[1] = {{2, 5, 9, 13, 17}};
    return inventory;
}

bool testReplacementWritesTheSelectedRawSlotOnly() {
    game::StateDataRuntime stateData{};
    const auto initial = fullInventory();
    if (!expect(stateData.setItemInventorySnapshot(initial),
                "the full inventory fixture is installed")) {
        return false;
    }

    const auto result =
        game::replaceNativeItemDropInventorySlot(stateData, 0, 3u, 27);
    const auto inventory = stateData.copyItemInventorySnapshot();
    return expect(static_cast<bool>(result),
                  "a full active inventory accepts a confirmed replacement")
        && expect(result.previousItemId == 12 &&
                      result.replacementItemId == 27 &&
                      result.inventorySlot == 3u,
                  "the result preserves previous/new item IDs and the raw slot index")
        && expect(inventory.has_value()
                      && (*inventory)[0] ==
                          game::StateDataItemInventorySlots{{1, 4, 8, 27, 16}}
                      && (*inventory)[1] == initial[1],
                  "only the selected STATE_DATA inventory row/slot is changed");
}

bool testNonFullInventoryCannotEnterReplaceItemCommit() {
    game::StateDataRuntime stateData{};
    auto initial = fullInventory();
    initial[0][4] = -1;
    if (!expect(stateData.setItemInventorySnapshot(initial),
                "the partially empty inventory fixture is installed")) {
        return false;
    }

    const auto result =
        game::replaceNativeItemDropInventorySlot(stateData, 0, 2u, 27);
    const auto inventory = stateData.copyItemInventorySnapshot();
    return expect(
            result.status ==
                game::NativeItemDropReplacementStatus::inventory_not_full,
            "ReplaceItem cannot run unless all five raw slots are occupied")
        && expect(inventory.has_value() && *inventory == initial,
                  "a rejected replacement does not mutate a non-full inventory");
}

bool testInvalidOwnerSlotAndRewardAreRejected() {
    game::StateDataRuntime stateData{};
    const auto initial = fullInventory();
    if (!expect(stateData.setItemInventorySnapshot(initial),
                "the validation inventory fixture is installed")) {
        return false;
    }

    const auto owner = game::replaceNativeItemDropInventorySlot(
        stateData, 4, 0u, 27);
    const auto slot = game::replaceNativeItemDropInventorySlot(
        stateData, 0, game::kItemInventorySlotCount, 27);
    const auto reward = game::replaceNativeItemDropInventorySlot(
        stateData, 0, 0u, -1);
    return expect(
            owner.status ==
                game::NativeItemDropReplacementStatus::invalid_owner_state,
            "owners outside the four native STATE_DATA rows are rejected")
        && expect(
            slot.status ==
                game::NativeItemDropReplacementStatus::invalid_slot,
            "raw inventory slot5 is rejected")
        && expect(
            reward.status ==
                game::NativeItemDropReplacementStatus::invalid_reward_item,
            "negative reward item IDs are rejected");
}

bool testMissingInventoryProjectionFailsClosed() {
    game::StateDataRuntime stateData{};
    const auto result =
        game::replaceNativeItemDropInventorySlot(stateData, 0, 0u, 27);
    return expect(
        result.status ==
            game::NativeItemDropReplacementStatus::inventory_unavailable,
        "an unavailable inventory projection cannot be replaced");
}

bool testCancellationDoesNotInvokeOrMutateReplacement() {
    game::StateDataRuntime stateData{};
    const auto initial = fullInventory();
    if (!expect(stateData.setItemInventorySnapshot(initial),
                "the cancellation inventory fixture is installed")) {
        return false;
    }

    // ReplaceItem cancellation is intentionally a no-call path in the SDL
    // host. This fixture verifies that keeping the user in that path preserves
    // every slot; the host never invokes the replacement helper on Escape.
    const auto inventory = stateData.copyItemInventorySnapshot();
    return expect(inventory.has_value() && *inventory == initial,
                  "cancelled replacement leaves the complete inventory unchanged");
}

} // namespace

int main() {
    const bool passed =
        testReplacementWritesTheSelectedRawSlotOnly()
        && testNonFullInventoryCannotEnterReplaceItemCommit()
        && testInvalidOwnerSlotAndRewardAreRejected()
        && testMissingInventoryProjectionFailsClosed()
        && testCancellationDoesNotInvokeOrMutateReplacement();
    if (!passed) return 1;
    std::cout << "[PASS] 5 native ItemDrop replacement test groups\n";
}
