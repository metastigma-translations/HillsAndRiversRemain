#pragma once

// Pure snapshot transition for the generic process-9 effect timer pass.
// Call only after TurnEndFunc's network-client early-return gate.

#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

inline constexpr std::size_t kGameTurnEffectCounterCount = 10;
inline constexpr std::size_t kGameTurnPerPassEffectCounterCount = 5;

struct GameTurnEffectTimerPassSnapshot {
    std::array<
        std::array<std::int32_t,kGameTurnEffectCounterCount>,
        kStateCount> stateEffectCounters{};
    std::array<std::int32_t,kBaseCount> baseShieldDurations{};
};

struct GameTurnEffectTimerPassResult {
    GameTurnEffectTimerPassSnapshot next{};
    // A true entry means STATE_DATA +0x3C[0] changed from 1 to 0.
    // The caller must then recalculate moving armies with SetArmySpeed(...,false).
    std::array<bool,kStateCount> speedUpExpired{};
    // Expired shield rows are returned in ascending BASE_DATA index order.
    std::array<std::int32_t,kBaseCount> expiredShieldBaseIndices{};
    std::size_t expiredShieldCount{0};
};

// Mirrors the value transitions in TurnEndFunc's generic per-pass timer work.
// It does not own Game state and never reads or fabricates unavailable fields.
[[nodiscard]] inline GameTurnEffectTimerPassResult
advanceGameTurnEffectTimers(
    const GameTurnEffectTimerPassSnapshot& snapshot) noexcept
{
    GameTurnEffectTimerPassResult result{};
    result.next = snapshot;
    result.expiredShieldBaseIndices.fill(-1);

    // Categories 0..4 are the five process-pass counters:
    // Speed-up, Battle, Offense, Defense and Hold.
    // Slots 5/6/9 are not active duration fields; 7/8 use logical turns.
    for (std::size_t state = 0; state < kStateCount; ++state) {
        const std::int32_t speedBefore = snapshot.stateEffectCounters[state][0];

        for (std::size_t slot = 0;
             slot < kGameTurnPerPassEffectCounterCount;
             ++slot) {
            std::int32_t& value = result.next.stateEffectCounters[state][slot];
            if (value > 0) {
                --value;
            }
        }

        result.speedUpExpired[state] =
            speedBefore > 0 &&
            result.next.stateEffectCounters[state][0] == 0;
    }

    // Shield is stored per base at BASE_DATA +0x30, not in STATE_DATA.
    // The native pass scans all base rows and decrements positive values.
    for (std::size_t base = 0; base < kBaseCount; ++base) {
        const std::int32_t before = snapshot.baseShieldDurations[base];
        if (before <= 0) continue;

        const std::int32_t after = before - 1;
        result.next.baseShieldDurations[base] = after;
        if (after == 0) {
            result.expiredShieldBaseIndices[result.expiredShieldCount++] =
                static_cast<std::int32_t>(base);
        }
    }

    return result;
}

} // namespace hills_and_rivers::game
