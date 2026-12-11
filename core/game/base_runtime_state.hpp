#pragma once

#include "map_navigation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

inline constexpr std::size_t kBaseSoldierSlotCount = 5;

enum class BaseSoldierUpdateStatus {
    success,
    ignored_neutral_slot,
    invalid_base_index,
    invalid_state_index
};

struct BaseNativePosition {
    std::int32_t matrixColumn7C{0};
    std::int32_t matrixRow80{0};
    float worldX84{0.0F};
    float worldY88{0.0F};
};

struct BaseRuntimeRecord {
    std::int8_t baseTypeIndex{-1};
    std::int8_t ownerStateIndex{-1};
    std::array<std::int32_t, kBaseSoldierSlotCount> soldierCounts{};
    // MapData::LoadMapData derives these from the record index on a 10x10 grid.
    std::optional<BaseNativePosition> nativePosition84_88{};
    // BASE_DATA constructor writes zero to +0x24 and +0x30 in both ARM slices.
    // +0x24 is reused by Fort/Gold-Mine turn-end counters; suspend restore can
    // replace this constructor seed through setTurnEndCounter24().
    std::optional<std::int32_t> turnEndCounter24{0};
    // BASE_DATA +0x30 Shield duration; constructor seed is also exactly zero.
    std::optional<std::int32_t> shieldDuration30{0};
    // BASE_DATA +0x28 is the selected target for raw-type-4 Cannon records.
    // It remains unknown until an explicit raw/runtime writer supplies it.
    std::optional<std::int32_t> cannonTargetIndex28{};
    // BASE_DATA constructor and MapData::LoadMapData both seed +0x1C to -1;
    // SetBattle replaces it with the attacking state until the battle ends.
    std::optional<std::int32_t> battleAttackerStateIndex{-1};
    // BASE_DATA +0x20 remains opaque; only its SetBattle clear is modeled.
    std::optional<std::int32_t> rawBattleWord20{};

    [[nodiscard]] bool occupied() const noexcept {
        return baseTypeIndex != -1;
    }
};

// Mutable runtime projection of selected BASE_DATA runtime fields.
// MapState remains the immutable source snapshot; unmodeled fields stay there.
class BaseRuntimeState {
public:
    BaseRuntimeState() = default;

    explicit BaseRuntimeState(const MapState& map) noexcept {
        for (std::size_t i = 0; i < bases_.size(); ++i) {
            bases_[i].baseTypeIndex = map.bases[i].baseTypeIndex;
            bases_[i].ownerStateIndex = map.bases[i].ownerStateIndex;
            bases_[i].soldierCounts[4] =
                static_cast<std::int32_t>(map.bases[i].neutralSoldierCount);

            // Paired ARMv6/ARMv7 MapData::indexToMatrix(index) returns
            // column=index%10 and row=index/10. LoadMapData then writes:
            // +0x84 = float(column*160+240), +0x88=float(row*144+160).
            const std::int32_t index = static_cast<std::int32_t>(i);
            const std::int32_t column = index % 10;
            const std::int32_t row = index / 10;
            bases_[i].nativePosition84_88 = BaseNativePosition{
                column,
                row,
                static_cast<float>(column * 160 + 240),
                static_cast<float>(row * 144 + 160)
            };
        }
    }

