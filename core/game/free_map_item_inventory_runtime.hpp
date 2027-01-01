#pragma once

// Native Free Map starting-inventory generation from Scene::Game::SetFreeItem.
#include "computer_ai_runtime.hpp"
#include "state_data_native_snapshot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::int32_t kNativeFreeMapInventorySlotCount = 5;

// FreeModeData and StageConfig both construct the level/difficulty selector
// at index 1 (Normal). The standalone SDL viewer now exposes this selector
// before participant setup and preselects the same native new-game default.
inline constexpr std::int32_t kNativeFreeMapDefaultDifficultyIndex = 1;

// These are the unmodified new-game defaults preselected by the SDL
// StageConfig screen after TeamConfig::gameStart's FixCondition override:
 // ordinary maps retain StageConfig's fallback 2; maps 11/18/31 are
 // overridden to 0/3/0 respectively. The UI may replace the count before
 // SetFreeItem consumes it.
[[nodiscard]] constexpr std::int32_t nativeDefaultFreeMapInitialItemCount(
    std::size_t mapId) noexcept {
    switch (mapId) {
    case 11u: return 0;
    case 18u: return 3;
    case 31u: return 0;
    default: return 2;
    }
}

enum class NativeFreeMapItemGenerationStatus {
    success,
    item_count_unavailable,
    entered_state_mask_unavailable,
    invalid_item_count,
    invalid_entered_state_mask,
    general_id_unavailable,
    invalid_general_id,
    game_random_unavailable,
    random_value_out_of_range,
    weighted_selection_failed,
    inventory_commit_failed,
    game_random_restore_failed
};

struct NativeFreeMapItemGenerationResult {
    NativeFreeMapItemGenerationStatus status{
        NativeFreeMapItemGenerationStatus::invalid_item_count};
    std::int32_t itemCount{-1};
    std::uint32_t enteredStateMask{0};
    StateDataItemInventorySnapshot inventory{};
    std::array<std::int32_t, kStateCount> generalIds{{-1, -1, -1, -1}};
    std::array<std::int32_t, kStateCount> randomDrawCounts{{0, 0, 0, 0}};
    std::array<std::array<std::int32_t, kNativeFreeMapInventorySlotCount>,
               kStateCount> randomRolls{};
    std::int32_t totalRandomDrawCount{0};
    std::int32_t totalItemsGenerated{0};
    bool gameRandomRestoredAfterFailure{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeFreeMapItemGenerationStatus::success;
    }
};

// Reconstructs SetFreeItem(state) for all four STATE_DATA rows. The caller
// supplies the Game-local Common::Random(n) contract; the runtime wrapper
// binds this to the actual Game-local MT19937 stream.
template <typename RandomBounded>
[[nodiscard]] inline NativeFreeMapItemGenerationResult
generateNativeFreeMapItemInventory(
    const std::array<std::optional<std::int32_t>, kStateCount>& generalIds,
    std::uint32_t enteredStateMask,
    std::int32_t itemCount,
    RandomBounded&& randomBounded) {
    NativeFreeMapItemGenerationResult result{};
    result.itemCount = itemCount;
    result.enteredStateMask = enteredStateMask;
    for (auto& row : result.inventory) row.fill(-1);
    for (auto& row : result.randomRolls) row.fill(-1);

    if (itemCount < 0 ||
        itemCount > static_cast<std::int32_t>(
            kNativeFreeMapInventorySlotCount)) {
        result.status = NativeFreeMapItemGenerationStatus::invalid_item_count;
        return result;
    }
    if ((enteredStateMask & ~std::uint32_t{0x0F}) != 0u) {
        result.status =
            NativeFreeMapItemGenerationStatus::invalid_entered_state_mask;
        return result;
    }

    using namespace native_free_map_item_detail;
    for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
        const std::uint32_t stateBit =
            std::uint32_t{1} << static_cast<unsigned int>(stateIndex);
        if ((enteredStateMask & stateBit) == 0u) continue;

        if (!generalIds[stateIndex].has_value()) {
            result.status =
                NativeFreeMapItemGenerationStatus::general_id_unavailable;
            return result;
        }
        const std::int32_t generalId = *generalIds[stateIndex];
        result.generalIds[stateIndex] = generalId;
        if (generalId < 0 ||
            generalId >= static_cast<std::int32_t>(kGeneralIdCount)) {
            result.status = NativeFreeMapItemGenerationStatus::invalid_general_id;
            return result;
        }

        // SetFreeItem copies the selected General's complete 30-entry row to a
        // local mutable array. Selecting an item zeros its local weight so it
        // cannot be selected a second time during this five-slot pass.
        ItemWeightRow remainingWeights =
            kNativeItemWeights[static_cast<std::size_t>(generalId)];
        std::int32_t remainingTotal = *totalWeight(generalId);

        for (std::int32_t slot = 0; slot < itemCount; ++slot) {
            if (remainingTotal <= 0) break;

            const std::optional<std::int32_t> roll =
                randomBounded(remainingTotal);
            if (!roll.has_value()) {
                result.status =
                    NativeFreeMapItemGenerationStatus::game_random_unavailable;
                return result;
            }
            ++result.randomDrawCounts[stateIndex];
            ++result.totalRandomDrawCount;
            result.randomRolls[stateIndex][static_cast<std::size_t>(slot)] =
                *roll;
            if (*roll < 0 || *roll >= remainingTotal) {
                result.status =
                    NativeFreeMapItemGenerationStatus::random_value_out_of_range;
                return result;
            }

            std::int32_t cumulativeWeight = 0;
            std::int32_t selectedItemId = -1;
            for (std::size_t candidate = 0;
                 candidate < kItemCandidateCount; ++candidate) {
                cumulativeWeight += remainingWeights[candidate];
                if (*roll < cumulativeWeight) {
                    selectedItemId = static_cast<std::int32_t>(candidate);
                    break;
                }
            }
            if (selectedItemId < 0) {
                result.status =
                    NativeFreeMapItemGenerationStatus::weighted_selection_failed;
                return result;
            }

            result.inventory[stateIndex][static_cast<std::size_t>(slot)] =
                selectedItemId;
            const std::size_t selectedIndex =
                static_cast<std::size_t>(selectedItemId);
            remainingTotal -= remainingWeights[selectedIndex];
            remainingWeights[selectedIndex] = 0;
            ++result.totalItemsGenerated;
        }
    }

    result.status = NativeFreeMapItemGenerationStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
