#pragma once

// Portable implementation of Scene::Game::GetImportantBase(state).
// The caller-facing ComputerMoveHead/MakeBaseList side effects are deliberately
// separate: this function builds the same owner-ordered candidate list and
// computes the ranking without writing STATE_DATA +0x04 or dispatching events.

#include "base_soldier_power_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

enum class NativeImportantBaseStatus {
    success,
    invalid_state_index,
    missing_general_index,
    invalid_general_index,
    missing_difficulty,
    invalid_difficulty,
    missing_owned_base_count,
    invalid_candidate_base_type,
    invalid_neighbor_base_type,
    invalid_neighbor_owner,
    missing_team_index,
    missing_neighbor,
    base_power_unavailable,
    passability_unavailable
};

struct NativeImportantBaseResult {
    NativeImportantBaseStatus status{NativeImportantBaseStatus::success};
    std::int32_t stateIndex{-1};
    std::int32_t generalId{-1};
    std::int32_t difficultyIndex{-1};
    std::int32_t ownedBaseCount{0};
    std::size_t candidateCount{0};
    std::array<std::int32_t, kBaseCount> candidateBaseIndices{};
    std::array<std::int32_t, kBaseCount> candidateScores{};
    std::int32_t selectedBaseIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeImportantBaseStatus::success;
    }
};

namespace native_important_base_detail {

struct PairWeight {
    std::int32_t first;
    std::int32_t second;
};

inline constexpr std::array<PairWeight, 8> kNeighborTypeWeights{{
    {23, 1}, {3, 20}, {50, 34}, {5, 7},
    {80, 50}, {0, 0}, {0, 0}, {0, 0}
}};

inline constexpr std::array<PairWeight, 8> kCandidateTypeWeights{{
    {0, 0}, {10, 5}, {8, 3}, {4, 1},
    {10, 2}, {8, 3}, {8, 2}, {0, 0}
}};

// m_generalDat row+0x0C. The table is compiled identically in the ARMv6 and
// ARMv7 slices; keep the raw column name because its gameplay label is unknown.
inline constexpr std::array<std::int32_t, 12> kGeneralDataPlus0C{{
    5, 10, 15, 24, 29, 34, 20, 21, 22, 23, 22, 0
}};

[[nodiscard]] inline std::int32_t truncDivide(
    std::int32_t numerator, std::int32_t denominator) noexcept {
    return numerator / denominator;
}

[[nodiscard]] inline std::int32_t maximum(
    std::int32_t left, std::int32_t right) noexcept {
    return left > right ? left : right;
}

[[nodiscard]] inline std::optional<bool> isUnion(
    const MapRouteRuntime& runtime,
    std::int32_t leftState,
    std::int32_t rightState) noexcept {
    if (leftState == rightState || leftState == -1 || rightState == -1) {
        return false;
    }
    if (leftState < 0 || leftState >= static_cast<std::int32_t>(kStateCount) ||
        rightState < 0 || rightState >= static_cast<std::int32_t>(kStateCount)) {
        return std::nullopt;
    }
    const auto leftTeam = runtime.stateDataRuntime().teamIndex(leftState);
    const auto rightTeam = runtime.stateDataRuntime().teamIndex(rightState);
    if (!leftTeam.has_value() || !rightTeam.has_value()) return std::nullopt;
    return *leftTeam == *rightTeam;
}

[[nodiscard]] inline NativeBaseSolPowResult basePower(
    const MapRouteRuntime& runtime,
    const SallyModeRuntimeState& sallyMode,
    const std::optional<std::uint32_t>& enteredStateMask,
    const std::optional<std::int32_t>& activeStateIndex,
    std::int32_t baseIndex,
    std::int32_t powerState,
    battle::NativeBattleSlice slice) noexcept {
    return getNativeBaseSolPow(
        runtime, sallyMode, enteredStateMask, activeStateIndex,
        baseIndex, powerState, slice);
}

} // namespace native_important_base_detail

