#pragma once

#include "map_state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kMapDirectionSlotCount = 4;

enum class NeighborLookupStatus {
    found,
    invalid_base_index,
    source_unoccupied,
    invalid_direction,
    no_link,
    target_index_out_of_range,
    target_unoccupied
};

struct NeighborLookupResult {
    NeighborLookupStatus status{NeighborLookupStatus::invalid_base_index};
    std::optional<std::size_t> neighborBaseIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NeighborLookupStatus::found;
    }
};

// Direction is the native numeric slot 0..3. No compass-direction mapping is
// implied. A result is found only when both the link and its target BASE_DATA
// record are valid and occupied.
[[nodiscard]] inline NeighborLookupResult lookupNeighborBase(
    const MapState& state,
    std::int32_t baseIndex,
    std::int32_t direction) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {NeighborLookupStatus::invalid_base_index, std::nullopt};
    }
    if (direction < 0 ||
        direction >= static_cast<std::int32_t>(kMapDirectionSlotCount)) {
        return {NeighborLookupStatus::invalid_direction, std::nullopt};
    }

    const resources::BaseDataSeed& source =
        state.bases[static_cast<std::size_t>(baseIndex)];
    if (!source.occupied()) {
        return {NeighborLookupStatus::source_unoccupied, std::nullopt};
    }

    const std::int8_t linkedIndex =
        source.neighborBaseIndices[static_cast<std::size_t>(direction)];
    if (linkedIndex == -1) {
        return {NeighborLookupStatus::no_link, std::nullopt};
    }
    if (linkedIndex < 0 ||
        linkedIndex >= static_cast<std::int8_t>(kBaseCount)) {
        return {NeighborLookupStatus::target_index_out_of_range, std::nullopt};
    }

    const std::size_t targetIndex = static_cast<std::size_t>(linkedIndex);
    if (!state.bases[targetIndex].occupied()) {
        return {NeighborLookupStatus::target_unoccupied, std::nullopt};
    }
    return {NeighborLookupStatus::found, targetIndex};
}

enum class ChainDirectionStatus {
    found,
    invalid_source_index,
    invalid_target_index,
    target_unoccupied,
    not_linked
};

struct ChainDirectionResult {
    ChainDirectionStatus status{ChainDirectionStatus::not_linked};
    std::optional<std::size_t> direction{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ChainDirectionStatus::found;
    }
};

// Mirrors GetChain(baseIndex, targetBaseIndex): compare the four numeric link
// slots in order and return the first match, but only for an occupied target.
// The native note establishes the target occupancy gate, not a source-occupancy
// gate, so this projection deliberately does not add one.
[[nodiscard]] inline ChainDirectionResult findChainDirection(
    const MapState& state,
    std::int32_t baseIndex,
    std::int32_t targetBaseIndex) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {ChainDirectionStatus::invalid_source_index, std::nullopt};
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {ChainDirectionStatus::invalid_target_index, std::nullopt};
    }
    if (!state.bases[static_cast<std::size_t>(targetBaseIndex)].occupied()) {
        return {ChainDirectionStatus::target_unoccupied, std::nullopt};
    }

    const auto& links =
        state.bases[static_cast<std::size_t>(baseIndex)].neighborBaseIndices;
    for (std::size_t direction = 0;
         direction < kMapDirectionSlotCount; ++direction) {
        if (links[direction] == targetBaseIndex) {
            return {ChainDirectionStatus::found, direction};
        }
    }
    return {ChainDirectionStatus::not_linked, std::nullopt};
}

enum class PassabilityRuleStatus {
    passable,
    blocked,
    needs_state_counter,
    invalid_base_index,
    source_unoccupied,
    invalid_direction,
    invalid_owner_state
};

struct PassabilityRuleResult {
    PassabilityRuleStatus status{PassabilityRuleStatus::blocked};
    std::uint8_t rule{0};
    NeighborLookupResult neighbor{};

    [[nodiscard]] bool isPassable() const noexcept {
        return status == PassabilityRuleStatus::passable;
    }
};

