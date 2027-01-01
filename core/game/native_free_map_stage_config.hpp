#pragma once

#include "free_map_item_inventory_runtime.hpp"

#include <cstdint>
#include <cstddef>

namespace hills_and_rivers::game {

inline constexpr std::int32_t kNativeFreeMapMinimumDifficultyIndex = 0;
inline constexpr std::int32_t kNativeFreeMapMaximumDifficultyIndex = 4;
inline constexpr std::int32_t kNativeFreeMapMinimumInitialItemCount = 0;
inline constexpr std::int32_t kNativeFreeMapMaximumInitialItemCount =
    kNativeFreeMapInventorySlotCount;

struct NativeFreeMapStageConfigSelection {
    std::int32_t difficultyIndex{kNativeFreeMapDefaultDifficultyIndex};
    std::int32_t initialItemCount{2};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return difficultyIndex >= kNativeFreeMapMinimumDifficultyIndex &&
            difficultyIndex <= kNativeFreeMapMaximumDifficultyIndex &&
            initialItemCount >= kNativeFreeMapMinimumInitialItemCount &&
            initialItemCount <= kNativeFreeMapMaximumInitialItemCount;
    }

    [[nodiscard]] constexpr bool adjustDifficulty(
        std::int32_t delta) noexcept {
        if (!valid() || delta == 0) return false;
        const std::int32_t next = difficultyIndex + (delta > 0 ? 1 : -1);
        if (next < kNativeFreeMapMinimumDifficultyIndex ||
            next > kNativeFreeMapMaximumDifficultyIndex) {
            return false;
        }
        difficultyIndex = next;
        return true;
    }

    [[nodiscard]] constexpr bool adjustInitialItemCount(
        std::int32_t delta) noexcept {
        if (!valid() || delta == 0) return false;
        const std::int32_t next = initialItemCount + (delta > 0 ? 1 : -1);
        if (next < kNativeFreeMapMinimumInitialItemCount ||
            next > kNativeFreeMapMaximumInitialItemCount) {
            return false;
        }
        initialItemCount = next;
        return true;
    }
};

[[nodiscard]] constexpr NativeFreeMapStageConfigSelection
nativeDefaultFreeMapStageConfig(std::size_t mapId) noexcept {
    return {
        kNativeFreeMapDefaultDifficultyIndex,
        nativeDefaultFreeMapInitialItemCount(mapId)
    };
}

} // namespace hills_and_rivers::game