namespace native_free_map_item_detail {

// Game::SetFreeItem indexes this table by STATE_DATA +0x14 General ID and
// scans 30 item candidates in each row. The original executable has 12 rows:
// ARMv6 VA 0xFFDBC and ARMv7 VA 0xFDDBC, both __const +0x7D4. All 360
// 32-bit weights (1440 bytes) match byte-for-byte across the two ARM slices.
// Do not read beyond row 11: the following constants are unrelated data.
inline constexpr std::size_t kGeneralIdCount = 12;
inline constexpr std::size_t kItemCandidateCount = 30;
using ItemWeightRow = std::array<std::int32_t, kItemCandidateCount>;
using ItemWeightTable = std::array<ItemWeightRow, kGeneralIdCount>;

inline constexpr ItemWeightTable kNativeItemWeights{{
    {{10,10,10,10,0,0,0,0,0,10,5,5,5,5,0,0,0,0,0,5,0,0,0,0,0,0,0,0,0,0}},
    {{20,5,10,10,0,0,0,0,0,5,10,3,5,5,0,0,0,0,0,3,0,0,0,0,0,0,0,0,0,0}},
    {{5,15,20,5,0,0,0,0,0,5,3,7,10,3,0,0,0,0,0,3,0,0,0,0,0,0,0,0,0,0}},
    {{5,0,5,10,0,0,0,0,10,20,3,0,3,5,0,0,0,0,5,10,0,0,0,0,0,0,0,0,0,0}},
    {{0,20,15,5,0,0,0,10,0,0,0,10,7,3,0,0,0,5,0,0,0,0,0,0,0,0,0,0,0,0}},
    {{10,5,0,0,10,20,0,0,0,5,5,3,0,0,5,10,0,0,0,3,0,0,0,0,0,0,0,0,0,0}},
    {{5,5,5,0,5,5,0,5,5,0,10,10,10,0,10,10,0,10,10,0,0,0,0,0,0,0,0,0,0,0}},
    {{10,10,10,0,0,0,0,0,0,0,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {{10,10,10,0,0,0,0,0,0,0,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {{0,10,10,10,0,0,0,0,0,0,0,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}},
    {{10,0,0,10,0,0,0,0,0,10,5,0,0,5,0,0,0,0,0,5,0,0,0,0,0,0,0,0,0,0}},
    {{0,10,10,10,0,0,0,0,0,0,0,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}}
}};

[[nodiscard]] inline std::optional<std::int32_t> itemWeight(
    std::int32_t generalId,
    std::int32_t itemCandidateIndex) noexcept {
    if (generalId < 0 ||
        generalId >= static_cast<std::int32_t>(kGeneralIdCount) ||
        itemCandidateIndex < 0 ||
        itemCandidateIndex >=
            static_cast<std::int32_t>(kItemCandidateCount)) {
        return std::nullopt;
    }
    return kNativeItemWeights[static_cast<std::size_t>(generalId)]
                             [static_cast<std::size_t>(itemCandidateIndex)];
}

[[nodiscard]] inline std::optional<std::int32_t> totalWeight(
    std::int32_t generalId) noexcept {
    if (generalId < 0 ||
        generalId >= static_cast<std::int32_t>(kGeneralIdCount)) {
        return std::nullopt;
    }
    std::int32_t total = 0;
    for (const std::int32_t weight :
         kNativeItemWeights[static_cast<std::size_t>(generalId)]) {
        total += weight;
    }
    return total;
}

[[nodiscard]] constexpr bool hasOnlyNonnegativeWeights() noexcept {
    for (const auto& row : kNativeItemWeights) {
        for (const std::int32_t weight : row) {
            if (weight < 0) return false;
        }
    }
    return true;
}

static_assert(kNativeItemWeights.size() == native_important_base_detail::kGeneralDataPlus0C.size(),
              "Free Map item weight rows must cover the native General ID table");
static_assert(kNativeItemWeights[0].size() == 30,
              "SetFreeItem scans thirty item candidates per General");
static_assert(hasOnlyNonnegativeWeights(),
              "the 12 native Free Map weight rows contain only nonnegative weights");

} // namespace native_free_map_item_detail

// Mirrors GetImportantBase(state) after MakeBaseList(state). MakeBaseList is
// the owner-equality scan over BASE_DATA[0..99], in ascending index order;
// no score or path sort is performed before the candidate pass.
[[nodiscard]] inline NativeImportantBaseResult getNativeImportantBase(
    const MapRouteRuntime& runtime,
    const SallyModeRuntimeState& sallyMode,
    const std::optional<std::uint32_t>& enteredStateMask,
    const std::optional<std::int32_t>& activeStateIndex,
    std::int32_t stateIndex,
    std::int32_t generalId,
    std::int32_t difficultyIndex,
    battle::NativeBattleSlice slice,
    const std::array<std::int32_t, kBaseCount>* orderedCandidateOverride = nullptr,
    std::size_t orderedCandidateCount = 0u) noexcept
{
    using namespace native_important_base_detail;

    NativeImportantBaseResult result{};
    result.stateIndex = stateIndex;
    result.generalId = generalId;
    result.difficultyIndex = difficultyIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeImportantBaseStatus::invalid_state_index;
        return result;
    }
    if (generalId < 0 ||
        generalId >= static_cast<std::int32_t>(kGeneralDataPlus0C.size())) {
        result.status = NativeImportantBaseStatus::invalid_general_index;
        return result;
    }
    if (difficultyIndex < 0 || difficultyIndex > 4) {
        result.status = NativeImportantBaseStatus::invalid_difficulty;
        return result;
    }
    const auto ownedBaseCount = runtime.baseCountForState(stateIndex);
    if (!ownedBaseCount.has_value()) {
        result.status = NativeImportantBaseStatus::missing_owned_base_count;
        return result;
    }
    result.ownedBaseCount = *ownedBaseCount;

    // Exact native signed integer divisions, each performed independently.
    const std::int32_t g = kGeneralDataPlus0C[
        static_cast<std::size_t>(generalId)];
    const std::int32_t g8 = truncDivide(g, 8);
    const std::int32_t g4 = truncDivide(g, 4);
    const std::int32_t g2 = truncDivide(g, 2);
    const std::int32_t g50_2 = truncDivide(
        battle::battle_math_detail::wrapSubtract(g, 50), 2);
    const auto activeTeam =
        runtime.stateDataRuntime().teamIndex(stateIndex);
    if (!activeTeam.has_value()) {
        result.status = NativeImportantBaseStatus::missing_team_index;
        return result;
    }

    if (orderedCandidateOverride != nullptr) {
        if (orderedCandidateCount > kBaseCount) {
            result.status = NativeImportantBaseStatus::missing_neighbor;
            return result;
        }
        for (std::size_t candidate = 0;
             candidate < orderedCandidateCount;
             ++candidate) {
            const std::int32_t baseIndex =
                (*orderedCandidateOverride)[candidate];
            if (baseIndex < 0 ||
                baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
                result.status = NativeImportantBaseStatus::missing_neighbor;
                return result;
            }
            result.candidateBaseIndices[result.candidateCount++] = baseIndex;
        }
    } else {
        // MakeBaseList(state): exactly owner == state, in BASE_DATA order.
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                runtime.baseRuntime().base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr) {
                result.status = NativeImportantBaseStatus::missing_neighbor;
                return result;
            }
            if (base->ownerStateIndex == stateIndex) {
                result.candidateBaseIndices[result.candidateCount++] =
                    static_cast<std::int32_t>(baseIndex);
            }
        }
    }

    std::int32_t bestScore = -1000;
    std::int32_t bestPosition = -1;
    for (std::size_t position = 0;
         position < result.candidateCount;
         ++position) {
        const std::int32_t candidateIndex =
            result.candidateBaseIndices[position];
        const BaseRuntimeRecord* candidate =
            runtime.baseRuntime().base(candidateIndex);
        if (candidate == nullptr || !candidate->occupied()) {
            result.status = NativeImportantBaseStatus::missing_neighbor;
            return result;
        }
        const std::int32_t candidateType = candidate->baseTypeIndex;
        if (candidateType < 0 ||
            candidateType >= static_cast<std::int32_t>(
                kCandidateTypeWeights.size())) {
            result.status =
                NativeImportantBaseStatus::invalid_candidate_base_type;
            return result;
        }

        const auto candidatePower = basePower(
            runtime, sallyMode, enteredStateMask, activeStateIndex,
            candidateIndex, stateIndex, slice);
        if (!candidatePower) {
            result.status = NativeImportantBaseStatus::base_power_unavailable;
            return result;
        }

        std::int32_t score = 0;
        bool hasRelevantNonFriendlyNeighbor = false;
        for (std::int32_t direction = 0;
             direction < static_cast<std::int32_t>(kMapDirectionSlotCount);
             ++direction) {
            const PassabilityRuleResult passability =
                runtime.evaluatePassabilityRule(
                    candidateIndex, stateIndex, direction);
            if (passability.status ==
                    PassabilityRuleStatus::invalid_base_index ||
                passability.status ==
                    PassabilityRuleStatus::source_unoccupied ||
                passability.status ==
                    PassabilityRuleStatus::invalid_direction ||
                passability.status ==
                    PassabilityRuleStatus::invalid_owner_state ||
                passability.status ==
                    PassabilityRuleStatus::needs_state_counter) {
                result.status =
                    NativeImportantBaseStatus::passability_unavailable;
                return result;
            }

            const std::int32_t neighborIndex =
                passability.neighbor.neighborBaseIndex.has_value()
                    ? static_cast<std::int32_t>(
                        *passability.neighbor.neighborBaseIndex)
                    : -1;
            const BaseRuntimeRecord* neighbor =
                neighborIndex >= 0
                    ? runtime.baseRuntime().base(neighborIndex)
                    : nullptr;

            if (passability.isPassable()) {
                // In the native passable branch, BASE_DATA[neighbor] is read
                // immediately; a missing linked row is therefore not silently
                // treated as a zero-valued neutral base.
                if (neighbor == nullptr || !neighbor->occupied()) {
                    result.status = NativeImportantBaseStatus::missing_neighbor;
                    return result;
                }
                const std::int32_t neighborType = neighbor->baseTypeIndex;
                if (neighborType < 0 ||
                    neighborType >= static_cast<std::int32_t>(
                        kNeighborTypeWeights.size())) {
                    result.status =
                        NativeImportantBaseStatus::invalid_neighbor_base_type;
                    return result;
                }
                const PairWeight& pair =
                    kNeighborTypeWeights[static_cast<std::size_t>(neighborType)];
                const std::int32_t scaledTypeCount =
                    battle::battle_math_detail::wrapMultiply(
                        pair.second, result.ownedBaseCount);
                const std::int32_t inner =
                    truncDivide(scaledTypeCount, 4);
                const std::int32_t weighted =
                    battle::battle_math_detail::wrapAdd(pair.first, inner);
                const std::int32_t neighborBias = truncDivide(weighted, 2);
                score = battle::battle_math_detail::wrapAdd(
                    score, neighborBias);

                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                if (neighborOwner == -1) {
                    const auto neutralPower = basePower(
                        runtime, sallyMode, enteredStateMask, activeStateIndex,
                        neighborIndex, -1, slice);
                    if (!neutralPower) {
                        result.status =
                            NativeImportantBaseStatus::base_power_unavailable;
                        return result;
                    }
                    const std::int32_t threshold =
                        battle::battle_math_detail::wrapSubtract(
                            battle::battle_math_detail::wrapAdd(10, g8),
                            neutralPower.value);
                    score = battle::battle_math_detail::wrapAdd(
                        score, maximum(0, threshold));
                    hasRelevantNonFriendlyNeighbor = true;
                } else {
                    if (neighborOwner < 0 ||
                        neighborOwner >= static_cast<std::int32_t>(kStateCount)) {
                        result.status =
                            NativeImportantBaseStatus::invalid_neighbor_owner;
                        return result;
                    }
                    const auto ownerTeam =
                        runtime.stateDataRuntime().teamIndex(neighborOwner);
                    if (!ownerTeam.has_value()) {
                        result.status =
                            NativeImportantBaseStatus::missing_team_index;
                        return result;
                    }
                    if (*ownerTeam != *activeTeam) {
                        const auto ownerPower = basePower(
                            runtime, sallyMode, enteredStateMask,
                            activeStateIndex, neighborIndex, neighborOwner, slice);
                        if (!ownerPower) {
                            result.status =
                                NativeImportantBaseStatus::base_power_unavailable;
                            return result;
                        }
                        const std::int32_t delta =
                            battle::battle_math_detail::wrapSubtract(
                                ownerPower.value, candidatePower.value);
                        const std::int32_t enemyBonus = maximum(
                            g50_2,
                            battle::battle_math_detail::wrapAdd(
                                2, battle::battle_math_detail::wrapMultiply(
                                    g4, delta)));
                        score = battle::battle_math_detail::wrapAdd(
                            score, enemyBonus);
                        hasRelevantNonFriendlyNeighbor = true;
                    }
                }
            } else if (passability.rule == 1 &&
                       neighbor != nullptr && neighbor->occupied()) {
                // Native special blocked-edge branch: rule exactly 1, occupied
                // neighbor, non-neutral different team, and owner type-3 count.
                const std::int32_t neighborOwner = neighbor->ownerStateIndex;
                if (neighborOwner != -1) {
                    if (neighborOwner < 0 ||
                        neighborOwner >= static_cast<std::int32_t>(kStateCount)) {
                        result.status =
                            NativeImportantBaseStatus::invalid_neighbor_owner;
                        return result;
                    }
                    const auto ownerTeam =
                        runtime.stateDataRuntime().teamIndex(neighborOwner);
                    if (!ownerTeam.has_value()) {
                        result.status =
                            NativeImportantBaseStatus::missing_team_index;
                        return result;
                    }
                    if (*ownerTeam != *activeTeam) {
                        const auto type3Count =
                            runtime.stateBaseTypeCounter(neighborOwner, 3);
                        if (!type3Count.has_value()) {
                            result.status =
                                NativeImportantBaseStatus::missing_owned_base_count;
                            return result;
                        }
                        if (*type3Count > 0) {
                            const auto ownerPower = basePower(
                                runtime, sallyMode, enteredStateMask,
                                activeStateIndex, neighborIndex, neighborOwner, slice);
                            if (!ownerPower) {
                                result.status =
                                    NativeImportantBaseStatus::base_power_unavailable;
                                return result;
                            }
                            score = battle::battle_math_detail::wrapAdd(
                                score, ownerPower.value);
                            hasRelevantNonFriendlyNeighbor = true;
                        }
                    }
                }
            }
        }

        if (!hasRelevantNonFriendlyNeighbor) {
            const std::int32_t penalty =
                battle::battle_math_detail::wrapAdd(20, g2);
            score = battle::battle_math_detail::wrapSubtract(score, penalty);
        } else if (candidate->ownerStateIndex == stateIndex) {
            const PairWeight& pair =
                kCandidateTypeWeights[static_cast<std::size_t>(candidateType)];
            const std::int32_t typeBonus =
                battle::battle_math_detail::wrapAdd(
                    pair.first,
                    battle::battle_math_detail::wrapMultiply(
                        pair.second, result.ownedBaseCount));
            score = battle::battle_math_detail::wrapAdd(score, typeBonus);
        }

        const auto candidateOwnerIsUnion = isUnion(
            runtime, candidate->ownerStateIndex, stateIndex);
        if (!candidateOwnerIsUnion.has_value()) {
            result.status = NativeImportantBaseStatus::missing_team_index;
            return result;
        }
        if (*candidateOwnerIsUnion) {
            score = battle::battle_math_detail::wrapAdd(
                score, battle::battle_math_detail::wrapSubtract(
                    difficultyIndex, 10));
        }

        result.candidateScores[position] = score;
        // The native comparator is strict. Ties keep the earlier MakeBaseList
        // candidate, and scores equal to the initial -1000 never qualify.
        if (score > bestScore) {
            bestScore = score;
            bestPosition = static_cast<std::int32_t>(position);
        }
    }

    if (bestPosition >= 0) {
        result.selectedBaseIndex =
            result.candidateBaseIndices[static_cast<std::size_t>(bestPosition)];
    }
    result.status = NativeImportantBaseStatus::success;
    return result;
}

enum class NativeGetItemIndexStatus {
    success,
    invalid_state_index,
    native_state_data_unavailable,
    selected_slot_override_active,
    cooldown_active,
    item_not_found
};

struct NativeGetItemIndexResult {
    NativeGetItemIndexStatus status{
        NativeGetItemIndexStatus::native_state_data_unavailable};
    std::int32_t stateIndex{-1};
    std::int32_t requestedItemId{-1};
    std::int32_t requestedItemCategory{-1};
    std::int32_t inventorySlot{-1};
    std::int32_t storedItemId{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeGetItemIndexStatus::success;
    }
};

// Exact GetItemIndex(state,itemID): reject an existing +0x18 slot override or
// positive ComputerUseItem cooldown at +0x24, then return the first of five raw inventory slots
// whose signed itemID % 10 equals the requested itemID % 10.
[[nodiscard]] inline NativeGetItemIndexResult getNativeItemIndex(
    const MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t requestedItemId) noexcept {
    NativeGetItemIndexResult result{};
    result.stateIndex = stateIndex;
    result.requestedItemId = requestedItemId;
    result.requestedItemCategory = requestedItemId % 10;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeGetItemIndexStatus::invalid_state_index;
        return result;
    }

