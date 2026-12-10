#pragma once

#include <array>
#include <cstddef>

namespace hills_and_rivers::progression {

inline constexpr std::size_t kFreeMapCount = 40;

using MapFlags = std::array<bool, kFreeMapCount>;

struct MapPair {
    std::size_t first;
    std::size_t second;
};

// Visual Free Map list position -> actual map ID.
// These are the IDs used by Stage, NewStage, and Achievement::FreeMap.
inline constexpr std::array<std::size_t, kFreeMapCount>
    kVisualOrderToMapId{{
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
        24, 28, 14, 34, 38, 30, 35, 33, 26, 32,
        11, 29, 10, 31, 21, 36, 37, 27, 25, 12,
        39, 22, 23, 19, 16, 20, 13, 15, 17, 18
    }};

// The nine pairs formerly sold through StoreKit, in visual Free Map order.
// The payloads are already local in freemap.dat; access is now progression-based.
inline constexpr std::array<MapPair, 9> kFormerIapPairs{{
    {10, 31}, {21, 36}, {37, 27},
    {25, 12}, {39, 22}, {23, 19},
    {16, 20}, {13, 15}, {17, 18}
}};

// The final ordinary free pair that must be first-cleared before the first
// former-IAP pair becomes playable: visual positions 20 and 21.
inline constexpr MapPair kPrerequisiteForFirstFormerIapPair{11, 29};

[[nodiscard]] constexpr bool isValidMapId(std::size_t mapId) noexcept {
    return mapId < kFreeMapCount;
}

[[nodiscard]] inline bool pairFirstCleared(
    const MapFlags& firstClear,
    const MapPair& pair) noexcept
{
    return isValidMapId(pair.first)
        && isValidMapId(pair.second)
        && firstClear[pair.first]
        && firstClear[pair.second];
}

// Recompute playable Stage flags without trusting the legacy bulk-unlock bits.
//
// For IDs 0..39 outside the nine former-IAP pairs, the caller's existing
// availability is preserved. For each former-IAP pair, availability is
// overwritten from first-clear progress:
//   pair 0 requires the ordinary free pair at visual positions 20..21;
//   pair N requires both maps in former-IAP pair N-1 to be first-cleared.
//
// This intentionally ignores stored Stage bits for all 18 former-IAP maps,
// because the original releasePurchaseMap() set all 18 bits at once even
// when their IAP receipt flags were false.
//
// This function is pure: it does not mutate either input array, does not
// touch NewStage notification flags, and performs no platform/store calls.
[[nodiscard]] inline MapFlags reconcileFreeMapAvailability(
    const MapFlags& storedAvailability,
    const MapFlags& firstClear) noexcept
{
    MapFlags result = storedAvailability;

    for (std::size_t pairIndex = 0; pairIndex < kFormerIapPairs.size(); ++pairIndex) {
        const MapPair prerequisite = pairIndex == 0
            ? kPrerequisiteForFirstFormerIapPair
            : kFormerIapPairs[pairIndex - 1];

        const bool unlocked = pairFirstCleared(firstClear, prerequisite);
        const MapPair current = kFormerIapPairs[pairIndex];

        result[current.first] = unlocked;
        result[current.second] = unlocked;
    }

    return result;
}


// Minimal portable projection of the three save arrays needed by Free Map.
// This deliberately models logical values, not the legacy iOS byte codec.
struct FreeMapSaveState {
    MapFlags stageAvailable{};
    MapFlags newStagePending{};
    MapFlags firstClear{};
};

struct ProgressionDelta {
    bool firstClearRecorded{false};
    MapFlags newlyUnlocked{};
};

// Startup/load migration:
// - Recompute the 18 former-IAP availability entries from first-clear data.
// - Clear stale NewStage notifications for former-IAP entries that remain locked.
// - Preserve pending notifications for genuinely unlocked entries.
// - Do not synthesize notifications merely because an old save is being migrated.
// - Preserve all Stage/NewStage values outside the former-IAP pairs.
inline void reconcileFreeMapSaveState(FreeMapSaveState& state) noexcept {
    state.stageAvailable =
        reconcileFreeMapAvailability(state.stageAvailable, state.firstClear);

    for (const MapPair& pair : kFormerIapPairs) {
        if (!state.stageAvailable[pair.first]) {
            state.newStagePending[pair.first] = false;
        }
        if (!state.stageAvailable[pair.second]) {
            state.newStagePending[pair.second] = false;
        }
    }
}

// Apply one newly recorded map first-clear, then release the next pair if
// this clear completes its immediately preceding pair. The current pair is
// unlocked based on first-clear records, never based on stale Stage bits.
//
// Call reconcileFreeMapSaveState() once when loading/migrating an old save,
// then call this function when a result screen records a first clear.
[[nodiscard]] inline ProgressionDelta recordMapFirstClear(
    FreeMapSaveState& state,
    std::size_t actualMapId) noexcept
{
    ProgressionDelta delta{};

    if (!isValidMapId(actualMapId) || state.firstClear[actualMapId]) {
        return delta;
    }

    delta.firstClearRecorded = true;

    const MapFlags previouslyUnlocked =
        reconcileFreeMapAvailability(state.stageAvailable, state.firstClear);

    state.firstClear[actualMapId] = true;

    const MapFlags nowUnlocked =
        reconcileFreeMapAvailability(state.stageAvailable, state.firstClear);

    for (std::size_t mapId = 0; mapId < kFreeMapCount; ++mapId) {
        if (previouslyUnlocked[mapId] || !nowUnlocked[mapId]) {
            continue;
        }

        // Only IDs in the former-IAP pairs can newly unlock in this helper.
        state.stageAvailable[mapId] = true;
        state.newStagePending[mapId] = true;
        delta.newlyUnlocked[mapId] = true;
    }

    // Keep all former-IAP availability derived from achievement progress.
    // In particular, do not allow stale legacy Stage=true bits to survive
    // for a pair that has not yet been earned.
    for (const MapPair& pair : kFormerIapPairs) {
        state.stageAvailable[pair.first] = nowUnlocked[pair.first];
        state.stageAvailable[pair.second] = nowUnlocked[pair.second];

        if (!nowUnlocked[pair.first]) {
            state.newStagePending[pair.first] = false;
        }
        if (!nowUnlocked[pair.second]) {
            state.newStagePending[pair.second] = false;
        }
    }

    return delta;
}


inline constexpr std::size_t kFreeMapSlotsPerPage = 6;

enum class FreeMapSelectionAction {
    invalid_position,
    locked,
    open_details
};

struct FreeMapSelection {
    FreeMapSelectionAction action{FreeMapSelectionAction::invalid_position};
    std::size_t actualMapId{0};
};

// Resolve a visual page/slot selection to the only two valid outcomes in the
// non-IAP portable UI: locked, or open map details. There is intentionally no
// BuyMap/StoreKit route.
//
// Availability is derived again from first-clear achievements for the 18
// former-IAP entries, so stale bulk-release Stage bits in a legacy save cannot
// send an unpaid map into the details/gameplay path.
[[nodiscard]] inline FreeMapSelection resolveFreeMapSelection(
    const FreeMapSaveState& state,
    std::size_t page,
    std::size_t slot) noexcept
{
    if (slot >= kFreeMapSlotsPerPage || page >= 7) {
        return {};
    }

    const std::size_t visualPosition = page * kFreeMapSlotsPerPage + slot;
    if (visualPosition >= kFreeMapCount) {
        return {};
    }

    const std::size_t actualMapId = kVisualOrderToMapId[visualPosition];
    const MapFlags available =
        reconcileFreeMapAvailability(state.stageAvailable, state.firstClear);

    return {
        available[actualMapId]
            ? FreeMapSelectionAction::open_details
            : FreeMapSelectionAction::locked,
        actualMapId
    };
}

} // namespace hills_and_rivers::progression
