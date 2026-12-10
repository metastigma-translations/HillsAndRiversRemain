#pragma once

#include "map_navigation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct BaseRuntimeRecord {
    std::int8_t baseTypeIndex{-1};
    std::int8_t ownerStateIndex{-1};

    [[nodiscard]] bool occupied() const noexcept {
        return baseTypeIndex != -1;
    }
};

// Mutable runtime projection of BASE_DATA type/owner. MapState remains the
// immutable source snapshot; all other BASE_DATA fields stay there for now.
class BaseRuntimeState {
public:
    BaseRuntimeState() = default;

    explicit BaseRuntimeState(const MapState& map) noexcept {
        for (std::size_t i = 0; i < bases_.size(); ++i) {
            bases_[i].baseTypeIndex = map.bases[i].baseTypeIndex;
            bases_[i].ownerStateIndex = map.bases[i].ownerStateIndex;
        }
    }

    [[nodiscard]] const BaseRuntimeRecord* base(
        std::int32_t index) const noexcept {
        if (index < 0 || index >= static_cast<std::int32_t>(kBaseCount)) {
            return nullptr;
        }
        return &bases_[static_cast<std::size_t>(index)];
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

    [[nodiscard]] std::size_t occupiedBaseCount() const noexcept {
        std::size_t count = 0;
        for (const BaseRuntimeRecord& record : bases_) {
            if (record.occupied()) ++count;
        }
        return count;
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

} // namespace hills_and_rivers::game
