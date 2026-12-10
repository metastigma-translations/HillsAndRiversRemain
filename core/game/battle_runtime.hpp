#pragma once

#include "../battle/battle_math.hpp"
#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace hills_and_rivers::game {

enum class BattleCasualtyApplicationStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    invalid_anchor_state,
    invalid_casualty_count,
    unknown_team_index,
    unavailable_soldier_slot,
    unavailable_dispatch_slot,
    invalid_side_total,
    invalid_loss_state,
    commit_failed
};

struct BattleCasualtyApplicationResult {
    BattleCasualtyApplicationStatus status{
        BattleCasualtyApplicationStatus::invalid_base_index};
    std::int32_t sideTotal{0};
    battle::CasualtyLossPartnerSelection partnerSelection{};
    battle::CoalitionLossResult losses{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCasualtyApplicationStatus::success;
    }
};

// Apply an already-computed side casualty count to one occupied BASE_DATA row.
// The caller chooses the native side anchor and supplies the entered-state mask;
// this adapter does not calculate DamageCalculate ratings, casualty trials or RNG.
[[nodiscard]] inline BattleCasualtyApplicationResult
applyBattleCasualtiesAtBase(
    MapRouteRuntime& runtime,
    std::int32_t baseIndex,
    std::int32_t anchorStateIndex,
    std::uint32_t enteredStateMask,
    std::int32_t casualtyCount) noexcept
{
    BattleCasualtyApplicationResult result{};

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(baseIndex);
    if (base == nullptr) {
        result.status = BattleCasualtyApplicationStatus::invalid_base_index;
        return result;
    }
    if (!base->occupied()) {
        result.status = BattleCasualtyApplicationStatus::unoccupied_base;
        return result;
    }
    if (anchorStateIndex < -1 ||
        anchorStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleCasualtyApplicationStatus::invalid_anchor_state;
        return result;
    }
    if (casualtyCount < 0) {
        result.status = BattleCasualtyApplicationStatus::invalid_casualty_count;
        return result;
    }

    StateDataRuntime::TeamIndexArray teamIndices{};
    if (anchorStateIndex != -1 &&
        !runtime.stateDataRuntime().copyTeamIndexByState(teamIndices)) {
        result.status = BattleCasualtyApplicationStatus::unknown_team_index;
        return result;
    }

    const auto selection = battle::resolveCasualtyLossPartnerSelection(
        anchorStateIndex, enteredStateMask, teamIndices);
    if (!selection.has_value()) {
        result.status = BattleCasualtyApplicationStatus::invalid_anchor_state;
        return result;
    }
    result.partnerSelection = *selection;

    battle::BattleLossState stagedState{};
    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        const auto soldiers = runtime.baseSoldierSlot(
            baseIndex, static_cast<std::int32_t>(slot));
        if (!soldiers.has_value()) {
            result.status =
                BattleCasualtyApplicationStatus::unavailable_soldier_slot;
            return result;
        }
        stagedState.soldiers[slot] = *soldiers;
    }

    for (std::size_t state = 0; state < kStateCount; ++state) {
        const std::int32_t stateIndex = static_cast<std::int32_t>(state);
        const auto dispatch = runtime.baseDispatchPool(baseIndex, stateIndex);
        const auto pending = runtime.pendingBaseSendAmount(baseIndex, stateIndex);
        if (!dispatch.has_value() || !pending.has_value()) {
            result.status =
                BattleCasualtyApplicationStatus::unavailable_dispatch_slot;
            return result;
        }
        stagedState.dispatchPool[state] = *dispatch;
        stagedState.pendingSend[state] = *pending;
    }

    const std::size_t anchorSlot = anchorStateIndex == -1
        ? kStateCount
        : static_cast<std::size_t>(anchorStateIndex);
    std::int64_t sideTotal = stagedState.soldiers[anchorSlot];
    for (std::size_t partner = 0; partner < kStateCount; ++partner) {
        if (selection->coalitionMembers[partner]) {
            sideTotal += stagedState.soldiers[partner];
        }
    }
    if (sideTotal <= 0 ||
        sideTotal > std::numeric_limits<std::int32_t>::max()) {
        result.status = BattleCasualtyApplicationStatus::invalid_side_total;
        return result;
    }

    battle::CoalitionLossRules rules{};
    rules.anchorSlot = anchorSlot;
    rules.sideTotal = static_cast<std::int32_t>(sideTotal);
    rules.coalitionMembers = selection->coalitionMembers;
    rules.eligiblePartnerLosses = selection->eligiblePartnerLosses;

    const battle::BattleLossState originalState = stagedState;
    if (!battle::tryApplyCoalitionLosses(
            stagedState, casualtyCount, rules, result.losses)) {
        result.status = BattleCasualtyApplicationStatus::invalid_loss_state;
        return result;
    }

    // Every index was validated while taking the snapshot. Still retain a
    // rollback path so a future setter contract change cannot leave a partial
    // battle update behind.
    std::array<std::size_t, kBaseSoldierSlotCount> writtenSoldierSlots{};
    std::array<std::size_t, kStateCount> writtenDispatchSlots{};
    std::size_t writtenSoldierCount = 0;
    std::size_t writtenDispatchCount = 0;

    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        if (stagedState.soldiers[slot] == originalState.soldiers[slot]) continue;
        if (!runtime.setBaseSoldierSlot(
                baseIndex, static_cast<std::int32_t>(slot),
                stagedState.soldiers[slot])) {
            for (std::size_t i = 0; i < writtenSoldierCount; ++i) {
                const std::size_t written = writtenSoldierSlots[i];
                (void)runtime.setBaseSoldierSlot(
                    baseIndex, static_cast<std::int32_t>(written),
                    originalState.soldiers[written]);
            }
            result.status = BattleCasualtyApplicationStatus::commit_failed;
            return result;
        }
        writtenSoldierSlots[writtenSoldierCount++] = slot;
    }

    for (std::size_t state = 0; state < kStateCount; ++state) {
        if (stagedState.dispatchPool[state] ==
            originalState.dispatchPool[state]) continue;
        const std::int32_t stateIndex = static_cast<std::int32_t>(state);
        if (!runtime.setBaseDispatchPool(
                baseIndex, stateIndex, stagedState.dispatchPool[state])) {
            for (std::size_t i = 0; i < writtenDispatchCount; ++i) {
                const std::size_t written = writtenDispatchSlots[i];
                (void)runtime.setBaseDispatchPool(
                    baseIndex, static_cast<std::int32_t>(written),
                    originalState.dispatchPool[written]);
            }
            for (std::size_t i = 0; i < writtenSoldierCount; ++i) {
                const std::size_t written = writtenSoldierSlots[i];
                (void)runtime.setBaseSoldierSlot(
                    baseIndex, static_cast<std::int32_t>(written),
                    originalState.soldiers[written]);
            }
            result.status = BattleCasualtyApplicationStatus::commit_failed;
            return result;
        }
        writtenDispatchSlots[writtenDispatchCount++] = state;
    }

    result.sideTotal = static_cast<std::int32_t>(sideTotal);
    result.status = BattleCasualtyApplicationStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
