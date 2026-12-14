#pragma once

// Separate portable owner for the live mapReWrite OverrideMap vectors.
// This is intentionally not merged with OverrideMapRuntime, which owns the
// first +0xA3E0 vector's two-argument mapFill behavior.

#include "override_map_rewrite_four_argument_projection.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

struct OverrideMapRewriteRuntimeSnapshot {
    std::vector<OverrideMapChipRecord> firstVector{};
    std::vector<OverrideMapChipRecord> secondVector{};
};

enum class OverrideMapRewriteRuntimeStatus {
    chip_added,
    chip_removed,
    key_not_found,
    key_already_present,
    texture_request_required,
    four_argument_path_required,
    scenario_effect_not_projected,
    selector_has_no_native_case
};

struct OverrideMapRewriteRuntimeResult {
    OverrideMapRewriteRuntimeStatus status{
        OverrideMapRewriteRuntimeStatus::selector_has_no_native_case};
    OverrideMapRewriteProjectionStatus projectionStatus{
        OverrideMapRewriteProjectionStatus::selector_has_no_native_case};
    std::optional<OverrideMapTextureResourceRequest> textureRequest{};
    std::optional<OverrideMapChipRecord> affectedRecord{};
    std::optional<OverrideMapLiveVectorOwner> destination{};
    std::size_t countBefore{0};
    std::size_t countAfter{0};
    bool stateChanged{false};
};

class OverrideMapRewriteRuntime {
public:
    using Snapshot = OverrideMapRewriteRuntimeSnapshot;

    [[nodiscard]] const std::vector<OverrideMapChipRecord>&
    firstVector() const noexcept {
        return state_.firstVector;
    }

    [[nodiscard]] const std::vector<OverrideMapChipRecord>&
    secondVector() const noexcept {
        return state_.secondVector;
    }

    [[nodiscard]] Snapshot snapshot() const {
        return state_;
    }

    void restoreSnapshot(Snapshot snapshot) {
        state_ = std::move(snapshot);
    }

    // Applies only mapReWrite effects whose portable data owner is currently
    // complete. Texture selectors return a resource request for an external
    // platform loader. Selector 23 requires a separate four-argument owner.
    // The verified selector-9 key (9,4) appends one chip to the second vector.
    [[nodiscard]] OverrideMapRewriteRuntimeResult applyTwoArgument(
        std::int32_t savedScenarioSelector,
        std::int32_t x,
        std::int32_t y) {
        const OverrideMapRewriteProjection projection =
            projectTwoArgumentMapRewrite(savedScenarioSelector, x, y);
        OverrideMapRewriteRuntimeResult result{};
        result.projectionStatus = projection.status;
        result.textureRequest = projection.textureRequest;

        if (projection.textureRequest.has_value()) {
            result.status =
                OverrideMapRewriteRuntimeStatus::texture_request_required;
            return result;
        }

        if (projection.status ==
            OverrideMapRewriteProjectionStatus::four_argument_selector_uses_separate_path) {
            result.status =
                OverrideMapRewriteRuntimeStatus::four_argument_path_required;
            return result;
        }

        if (!projection.chipProjection.has_value()) {
            result.status =
                projection.status ==
                    OverrideMapRewriteProjectionStatus::scenario_chip_effect_not_projected
                    ? OverrideMapRewriteRuntimeStatus::scenario_effect_not_projected
                    : OverrideMapRewriteRuntimeStatus::selector_has_no_native_case;
            return result;
        }

        const OverrideMapChipProjection& chip = *projection.chipProjection;
        result.destination = chip.destination;

        auto& destination = chip.destination ==
                OverrideMapLiveVectorOwner::first_at_a3e0
            ? state_.firstVector
            : state_.secondVector;
        result.countBefore = destination.size();

        if (chip.mutation == OverrideMapChipMutation::toggle_first_match) {
            // Native mem_find returns the first matching key in this vector;
            // its found branch erases that one record and leaves later
            // duplicates and the other vector unchanged.
            const auto found = std::find_if(
                destination.begin(), destination.end(),
                [&](const OverrideMapChipRecord& record) {
                    return record.key == chip.record.key;
                });
            if (found != destination.end()) {
                result.affectedRecord = *found;
                destination.erase(found);
                result.countAfter = destination.size();
                result.stateChanged = true;
                result.status = OverrideMapRewriteRuntimeStatus::chip_removed;
                return result;
            }
            if (!chip.insertIfMissing) {
                result.countAfter = destination.size();
                result.status = OverrideMapRewriteRuntimeStatus::key_not_found;
                return result;
            }
        }

        result.affectedRecord = chip.record;
        destination.push_back(chip.record);
        result.countAfter = destination.size();
        result.stateChanged = true;
        result.status = OverrideMapRewriteRuntimeStatus::chip_added;
        return result;
    }

    // Selector 23: mapKind 3 selects horizontal/+0xA3E0; mapKind 1
    // selects vertical/+0xA3EC. false inserts only on a miss; true erases
    // only a found record.
    [[nodiscard]] OverrideMapRewriteRuntimeResult applyFourArgument(
        std::int32_t x,
        std::int32_t y,
        std::int32_t mapKind,
        bool removeExisting) {
        const auto projection = projectSelectorTwentyThreeFourArgumentMapRewrite(
            x, y, mapKind, removeExisting);
        OverrideMapRewriteRuntimeResult result{};
        result.projectionStatus = projection.status;

        if (!projection.chipProjection.has_value()) {
            result.status = OverrideMapRewriteRuntimeStatus::selector_has_no_native_case;
            return result;
        }

        const auto& chip = *projection.chipProjection;
        result.destination = chip.destination;
        auto& destination = chip.destination ==
                OverrideMapLiveVectorOwner::first_at_a3e0
            ? state_.firstVector
            : state_.secondVector;
        result.countBefore = destination.size();
        // Native searches the live vector by the caller-supplied key,
        // not by the mapped record's embedded key. For an unknown static-map
        // pair the default mapped chip has embedded key (0,0), so repeated
        // calls with the same unknown nonzero pair append repeated zero chips.
        const std::array<std::int32_t, 2> suppliedKey{{x, y}};
        const auto found = std::find_if(
            destination.begin(), destination.end(),
            [&](const OverrideMapChipRecord& record) {
                return record.key == suppliedKey;
            });

        if (chip.mutation == OverrideMapChipMutation::insert_if_missing) {
            if (found != destination.end()) {
                result.countAfter = destination.size();
                result.status = OverrideMapRewriteRuntimeStatus::key_already_present;
                return result;
            }
            result.affectedRecord = chip.record;
            destination.push_back(chip.record);
            result.countAfter = destination.size();
            result.stateChanged = true;
            result.status = OverrideMapRewriteRuntimeStatus::chip_added;
            return result;
        }

        if (chip.mutation == OverrideMapChipMutation::erase_if_found) {
            if (found == destination.end()) {
                result.countAfter = destination.size();
                result.status = OverrideMapRewriteRuntimeStatus::key_not_found;
                return result;
            }
            result.affectedRecord = *found;
            destination.erase(found);
            result.countAfter = destination.size();
            result.stateChanged = true;
            result.status = OverrideMapRewriteRuntimeStatus::chip_removed;
            return result;
        }

        result.countAfter = destination.size();
        result.status = OverrideMapRewriteRuntimeStatus::selector_has_no_native_case;
        return result;
    }


private:
    Snapshot state_{};
};

} // namespace hills_and_rivers::game