// Evaluates the decoded native rule for one numeric direction slot.
// Rule 0 requires a linked, occupied neighbor. Rule 1 checks only the supplied
// STATE_DATA[ownerState] counter at index 3; its structural edge lookup is kept
// separate because the current native notes do not prove an additional target
// occupancy gate inside rule 1 itself. Rules 2 and 3 are blocked.
[[nodiscard]] inline PassabilityRuleResult evaluatePassabilityRule(
    const MapState& state,
    std::int32_t baseIndex,
    std::int32_t ownerState,
    std::int32_t direction,
    std::optional<std::int32_t> stateCounterIndex3 = std::nullopt) noexcept
{
    const NeighborLookupResult neighbor =
        lookupNeighborBase(state, baseIndex, direction);
    if (neighbor.status == NeighborLookupStatus::invalid_base_index) {
        return {PassabilityRuleStatus::invalid_base_index, 0, neighbor};
    }
    if (neighbor.status == NeighborLookupStatus::source_unoccupied) {
        return {PassabilityRuleStatus::source_unoccupied, 0, neighbor};
    }
    if (neighbor.status == NeighborLookupStatus::invalid_direction) {
        return {PassabilityRuleStatus::invalid_direction, 0, neighbor};
    }

    const std::uint8_t rule = state.bases[static_cast<std::size_t>(baseIndex)]
        .passabilityRules[static_cast<std::size_t>(direction)];

    switch (rule) {
    case 0:
        return {neighbor ? PassabilityRuleStatus::passable
                         : PassabilityRuleStatus::blocked,
                rule, neighbor};
    case 1:
        if (ownerState < 0 ||
            ownerState >= static_cast<std::int32_t>(kStateCount)) {
            return {PassabilityRuleStatus::invalid_owner_state, rule, neighbor};
        }
        if (!stateCounterIndex3.has_value()) {
            return {PassabilityRuleStatus::needs_state_counter, rule, neighbor};
        }
        return {*stateCounterIndex3 > 0 ? PassabilityRuleStatus::passable
                                        : PassabilityRuleStatus::blocked,
                rule, neighbor};
    case 2:
    case 3:
    default:
        return {PassabilityRuleStatus::blocked, rule, neighbor};
    }
}

enum class TraversalStatus {
    found,
    no_passable_neighbor,
    needs_state_counter,
    invalid_base_index,
    source_unoccupied,
    invalid_owner_state
};

struct TraversalResult {
    TraversalStatus status{TraversalStatus::no_passable_neighbor};
    std::int32_t direction{-1};
    std::optional<std::size_t> neighborBaseIndex{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TraversalStatus::found;
    }
};

// Mirrors the documented GetBasePath slot order (0,1,2,3) for one path step.
// A linked occupied destination is required for traversal even where rule 1's
// own predicate is independently true. If an earlier candidate needs the
// runtime state counter, selection stops there rather than skipping it.
[[nodiscard]] inline TraversalResult findFirstPassableNeighbor(
    const MapState& state,
    std::int32_t baseIndex,
    std::int32_t ownerState,
    std::optional<std::int32_t> stateCounterIndex3 = std::nullopt) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {TraversalStatus::invalid_base_index, -1, std::nullopt};
    }
    if (!state.bases[static_cast<std::size_t>(baseIndex)].occupied()) {
        return {TraversalStatus::source_unoccupied, -1, std::nullopt};
    }

    for (std::size_t direction = 0;
         direction < kMapDirectionSlotCount; ++direction) {
        const NeighborLookupResult neighbor = lookupNeighborBase(
            state, baseIndex, static_cast<std::int32_t>(direction));
        if (!neighbor) continue;

        const PassabilityRuleResult rule = evaluatePassabilityRule(
            state, baseIndex, ownerState, static_cast<std::int32_t>(direction),
            stateCounterIndex3);
        if (rule.status == PassabilityRuleStatus::needs_state_counter) {
            return {TraversalStatus::needs_state_counter,
                    static_cast<std::int32_t>(direction),
                    neighbor.neighborBaseIndex};
        }
        if (rule.status == PassabilityRuleStatus::invalid_owner_state) {
            return {TraversalStatus::invalid_owner_state,
                    static_cast<std::int32_t>(direction),
                    neighbor.neighborBaseIndex};
        }
        if (rule.isPassable()) {
            return {TraversalStatus::found,
                    static_cast<std::int32_t>(direction),
                    neighbor.neighborBaseIndex};
        }
    }

    return {TraversalStatus::no_passable_neighbor, -1, std::nullopt};
}

} // namespace hills_and_rivers::game
