#pragma once

// Lossless typed view of the ten-word Game +0xA854 result-tier history array.
// This is part of the fixed Game prefix, not the process-18 Result tail.
#include "game_suspend_payload.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct GameSuspendResultTierHistoryProjection {
    std::array<std::int32_t, kGameSuspendResultTierHistoryWordCount> values{};
};

enum class GameSuspendResultTierHistoryProjectionStatus {
    success,
    fixed_prefix_unavailable,
    invalid_tier_history_layout
};

[[nodiscard]] inline std::optional<GameSuspendResultTierHistoryProjection>
decodeGameSuspendResultTierHistoryProjection(
    const GameSuspendPayload& payload,
    GameSuspendResultTierHistoryProjectionStatus* status = nullptr) noexcept {
    if (status != nullptr) {
        *status = GameSuspendResultTierHistoryProjectionStatus::success;
    }

    const auto range = payload.resultTierHistoryRange();
    if (payload.wordCount() < kGameSuspendGamePrefixWordCount) {
        if (status != nullptr) {
            *status = GameSuspendResultTierHistoryProjectionStatus::fixed_prefix_unavailable;
        }
        return std::nullopt;
    }
    if (range.offset != kGameSuspendResultTierHistoryOffset ||
        range.count != kGameSuspendResultTierHistoryWordCount ||
        range.endOffset() > payload.gamePrefixRange().endOffset() ||
        range.endOffset() > payload.words().size()) {
        if (status != nullptr) {
            *status = GameSuspendResultTierHistoryProjectionStatus::invalid_tier_history_layout;
        }
        return std::nullopt;
    }

    GameSuspendResultTierHistoryProjection projection{};
    for (std::size_t index = 0; index < projection.values.size(); ++index) {
        projection.values[index] = payload.words()[range.offset + index];
    }
    return projection;
}

} // namespace hills_and_rivers::game