    [[nodiscard]] const BaseRuntimeRecord* base(
        std::int32_t index) const noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return nullptr;
        }
        return &bases_[static_cast<std::size_t>(index)];
    }

    // Import one already-decoded native BASE_DATA record. This is intentionally
    // a raw restore operation: native signed words and optional projection
    // values are preserved as supplied, without gameplay validation/clamping.
    [[nodiscard]] bool restoreNativeRecord(
        std::int32_t index,
        const BaseRuntimeRecord& record) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)] = record;
        return true;
    }

    [[nodiscard]] std::optional<BaseNativePosition> nativePosition84_88(
        std::int32_t index) const noexcept {
        const BaseRuntimeRecord* record = base(index);
        return record == nullptr ? std::nullopt : record->nativePosition84_88;
    }

    [[nodiscard]] bool setBaseTypeIndex(
        std::int32_t index, std::int8_t value) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)].baseTypeIndex = value;
        return true;
    }

    [[nodiscard]] bool setOwnerStateIndex(
        std::int32_t index, std::int8_t value) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)].ownerStateIndex = value;
        return true;
    }

    [[nodiscard]] bool setTurnEndCounter24(
        std::int32_t index, std::int32_t rawValue) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)].turnEndCounter24 = rawValue;
        return true;
    }

    [[nodiscard]] bool setShieldDuration30(
        std::int32_t index, std::int32_t rawValue) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)].shieldDuration30 = rawValue;
        return true;
    }

    [[nodiscard]] std::optional<std::int32_t> shieldDuration30(
        std::int32_t index) const noexcept {
        const BaseRuntimeRecord* record = base(index);
        return record == nullptr ? std::nullopt : record->shieldDuration30;
    }

    [[nodiscard]] bool setCannonTargetIndex28(
        std::int32_t index, std::int32_t targetBaseIndex) noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)].cannonTargetIndex28 =
            targetBaseIndex;
        return true;
    }

    [[nodiscard]] std::optional<std::int32_t> soldierSlot(
        std::int32_t index, std::int32_t slot) const noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount) ||
            slot < 0 || slot >= static_cast<std::int32_t>(kBaseSoldierSlotCount)) {
            return std::nullopt;
        }
        return bases_[static_cast<std::size_t>(index)]
            .soldierCounts[static_cast<std::size_t>(slot)];
    }

    [[nodiscard]] bool setSoldierSlot(
        std::int32_t index, std::int32_t slot, std::int32_t value) noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount) ||
            slot < 0 || slot >= static_cast<std::int32_t>(kBaseSoldierSlotCount)) {
            return false;
        }
        bases_[static_cast<std::size_t>(index)]
            .soldierCounts[static_cast<std::size_t>(slot)] = value;
        return true;
    }

    [[nodiscard]] std::size_t occupiedBaseCount() const noexcept {
        std::size_t count = 0;
        for (const BaseRuntimeRecord& record : bases_) {
            if (record.occupied()) ++count;
        }
        return count;
    }

    // SetBaseUser's common nonempty-record cleanup, before owner/counter writes:
    // raw type 5 resets +0x24; every occupied base clears Shield +0x30.
    [[nodiscard]] bool applySetBaseUserResetFields(
        std::int32_t index) noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        BaseRuntimeRecord& record = bases_[static_cast<std::size_t>(index)];
        if (!record.occupied()) return false;
        if (record.baseTypeIndex == 5) {
            record.turnEndCounter24 = 0;
        }
        record.shieldDuration30 = 0;
        return true;
    }

    [[nodiscard]] bool setBattleAttackerStateIndex(
        std::int32_t index, std::int32_t attackerStateIndex) noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount) ||
            attackerStateIndex < -1 ||
            attackerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return false;
        }
        BaseRuntimeRecord& record = bases_[static_cast<std::size_t>(index)];
        if (!record.occupied()) return false;
        record.battleAttackerStateIndex = attackerStateIndex;
        return true;
    }

    [[nodiscard]] bool setRawBattleWord20(
        std::int32_t index, std::int32_t value) noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return false;
        }
        BaseRuntimeRecord& record = bases_[static_cast<std::size_t>(index)];
        if (!record.occupied()) return false;
        record.rawBattleWord20 = value;
        return true;
    }

    [[nodiscard]] bool setBattleHandoffFields(
        std::int32_t index, std::int32_t attackerStateIndex) noexcept
    {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount) ||
            attackerStateIndex < 0 ||
            attackerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return false;
        }
        BaseRuntimeRecord& record = bases_[static_cast<std::size_t>(index)];
        record.battleAttackerStateIndex = attackerStateIndex;
        record.rawBattleWord20 = 0;
        return true;
    }

    [[nodiscard]] std::optional<std::size_t> baseCountForOwner(
        std::int32_t ownerStateIndex) const noexcept {
        if (ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }
        std::size_t count = 0;
        for (const BaseRuntimeRecord& record : bases_) {
            if (record.occupied() && record.ownerStateIndex == ownerStateIndex) {
                ++count;
            }
        }
        return count;
    }

    // Unknown owner values are preserved in this residual, as in MapState.
    [[nodiscard]] std::size_t neutralBaseCount() const noexcept {
        std::size_t owned = 0;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            owned += *baseCountForOwner(static_cast<std::int32_t>(state));
        }
        const std::size_t total = occupiedBaseCount();
        return total >= owned ? total - owned : 0;
    }

private:
    std::array<BaseRuntimeRecord, kBaseCount> bases_{};
};

// Link indices remain the MapState seed; current occupancy comes from runtime.
[[nodiscard]] inline NeighborLookupResult lookupRuntimeNeighborBase(
    const MapState& map, const BaseRuntimeState& runtime,
    std::int32_t baseIndex, std::int32_t direction) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {NeighborLookupStatus::invalid_base_index, std::nullopt};
    }
    if (direction < 0 ||
        direction >= static_cast<std::int32_t>(kMapDirectionSlotCount)) {
        return {NeighborLookupStatus::invalid_direction, std::nullopt};
    }
    const BaseRuntimeRecord* source = runtime.base(baseIndex);
    if (source == nullptr || !source->occupied()) {
        return {NeighborLookupStatus::source_unoccupied, std::nullopt};
    }
    const std::int8_t link =
        map.bases[static_cast<std::size_t>(baseIndex)]
            .neighborBaseIndices[static_cast<std::size_t>(direction)];
    if (link == -1) return {NeighborLookupStatus::no_link, std::nullopt};
    if (link < 0 || link >= static_cast<std::int8_t>(kBaseCount)) {
        return {NeighborLookupStatus::target_index_out_of_range, std::nullopt};
    }
    const auto targetIndex = static_cast<std::size_t>(link);
    const BaseRuntimeRecord* target =
        runtime.base(static_cast<std::int32_t>(targetIndex));
    if (target == nullptr || !target->occupied()) {
        return {NeighborLookupStatus::target_unoccupied, std::nullopt};
    }
    return {NeighborLookupStatus::found, targetIndex};
}

