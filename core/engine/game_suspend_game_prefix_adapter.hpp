#pragma once

// Two-phase projection of the 47-word Game-owned prefix in the outer suspend
// vector. Only fields with existing portable owners are applied to the
// GameEngineGlobalsSnapshot; every other serialized value remains explicit
// raw data in this projection.

#include "../game/game_suspend_payload.hpp"
#include "game_engine_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::engine {

inline constexpr std::int32_t kGameSuspendPrefixVersionWord0 = 1;
inline constexpr std::int32_t kGameSuspendPrefixVersionWord1 = 0;

struct GameSuspendGamePrefixProjection {
    std::array<std::int32_t, game::kGameSuspendGamePrefixWordCount> rawWords{};

    // Restored before GameStart(true), because LoadMapData(true) consumes the
    // current map index and GameStart retains the saved process selector.
    std::int32_t mapIndexA7E0{0};          // vector word 2
    std::int32_t processSelectorA844{0}; // vector word 3

    // Restored after GameStart(true), in native vector order.
    std::uint32_t enteredStateMaskA7EC{0}; // word 4
    std::int32_t difficultyIndexA7F0{0};  // word 5
    std::int32_t rawWordA7F4{0};          // word 6, semantic name unknown
    std::int32_t activeStateIndexA7E8{0}; // word 7
    std::int32_t turnCountA7F8{0};         // word 8
    std::int32_t rawWordA7FC{0};          // word 9, semantic name unknown
    std::int32_t stateLoopGateA850{0};    // word 10

    std::int32_t managerBgmSelector{0};   // word 11, Manager +0x3C
    std::int32_t normalizedWordA87C{0};  // word 12, native 4-or-0 projection
    std::int32_t rawWordA884{0};          // word 13
    std::int32_t matchArmyIndexA800{0};   // word 14
    std::uint8_t rawByteA804{0};          // word 15, source LDRB
    std::array<std::int32_t, 2> lossCountersA808{{0, 0}}; // words 16–17
    std::int32_t rawWordA624{0};          // word 18
    std::array<bool, 4> ruinStateFlagsA810{{false, false, false, false}};
    std::array<std::int32_t, 5> rawArrayA814{};
    std::int32_t turnEndCountdownA744{0}; // word 28
    std::int32_t rawWordA82C{0};          // word 29
    std::uint8_t normalizedByteA828{0};   // word 30, native nonzero -> 1
    std::int32_t rawWordA84C{0};          // word 31
    std::array<std::int32_t, 5> rawArrayA830{};
    std::array<std::int32_t, 10> rawArrayA854{};

    [[nodiscard]] std::int32_t bgmSelectorForResume() const noexcept {
        // suspendLoad() substitutes literal 3 for the process-8 resume branch.
        return processSelectorA844 == 8 ? 3 : managerBgmSelector;
    }
};

enum class GameSuspendGamePrefixStatus {
    success,
    invalid_fixed_prefix,
    unsupported_version_marker
};

