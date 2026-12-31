#pragma once

#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kNativeCannonTargetCandidateCapacity = 8u;

// Recovered from the ARMv6 and ARMv7 GetBombardTarget rodata table. The
// source base is the center cell; rows/columns are visited in ascending order.
inline constexpr std::array<std::array<std::uint8_t, 7>, 7>
    kNativeCannonTargetMask{{
        {{0, 0, 0, 0, 0, 0, 0}},
        {{0, 0, 0, 1, 0, 0, 0}},
        {{0, 0, 0, 1, 0, 0, 0}},
        {{0, 1, 1, 0, 1, 1, 0}},
        {{0, 0, 0, 1, 0, 0, 0}},
        {{0, 0, 0, 1, 0, 0, 0}},
        {{0, 0, 0, 0, 0, 0, 0}}
    }};

enum class NativeCannonTargetStatus {
    success,
    invalid_source_base,
    source_base_unavailable,
    candidate_base_unavailable,
    source_team_unavailable,
    candidate_team_unavailable,
    game_random_unavailable,
    random_value_out_of_range
};

struct NativeCannonTargetResult {
    NativeCannonTargetStatus status{NativeCannonTargetStatus::success};
    std::int32_t sourceBaseIndex{-1};
    std::array<std::int32_t, kNativeCannonTargetCandidateCapacity>
        candidateBaseIndices{};
    std::size_t candidateCount{0u};
    std::int32_t selectedTargetBaseIndex{-1};
    std::int32_t randomBound{0};
    std::int32_t randomRoll{-1};
    bool randomDrawConsumed{false};

    NativeCannonTargetResult() noexcept {
        candidateBaseIndices.fill(-1);
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeCannonTargetStatus::success;
    }
};

using NativeCannonRandomCallback =
    std::function<std::optional<std::int32_t>(std::int32_t)>;

// Portable Scene::Game::GetBombardTarget(int). The 7x7 mask is identical in
// ARMv6 and ARMv7; only the eight marked cells are visited. Native IsUnion
// semantics are preserved: equal owners and equal teams are excluded, while
// neutral owners (-1) and non-allied owners remain candidates.
[[nodiscard]] inline NativeCannonTargetResult nativeGetBombardTarget(
    const MapRouteRuntime& mapRuntime,
    std::int32_t sourceBaseIndex,
    const NativeCannonRandomCallback& random) {
    NativeCannonTargetResult result{};
    result.sourceBaseIndex = sourceBaseIndex;

    if (sourceBaseIndex < 0 ||
        sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeCannonTargetStatus::invalid_source_base;
        return result;
    }

    const BaseRuntimeRecord* source =
        mapRuntime.baseRuntime().base(sourceBaseIndex);
    if (source == nullptr) {
        result.status = NativeCannonTargetStatus::source_base_unavailable;
        return result;
    }

    const std::int32_t sourceRow = sourceBaseIndex / 10;
    const std::int32_t sourceColumn = sourceBaseIndex % 10;

    // GetBombardTarget compares (sourceRow - 3) as an unsigned value with
    // board row 9 before entering the mask loop. A Cannon in rows 0..2
    // therefore produces no candidates; this is not a clipped 7x7 search.
    if (sourceRow < 3) return result;

    for (std::size_t maskRow = 0;
         maskRow < kNativeCannonTargetMask.size(); ++maskRow) {
        const std::int32_t candidateRow =
            sourceRow + static_cast<std::int32_t>(maskRow) - 3;
        if (candidateRow < 0 ||
            candidateRow >= static_cast<std::int32_t>(kMapSideLength)) {
            continue;
        }

        for (std::size_t maskColumn = 0;
             maskColumn < kNativeCannonTargetMask[maskRow].size();
             ++maskColumn) {
            if (kNativeCannonTargetMask[maskRow][maskColumn] == 0u) {
                continue;
            }

            const std::int32_t candidateColumn =
                sourceColumn + static_cast<std::int32_t>(maskColumn) - 3;
            if (candidateColumn < 0 ||
                candidateColumn >= static_cast<std::int32_t>(kMapSideLength)) {
                continue;
            }

            const std::int32_t candidateIndex =
                candidateRow * static_cast<std::int32_t>(kMapSideLength) +
                candidateColumn;
            const BaseRuntimeRecord* candidate =
                mapRuntime.baseRuntime().base(candidateIndex);
            if (candidate == nullptr) {
                result.status =
                    NativeCannonTargetStatus::candidate_base_unavailable;
                return result;
            }

            // Native code requires a nonempty BASE_DATA type. A neutral
            // owner (-1) is appended immediately, without IsUnion.
            if (candidate->baseTypeIndex == -1) continue;

            const std::int32_t sourceOwner = source->ownerStateIndex;
            const std::int32_t candidateOwner = candidate->ownerStateIndex;
            if (candidateOwner != -1) {
                if (sourceOwner == candidateOwner) continue;

                bool allied = false;
                if (sourceOwner != -1) {
                    if (sourceOwner < 0 ||
                        sourceOwner >= static_cast<std::int32_t>(kStateCount)) {
                        result.status =
                            NativeCannonTargetStatus::source_team_unavailable;
                        return result;
                    }
                    if (candidateOwner < 0 ||
                        candidateOwner >= static_cast<std::int32_t>(kStateCount)) {
                        result.status =
                            NativeCannonTargetStatus::candidate_team_unavailable;
                        return result;
                    }

                    const auto sourceTeam =
                        mapRuntime.stateDataRuntime().teamIndex(sourceOwner);
                    if (!sourceTeam.has_value()) {
                        result.status =
                            NativeCannonTargetStatus::source_team_unavailable;
                        return result;
                    }
                    const auto candidateTeam =
                        mapRuntime.stateDataRuntime().teamIndex(candidateOwner);
                    if (!candidateTeam.has_value()) {
                        result.status =
                            NativeCannonTargetStatus::candidate_team_unavailable;
                        return result;
                    }
                    allied = *sourceTeam == *candidateTeam;
                }

                if (allied) continue;
            }
            if (result.candidateCount >= result.candidateBaseIndices.size()) {
                // The recovered 7x7 mask contains exactly eight marked cells.
                result.status =
                    NativeCannonTargetStatus::candidate_base_unavailable;
                return result;
            }
            result.candidateBaseIndices[result.candidateCount++] =
                candidateIndex;
        }
    }

    if (result.candidateCount == 0u) return result;

    result.randomBound = static_cast<std::int32_t>(result.candidateCount);
    if (!random) {
        result.status = NativeCannonTargetStatus::game_random_unavailable;
        return result;
    }
    const auto roll = random(result.randomBound);
    if (!roll.has_value()) {
        result.status = NativeCannonTargetStatus::game_random_unavailable;
        return result;
    }
    if (*roll < 0 || *roll >= result.randomBound) {
        result.status = NativeCannonTargetStatus::random_value_out_of_range;
        return result;
    }

    result.randomRoll = *roll;
    result.randomDrawConsumed = true;
    result.selectedTargetBaseIndex =
        result.candidateBaseIndices[static_cast<std::size_t>(*roll)];
    return result;
}


