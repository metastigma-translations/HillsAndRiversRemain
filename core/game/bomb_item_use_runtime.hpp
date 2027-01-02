#pragma once

// Native Game::UseItem category-7 delayed Bomb state installation.
#include "map_route_runtime.hpp"

#include <cstdint>
#include <optional>
#include <utility>

namespace hills_and_rivers::game {

enum class NativeBombItemUseStatus {
    success,
    invalid_state_index,
    invalid_item_id,
    unsupported_category,
    invalid_item_tier,
    target_base_unavailable,
    target_has_same_owner,
    team_data_unavailable,
    target_is_union,
    bomb_already_pending,
    item_use_counter_unavailable,
    bomb_update_failed
};

struct NativeBombItemUseResult {
    NativeBombItemUseStatus status{NativeBombItemUseStatus::invalid_item_id};
    std::int32_t itemId{-1};
    std::int32_t itemTier{-1};
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t targetOwnerStateIndex{-1};
    std::int32_t targetTeamIndex{-1};
    std::int32_t usingTeamIndex{-1};
    std::int32_t logicalTurnsAdded{0};
    std::int32_t itemUseCounterBefore{-1};
    std::int32_t itemUseCounterAfter{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeBombItemUseStatus::success;
    }
};

// Category 7 writes STATE_DATA +0x08 (target), +0x0C (tier), and +0x3C[7]
// (three logical turns). turnEnd() owns the countdown and BombAnimation
// handoff; updateBombItem() owns troop reduction and target cleanup.
[[nodiscard]] inline NativeBombItemUseResult applyNativeBombItemUse(
    MapRouteRuntime& runtime,
    std::int32_t stateIndex,
    std::int32_t targetBaseIndex,
    std::int32_t itemId) noexcept {
    NativeBombItemUseResult result{};
    result.itemId = itemId;
    result.itemTier = itemId >= 0 ? itemId / 10 : -1;
    result.stateIndex = stateIndex;
    result.targetBaseIndex = targetBaseIndex;

    if (stateIndex < 0 ||
        stateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeBombItemUseStatus::invalid_state_index;
        return result;
    }
    if (itemId < 0) {
        result.status = NativeBombItemUseStatus::invalid_item_id;
        return result;
    }
    if (itemId % 10 != 7) {
        result.status = NativeBombItemUseStatus::unsupported_category;
        return result;
    }
    if (result.itemTier < 0 || result.itemTier > 2) {
        result.status = NativeBombItemUseStatus::invalid_item_tier;
        return result;
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeBombItemUseStatus::target_base_unavailable;
        return result;
    }

    const BaseRuntimeRecord* target = runtime.baseRuntime().base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        result.status = NativeBombItemUseStatus::target_base_unavailable;
        return result;
    }
    result.targetOwnerStateIndex = target->ownerStateIndex;
    if (target->ownerStateIndex == stateIndex) {
        result.status = NativeBombItemUseStatus::target_has_same_owner;
        return result;
    }
    if (target->ownerStateIndex < 0 ||
        target->ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = NativeBombItemUseStatus::target_base_unavailable;
        return result;
    }

    const auto usingTeam =
        runtime.stateDataRuntime().teamIndex(stateIndex);
    const auto targetTeam =
        runtime.stateDataRuntime().teamIndex(target->ownerStateIndex);
    if (!usingTeam.has_value() || !targetTeam.has_value()) {
        result.status = NativeBombItemUseStatus::team_data_unavailable;
        return result;
    }
    result.usingTeamIndex = *usingTeam;
    result.targetTeamIndex = *targetTeam;
    if (*usingTeam == *targetTeam) {
        result.status = NativeBombItemUseStatus::target_is_union;
        return result;
    }

    const auto oldTarget =
        runtime.stateDataRuntime().bombTargetBaseIndex(stateIndex);
    if (!oldTarget.has_value() || *oldTarget != -1) {
        result.status = NativeBombItemUseStatus::bomb_already_pending;
        return result;
    }
    const auto oldUseCounter =
        runtime.stateDataRuntime().itemUseCounter(stateIndex, 7u);
    if (!oldUseCounter.has_value()) {
        result.status = NativeBombItemUseStatus::item_use_counter_unavailable;
        return result;
    }

    result.logicalTurnsAdded = 3;
    result.itemUseCounterBefore = *oldUseCounter;
    result.itemUseCounterAfter = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(*oldUseCounter) + std::uint32_t{1});

    MapRouteRuntime staged = runtime;
    if (!staged.stateDataRuntime().setBombTargetVariantAndDuration(
            stateIndex, targetBaseIndex, result.itemTier,
            result.logicalTurnsAdded) ||
        !staged.stateDataRuntime().setItemUseCounter(
            stateIndex, 7u, result.itemUseCounterAfter)) {
        result.status = NativeBombItemUseStatus::bomb_update_failed;
        return result;
    }

    runtime = std::move(staged);
    result.status = NativeBombItemUseStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
