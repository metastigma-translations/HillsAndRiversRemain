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

} // namespace hills_and_rivers::progression