    const auto selectedSlotOverride =
        runtime.stateDataRuntime().nativeComputerItemSelectionSlotOverride(
            stateIndex);
    const auto selectionGate =
        runtime.stateDataRuntime().nativeComputerItemCooldown(
            stateIndex);
    if (!selectedSlotOverride.has_value() || !selectionGate.has_value()) {
        result.status =
            NativeGetItemIndexStatus::native_state_data_unavailable;
        return result;
    }
    if (*selectedSlotOverride != -1) {
        result.status =
            NativeGetItemIndexStatus::selected_slot_override_active;
        return result;
    }
    if (*selectionGate > 0) {
        result.status = NativeGetItemIndexStatus::cooldown_active;
        return result;
    }

    const auto inventory =
        runtime.stateDataRuntime().copyItemInventorySnapshot();
    if (!inventory.has_value()) {
        result.status =
            NativeGetItemIndexStatus::native_state_data_unavailable;
        return result;
    }
    const auto& slots = (*inventory)[static_cast<std::size_t>(stateIndex)];
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        if (slots[slot] % 10 == result.requestedItemCategory) {
            result.status = NativeGetItemIndexStatus::success;
            result.inventorySlot = static_cast<std::int32_t>(slot);
            result.storedItemId = slots[slot];
            return result;
        }
    }

    result.status = NativeGetItemIndexStatus::item_not_found;
    return result;
}