// GetChain: first matching numeric slot, gated by current target occupancy.
// No extra source-occupancy gate is added.
[[nodiscard]] inline ChainDirectionResult findRuntimeChainDirection(
    const MapState& map, const BaseRuntimeState& runtime,
    std::int32_t baseIndex, std::int32_t targetBaseIndex) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {ChainDirectionStatus::invalid_source_index, std::nullopt};
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {ChainDirectionStatus::invalid_target_index, std::nullopt};
    }
    const BaseRuntimeRecord* target = runtime.base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        return {ChainDirectionStatus::target_unoccupied, std::nullopt};
    }
    const auto& links =
        map.bases[static_cast<std::size_t>(baseIndex)].neighborBaseIndices;
    for (std::size_t direction = 0;
         direction < kMapDirectionSlotCount; ++direction) {
        if (links[direction] == targetBaseIndex) {
            return {ChainDirectionStatus::found, direction};
        }
    }
    return {ChainDirectionStatus::not_linked, std::nullopt};
}


// Native IsPassable rule evaluation over mutable BASE_DATA occupancy.
// Rule 0 also requires a currently occupied linked neighbor; rule 1 is the
// independent owner-state counter predicate and does not add that link gate.
[[nodiscard]] inline PassabilityRuleResult evaluateRuntimePassabilityRule(
    const MapState& map,
    const BaseRuntimeState& runtime,
    std::int32_t baseIndex,
    std::int32_t ownerState,
    std::int32_t direction,
    std::optional<std::int32_t> stateCounterIndex3 = std::nullopt) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {PassabilityRuleStatus::invalid_base_index, 0,
                {NeighborLookupStatus::invalid_base_index, std::nullopt}};
    }
    if (direction < 0 ||
        direction >= static_cast<std::int32_t>(kMapDirectionSlotCount)) {
        return {PassabilityRuleStatus::invalid_direction, 0,
                {NeighborLookupStatus::invalid_direction, std::nullopt}};
    }

    const BaseRuntimeRecord* source = runtime.base(baseIndex);
    if (source == nullptr || !source->occupied()) {
        return {PassabilityRuleStatus::source_unoccupied, 0,
                {NeighborLookupStatus::source_unoccupied, std::nullopt}};
    }

    const std::uint8_t rule =
        map.bases[static_cast<std::size_t>(baseIndex)]
            .passabilityRules[static_cast<std::size_t>(direction)];
    const NeighborLookupResult neighbor = lookupRuntimeNeighborBase(
        map, runtime, baseIndex, direction);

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

// One-step GetBasePath candidate selection: numeric slot order 0..3, and a
// destination must be a valid currently occupied linked base. The rule-1
// counter is an explicit STATE_DATA input; unresolved input is never skipped.
[[nodiscard]] inline TraversalResult findFirstRuntimePassableNeighbor(
    const MapState& map,
    const BaseRuntimeState& runtime,
    std::int32_t baseIndex,
    std::int32_t ownerState,
    std::optional<std::int32_t> stateCounterIndex3 = std::nullopt) noexcept
{
    if (baseIndex < 0 || baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        return {TraversalStatus::invalid_base_index, -1, std::nullopt};
    }
    const BaseRuntimeRecord* source = runtime.base(baseIndex);
    if (source == nullptr || !source->occupied()) {
        return {TraversalStatus::source_unoccupied, -1, std::nullopt};
    }
    if (ownerState < 0 ||
        ownerState >= static_cast<std::int32_t>(kStateCount)) {
        return {TraversalStatus::invalid_owner_state, -1, std::nullopt};
    }

    for (std::size_t direction = 0;
         direction < kMapDirectionSlotCount; ++direction) {
        const NeighborLookupResult neighbor = lookupRuntimeNeighborBase(
            map, runtime, baseIndex, static_cast<std::int32_t>(direction));
        if (!neighbor) continue;

        const PassabilityRuleResult rule = evaluateRuntimePassabilityRule(
            map, runtime, baseIndex, ownerState,
            static_cast<std::int32_t>(direction), stateCounterIndex3);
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