[[nodiscard]] inline std::optional<GameSuspendGamePrefixProjection>
decodeGameSuspendGamePrefix(
    const game::GameSuspendPayload& payload,
    GameSuspendGamePrefixStatus* status = nullptr) noexcept
{
    if (status != nullptr) *status = GameSuspendGamePrefixStatus::success;
    const auto range = payload.gamePrefixRange();
    const auto& words = payload.words();
    if (range.offset != 0u ||
        range.count != game::kGameSuspendGamePrefixWordCount ||
        range.endOffset() > words.size()) {
        if (status != nullptr) *status = GameSuspendGamePrefixStatus::invalid_fixed_prefix;
        return std::nullopt;
    }
    if (words[0] != kGameSuspendPrefixVersionWord0 ||
        words[1] != kGameSuspendPrefixVersionWord1) {
        if (status != nullptr) *status = GameSuspendGamePrefixStatus::unsupported_version_marker;
        return std::nullopt;
    }

    GameSuspendGamePrefixProjection projection{};
    for (std::size_t index = 0; index < projection.rawWords.size(); ++index) {
        projection.rawWords[index] = words[index];
    }

    const auto& w = projection.rawWords;
    projection.mapIndexA7E0 = w[2];
    projection.processSelectorA844 = w[3];
    projection.enteredStateMaskA7EC = static_cast<std::uint32_t>(w[4]);
    projection.difficultyIndexA7F0 = w[5];
    projection.rawWordA7F4 = w[6];
    projection.activeStateIndexA7E8 = w[7];
    projection.turnCountA7F8 = w[8];
    projection.rawWordA7FC = w[9];
    projection.stateLoopGateA850 = w[10];

    projection.managerBgmSelector = w[11];
    projection.normalizedWordA87C = w[12];
    projection.rawWordA884 = w[13];
    projection.matchArmyIndexA800 = w[14];
    projection.rawByteA804 = static_cast<std::uint8_t>(w[15] & 0xFF);
    projection.lossCountersA808 = {{w[16], w[17]}};
    projection.rawWordA624 = w[18];

    for (std::size_t i = 0; i < projection.ruinStateFlagsA810.size(); ++i) {
        projection.ruinStateFlagsA810[i] = w[19u + i] != 0;
    }
    for (std::size_t i = 0; i < projection.rawArrayA814.size(); ++i) {
        projection.rawArrayA814[i] = w[23u + i];
    }

    projection.turnEndCountdownA744 = w[28];
    projection.rawWordA82C = w[29];
    projection.normalizedByteA828 = w[30] != 0 ? 1u : 0u;
    projection.rawWordA84C = w[31];
    for (std::size_t i = 0; i < projection.rawArrayA830.size(); ++i) {
        projection.rawArrayA830[i] = w[32u + i];
    }
    for (std::size_t i = 0; i < projection.rawArrayA854.size(); ++i) {
        projection.rawArrayA854[i] = w[37u + i];
    }

    return projection;
}

// Phase 1: apply only the two words that suspendLoad restores before the
// GameStart(true) call. The caller must then perform its map/GameStart path.
inline void applyGameSuspendPrefixBeforeGameStart(
    GameEngineGlobalsSnapshot& globals,
    const GameSuspendGamePrefixProjection& prefix) noexcept
{
    globals.game.mapIndexA7E0 = prefix.mapIndexA7E0;
    globals.game.processSelector = prefix.processSelectorA844;
}

// Phase 2: apply only fields with existing GameEngine/MapRoute owners, after
// GameStart(true) and the caller's initialized map/runtime projection. Raw
// A624/A7F4/A7FC/A87C/A884/A804/A82C/A828/A84C/A814/A830/A854 values remain
// available in the prefix object and are not written into guessed fields.
inline void applyGameSuspendPrefixAfterGameStart(
    GameEngineGlobalsSnapshot& globals,
    const GameSuspendGamePrefixProjection& prefix) noexcept
{
    globals.game.enteredStateMaskA7EC = prefix.enteredStateMaskA7EC;
    globals.game.difficultyIndexA7F0 = prefix.difficultyIndexA7F0;
    globals.game.rawWordA7F4 = prefix.rawWordA7F4;
    globals.game.activeStateIndexA7E8 = prefix.activeStateIndexA7E8;
    globals.game.turnCountA7F8 = prefix.turnCountA7F8;
    globals.game.rawWordA7FC = prefix.rawWordA7FC;
    globals.game.stateLoopGateA850 = prefix.stateLoopGateA850;
    globals.game.ruinStateFlagsA810 = prefix.ruinStateFlagsA810;

    globals.sallyMode.activeStateIndex = prefix.activeStateIndexA7E8;
    globals.bombItem.matchArmyIndex = prefix.matchArmyIndexA800;
    globals.bombItem.lossCounters = prefix.lossCountersA808;
    globals.turnEndCountdownA744 = prefix.turnEndCountdownA744;
}

static_assert(game::kGameSuspendGamePrefixWordCount == 47u,
              "native Game suspend scalar prefix must contain 47 words");
static_assert(sizeof(std::int32_t) == 4,
              "native outer suspend words are signed 32-bit integers");

} // namespace hills_and_rivers::engine