enum class NativeIsItemUseStatus {
    available,
    unavailable,
    invalid_state_index,
    invalid_item_category,
    invalid_base_index,
    active_state_unavailable,
    state_data_unavailable,
    base_data_unavailable,
    union_data_unavailable
};

struct NativeIsItemUseResult {
    NativeIsItemUseStatus status{NativeIsItemUseStatus::state_data_unavailable};
    std::int32_t itemId{-1};
    std::int32_t itemCategory{-1};
    std::int32_t stateIndex{-1};
    std::int32_t baseIndex{-1};
    std::int32_t baseOwnerStateIndex{-1};
    std::int32_t relevantNativeValue{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeIsItemUseStatus::available;
    }
};

// Paired ARMv6/ARMv7 Game::IsItemUse(itemID,stateIndex,baseIndex).
// The Teleporter active-state path reads the dispatch-pool table from the
// complete raw BASE_DATA image; this must not silently use constructor zeros.
[[nodiscard]] inline NativeIsItemUseResult nativeIsItemUse(
    const MapRouteRuntime& runtime,
    std::int32_t itemId,
    std::int32_t stateIndex,
    std::int32_t baseIndex,
    const std::optional<std::int32_t>& activeStateIndex) noexcept {
    NativeIsItemUseResult result{};
    result.itemId = itemId;
    result.itemCategory = itemId % 10;
    result.stateIndex = stateIndex;
    result.baseIndex = baseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeIsItemUseStatus::invalid_state_index;
        return result;
    }
    const std::int32_t category = result.itemCategory;
    if (category < 0 || category > 9) {
        result.status = NativeIsItemUseStatus::invalid_item_category;
        return result;
    }

    // Battle, Offense, Defense, Hold and Speed-up have no extra IsItemUse
    // ownership/target restriction.
    if (category >= 0 && category <= 4) {
        result.status = NativeIsItemUseStatus::available;
        return result;
    }

    if (category == 6) {
        if (!activeStateIndex.has_value()) {
            result.status = NativeIsItemUseStatus::active_state_unavailable;
            return result;
        }
        if (*activeStateIndex == stateIndex) {
            CompleteNativeBaseDataSnapshot rawBaseData{};
            if (!runtime.copyNativeBaseDataSnapshot(rawBaseData)) {
                result.status = NativeIsItemUseStatus::base_data_unavailable;
                return result;
            }
            for (std::size_t index = 0; index < kBaseCount; ++index) {
                const BaseRuntimeRecord* base =
                    runtime.baseRuntime().base(static_cast<std::int32_t>(index));
                if (base == nullptr) {
                    result.status = NativeIsItemUseStatus::base_data_unavailable;
                    return result;
                }
                if (!base->occupied() || base->ownerStateIndex != stateIndex) {
                    continue;
                }
                const auto dispatchPool = runtime.baseDispatchPool(
                    static_cast<std::int32_t>(index), stateIndex);
                if (!dispatchPool.has_value()) {
                    result.status = NativeIsItemUseStatus::base_data_unavailable;
                    return result;
                }
                result.relevantNativeValue = *dispatchPool;
                if (*dispatchPool > 1) {
                    result.status = NativeIsItemUseStatus::available;
                    return result;
                }
            }
            result.status = NativeIsItemUseStatus::unavailable;
            return result;
        }

        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status = NativeIsItemUseStatus::invalid_base_index;
            return result;
        }
        const BaseRuntimeRecord* base = runtime.baseRuntime().base(baseIndex);
        if (base == nullptr) {
            result.status = NativeIsItemUseStatus::base_data_unavailable;
            return result;
        }
        result.baseOwnerStateIndex = base->ownerStateIndex;
        if (!base->occupied() || base->ownerStateIndex != stateIndex) {
            result.status = NativeIsItemUseStatus::unavailable;
            return result;
        }
        const auto soldiers = runtime.baseRuntime().soldierSlot(
            baseIndex, stateIndex);
        if (!soldiers.has_value()) {
            result.status = NativeIsItemUseStatus::base_data_unavailable;
            return result;
        }
        result.relevantNativeValue = *soldiers;
        result.status = *soldiers > 1
            ? NativeIsItemUseStatus::available
            : NativeIsItemUseStatus::unavailable;
        return result;
    }

    if (baseIndex < 0 ||
        baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeIsItemUseStatus::invalid_base_index;
        return result;
    }
    const BaseRuntimeRecord* base = runtime.baseRuntime().base(baseIndex);
    if (base == nullptr) {
        result.status = NativeIsItemUseStatus::base_data_unavailable;
        return result;
    }
    result.baseOwnerStateIndex = base->ownerStateIndex;
    if (!base->occupied()) {
        result.status = NativeIsItemUseStatus::unavailable;
        return result;
    }

    if (category == 5 || category == 9) {
        result.status = base->ownerStateIndex == stateIndex
            ? NativeIsItemUseStatus::available
            : NativeIsItemUseStatus::unavailable;
        return result;
    }

    if (category == 7) {
        const auto bombTarget =
            runtime.stateDataRuntime().bombTargetBaseIndex(stateIndex);
        if (!bombTarget.has_value()) {
            result.status = NativeIsItemUseStatus::state_data_unavailable;
            return result;
        }
        if (*bombTarget != -1 || base->ownerStateIndex == stateIndex) {
            result.status = NativeIsItemUseStatus::unavailable;
            return result;
        }
        const auto ownerIsUnion = native_important_base_detail::isUnion(
            runtime, base->ownerStateIndex, stateIndex);
        if (!ownerIsUnion.has_value()) {
            result.status = NativeIsItemUseStatus::union_data_unavailable;
            return result;
        }
        result.status = *ownerIsUnion
            ? NativeIsItemUseStatus::unavailable
            : NativeIsItemUseStatus::available;
        return result;
    }

    if (category == 8) {
        const auto fieldHq =
            runtime.stateDataRuntime().fieldHqBaseIndex(stateIndex);
        const auto mainHead =
            runtime.stateDataRuntime().mainHeadBaseIndex(stateIndex);
        if (!fieldHq.has_value() || !mainHead.has_value()) {
            result.status = NativeIsItemUseStatus::state_data_unavailable;
            return result;
        }
        result.status = *fieldHq == -1 &&
                base->ownerStateIndex == stateIndex &&
                baseIndex != *mainHead
            ? NativeIsItemUseStatus::available
            : NativeIsItemUseStatus::unavailable;
        return result;
    }

    result.status = NativeIsItemUseStatus::invalid_item_category;
    return result;
}

