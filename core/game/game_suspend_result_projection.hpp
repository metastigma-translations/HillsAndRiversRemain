#pragma once

// Typed, lossless interpretation of the process-18 four-word Result suspend
// component. The repository has no portable Result scene owner yet, so this
// file exposes a restore projection/action plan rather than mutating a scene.

#include "game_suspend_payload.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct GameSuspendResultProjection {
    std::array<std::int32_t, 4> rawWords{};

    // Result::setPreSuspendSaveData(input) receives the first word before
    // Game::toResultScene() is called.
    std::int32_t preSuspendSaveValueC74{0};

    // Result::setSuspendSaveData(input + 1):
    // word 1 is normalized to Result +0xC94;
    // word 2, when nonzero, sets +0xC80/+0xC88/+0xC89 to 1, but zero does
    // not clear those three bytes;
    // word 3 is normalized to Result +0xC9C.
    bool saveFlagC94{false};
    bool setThreeResultFlagsC80C88C89{false};
    bool resultFlagC9C{false};
};

enum class GameSuspendResultProjectionStatus {
    success,
    result_component_not_present,
    invalid_result_component_layout
};

[[nodiscard]] inline std::optional<GameSuspendResultProjection>
decodeGameSuspendResultProjection(
    const GameSuspendPayload& payload,
    GameSuspendResultProjectionStatus* status = nullptr) noexcept
{
    if (status != nullptr) {
        *status = GameSuspendResultProjectionStatus::success;
    }

    const auto range = payload.resultRange();
    if (!range.has_value()) {
        if (status != nullptr) {
            *status = GameSuspendResultProjectionStatus::result_component_not_present;
        }
        return std::nullopt;
    }

    const auto& words = payload.words();
    if (range->count != 4u ||
        range->offset != kGameSuspendFixedWordCount ||
        range->endOffset() > words.size()) {
        if (status != nullptr) {
            *status = GameSuspendResultProjectionStatus::invalid_result_component_layout;
        }
        return std::nullopt;
    }

    GameSuspendResultProjection projection{};
    for (std::size_t index = 0; index < projection.rawWords.size(); ++index) {
        projection.rawWords[index] = words[range->offset + index];
    }

    projection.preSuspendSaveValueC74 = projection.rawWords[0];
    projection.saveFlagC94 = projection.rawWords[1] != 0;
    projection.setThreeResultFlagsC80C88C89 = projection.rawWords[2] != 0;
    projection.resultFlagC9C = projection.rawWords[3] != 0;
    return projection;
}

} // namespace hills_and_rivers::game