enum class NativeCannonTurnEndStatus {
    success,
    base_record_unavailable,
    counter_unavailable,
    counter_write_failed,
    target_selection_failed,
    target_write_failed
};

struct NativeCannonTurnEndSourceResult {
    std::int32_t sourceBaseIndex{-1};
    std::int32_t counterBefore{0};
    std::int32_t counterAfter{0};
    bool targetSelectionTriggered{false};
    NativeCannonTargetResult target{};
};

struct NativeCannonTurnEndResult {
    NativeCannonTurnEndStatus status{NativeCannonTurnEndStatus::success};
    std::array<NativeCannonTurnEndSourceResult, kBaseCount> sources{};
    std::size_t cannonSourceCount{0u};
    std::size_t targetSelectionCount{0u};
    std::size_t selectedTargetCount{0u};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeCannonTurnEndStatus::success;
    }
};

// BASE_DATA +0x24 is incremented with 32-bit ARM wrap semantics. A positive
// result immediately resets to zero and runs GetBombardTarget; a nonpositive
// result retains the incremented value and leaves +0x28 untouched.
[[nodiscard]] inline NativeCannonTurnEndResult
runNativeCannonTurnEndTargetPass(
    MapRouteRuntime& mapRuntime,
    const NativeCannonRandomCallback& random) {
    NativeCannonTurnEndResult result{};

    for (std::size_t index = 0; index < kBaseCount; ++index) {
        const auto* base = mapRuntime.baseRuntime().base(
            static_cast<std::int32_t>(index));
        if (base == nullptr) {
            result.status =
                NativeCannonTurnEndStatus::base_record_unavailable;
            return result;
        }
        if (base->baseTypeIndex != 4) continue;

        NativeCannonTurnEndSourceResult& source =
            result.sources[result.cannonSourceCount++];
        source.sourceBaseIndex = static_cast<std::int32_t>(index);
        if (!base->turnEndCounter24.has_value()) {
            result.status = NativeCannonTurnEndStatus::counter_unavailable;
            return result;
        }

        source.counterBefore = *base->turnEndCounter24;
        std::uint32_t counterBits = 0u;
        static_assert(sizeof(counterBits) == sizeof(source.counterBefore),
                      "unexpected native int32 width");
        std::memcpy(&counterBits, &source.counterBefore, sizeof(counterBits));
        ++counterBits;
        std::memcpy(&source.counterAfter, &counterBits,
                    sizeof(source.counterAfter));

        if (!mapRuntime.setBaseTurnEndCounter24(
                static_cast<std::int32_t>(index), source.counterAfter)) {
            result.status =
                NativeCannonTurnEndStatus::counter_write_failed;
            return result;
        }
        if (source.counterAfter <= 0) continue;

        source.counterAfter = 0;
        if (!mapRuntime.setBaseTurnEndCounter24(
                static_cast<std::int32_t>(index), 0)) {
            result.status =
                NativeCannonTurnEndStatus::counter_write_failed;
            return result;
        }

        source.targetSelectionTriggered = true;
        ++result.targetSelectionCount;
        source.target = nativeGetBombardTarget(
            mapRuntime,
            static_cast<std::int32_t>(index),
            random);
        if (!source.target) {
            result.status =
                NativeCannonTurnEndStatus::target_selection_failed;
            return result;
        }
        if (!mapRuntime.setBaseCannonTargetIndex28(
                static_cast<std::int32_t>(index),
                source.target.selectedTargetBaseIndex)) {
            result.status =
                NativeCannonTurnEndStatus::target_write_failed;
            return result;
        }
        if (source.target.selectedTargetBaseIndex >= 0) {
            ++result.selectedTargetCount;
        }
    }

    return result;
}

} // namespace hills_and_rivers::game