enum class NativeIsTeleportStatus {
    available,
    unavailable,
    invalid_state_index,
    invalid_source_base_index,
    invalid_destination_base_index,
    same_source_and_destination,
    destination_unoccupied,
    base_data_unavailable
};

struct NativeIsTeleportResult {
    NativeIsTeleportStatus status{NativeIsTeleportStatus::base_data_unavailable};
    std::int32_t stateIndex{-1};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t destinationBaseIndex{-1};
    std::int32_t destinationOwnerStateIndex{-1};
    std::optional<std::int32_t> destinationBattleAttackerStateIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeIsTeleportStatus::available;
    }
};

// Paired ARMv6/ARMv7 Game::IsTeleport(state,source,destination).
// No source-occupancy or source-owner condition is added: the native helper
// checks distinct valid indices, then the destination's occupancy/owner and
// (only for a non-friendly destination) its raw BASE_DATA +0x1C marker.
[[nodiscard]] inline NativeIsTeleportResult nativeIsTeleport(
    const MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t sourceBaseIndex,
    std::int32_t destinationBaseIndex) noexcept {
    NativeIsTeleportResult result{};
    result.stateIndex = stateIndex;
    result.sourceBaseIndex = sourceBaseIndex;
    result.destinationBaseIndex = destinationBaseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeIsTeleportStatus::invalid_state_index;
        return result;
    }
    if (sourceBaseIndex < 0 ||
        sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeIsTeleportStatus::invalid_source_base_index;
        return result;
    }
    if (destinationBaseIndex < 0 ||
        destinationBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeIsTeleportStatus::invalid_destination_base_index;
        return result;
    }
    CompleteNativeBaseDataSnapshot rawBaseData{};
    if (!runtime.copyNativeBaseDataSnapshot(rawBaseData)) {
        result.status = NativeIsTeleportStatus::base_data_unavailable;
        return result;
    }
    const BaseRuntimeRecord* destination =
        runtime.baseRuntime().base(destinationBaseIndex);
    if (destination == nullptr) {
        result.status = NativeIsTeleportStatus::base_data_unavailable;
        return result;
    }
    if (!destination->occupied()) {
        result.status = NativeIsTeleportStatus::destination_unoccupied;
        return result;
    }
    if (sourceBaseIndex == destinationBaseIndex) {
        result.status = NativeIsTeleportStatus::same_source_and_destination;
        return result;
    }
    result.destinationOwnerStateIndex = destination->ownerStateIndex;

    // Friendly destinations are accepted immediately, even when +0x1C is
    // occupied by an active attacker marker.
    if (destination->ownerStateIndex == stateIndex) {
        result.destinationBattleAttackerStateIndex =
            destination->battleAttackerStateIndex;
        result.status = NativeIsTeleportStatus::available;
        return result;
    }

    if (!destination->battleAttackerStateIndex.has_value()) {
        result.status = NativeIsTeleportStatus::base_data_unavailable;
        return result;
    }
    result.destinationBattleAttackerStateIndex =
        destination->battleAttackerStateIndex;
    if (*destination->battleAttackerStateIndex != -1) {
        result.status = NativeIsTeleportStatus::unavailable;
        return result;
    }
    result.status = destination->ownerStateIndex == -1
        ? NativeIsTeleportStatus::available
        : NativeIsTeleportStatus::unavailable;
    return result;
}

} // namespace hills_and_rivers::game
