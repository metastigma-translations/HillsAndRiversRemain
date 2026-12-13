#pragma once

// Lossless typed projection of the two count-prefixed OverrideMap coordinate
// vectors in the non-18 outer Game suspend tail. This stores pairs only; it
// does not replay mapReWrite/mapFill because no portable owner for those
// native map-edit operations is registered yet.

#include "game_suspend_payload.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

using OverrideMapCoordinate = std::array<std::int32_t, 2>;

struct GameSuspendOverrideMapSnapshot {
    std::vector<OverrideMapCoordinate> first{};
    std::vector<OverrideMapCoordinate> second{};
};

enum class GameSuspendOverrideMapRestoreStatus {
    restored,
    result_branch_has_no_override_map,
    invalid_coordinate_word_count,
    coordinate_range_out_of_bounds
};

[[nodiscard]] inline GameSuspendOverrideMapRestoreStatus
restoreOverrideMapSnapshotFromGameSuspendPayload(
    GameSuspendOverrideMapSnapshot& snapshot,
    const GameSuspendPayload& payload)
{
    const auto firstRange = payload.overrideMapFirstCoordinateWordsRange();
    const auto secondRange = payload.overrideMapSecondCoordinateWordsRange();
    if (!firstRange.has_value() || !secondRange.has_value()) {
        return GameSuspendOverrideMapRestoreStatus::result_branch_has_no_override_map;
    }

    const auto& words = payload.words();
    if ((firstRange->count % 2u) != 0u ||
        (secondRange->count % 2u) != 0u) {
        return GameSuspendOverrideMapRestoreStatus::invalid_coordinate_word_count;
    }
    if (firstRange->endOffset() > words.size() ||
        secondRange->endOffset() > words.size()) {
        return GameSuspendOverrideMapRestoreStatus::coordinate_range_out_of_bounds;
    }

    GameSuspendOverrideMapSnapshot restored{};
    restored.first.reserve(firstRange->count / 2u);
    restored.second.reserve(secondRange->count / 2u);

    for (std::size_t offset = 0; offset < firstRange->count; offset += 2u) {
        const std::size_t start = firstRange->offset + offset;
        restored.first.push_back({{words[start], words[start + 1u]}});
    }
    for (std::size_t offset = 0; offset < secondRange->count; offset += 2u) {
        const std::size_t start = secondRange->offset + offset;
        restored.second.push_back({{words[start], words[start + 1u]}});
    }

    snapshot = std::move(restored);
    return GameSuspendOverrideMapRestoreStatus::restored;
}

} // namespace hills_and_rivers::game
