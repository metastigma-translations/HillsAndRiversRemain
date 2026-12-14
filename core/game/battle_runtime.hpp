#pragma once

#include "../battle/battle_math.hpp"
#include "map_route_runtime.hpp"
#include "bomb_item_runtime.hpp"
#include "sally_mode_runtime_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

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


struct BattleEffectCounters {
    std::int32_t battle{0};
    std::int32_t offense{0};
    std::int32_t defense{0};
};

enum class BattleRoundCalculationStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    invalid_attacker_state,
    invalid_defender_state,
    unknown_team_index,
    unavailable_soldier_slot,
    unavailable_dispatch_slot,
    invalid_side_total,
    invalid_trial_count,
    invalid_union_parameter,
    invalid_participant_cap,
    invalid_side_rating,
    invalid_item_modifier,
    invalid_casualty_chance,
    invalid_random_roll
};

struct BattleRoundCalculationResult {
    BattleRoundCalculationStatus status{
        BattleRoundCalculationStatus::invalid_base_index};
    std::int32_t battleBaseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    std::int32_t defenderStateIndex{-1};
    std::uint32_t enteredStateMask{0};
    battle::BaseTypeOwnerRecords baseTypeOwnerSnapshot{};
    StateDataRuntime::TeamIndexArray teamIndexSnapshot{};
    battle::BattleLossState baseStateSnapshot{};
    std::int32_t trialCount{0};
    std::int32_t temporarySallyArmyBonus{0};
    std::int32_t attackerSideTotal{0};
    std::int32_t defenderSideTotal{0};
    std::int32_t attackerParticipantCap{0};
    std::int32_t defenderParticipantCap{0};
    std::int32_t attackerUnionParameter{0};
    std::int32_t defenderUnionParameter{0};
    std::int32_t attackerBaseRating{0};
    std::int32_t defenderBaseRating{0};
    battle::CombatRatings attackerRatings{};
    battle::CombatRatings defenderRatings{};
    std::int32_t attackerCasualtyChancePercent{0};
    std::int32_t defenderCasualtyChancePercent{0};
    battle::CasualtyLossPartnerSelection attackerLossPartners{};
    battle::CasualtyLossPartnerSelection defenderLossPartners{};
    battle::BattleTrialCasualties casualties{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleRoundCalculationStatus::success;
    }
};

// Calculate one DamageCalculate arithmetic/RNG pass from current BASE_DATA
// projections and explicit Game/STATE_DATA inputs. The runtime is not mutated.
// The engine is supplied by the caller so the caller owns seed/state chronology.
template <typename Engine>
[[nodiscard]] inline BattleRoundCalculationResult calculateBattleRound(
    const MapRouteRuntime& runtime,
    std::int32_t battleBaseIndex,
    std::int32_t attackerStateIndex,
    std::uint32_t enteredStateMask,
    const std::array<bool, kStateCount>& ruinedStates,
    const std::array<BattleEffectCounters, kStateCount>& itemCountersByState,
    std::int32_t temporarySallyArmyBonus,
    battle::NativeBattleSlice slice,
    Engine& engine)
{
    BattleRoundCalculationResult result{};

    const BaseRuntimeRecord* battleBase =
        runtime.baseRuntime().base(battleBaseIndex);
    if (battleBase == nullptr) {
        result.status = BattleRoundCalculationStatus::invalid_base_index;
        return result;
    }
    if (!battleBase->occupied()) {
        result.status = BattleRoundCalculationStatus::unoccupied_base;
        return result;
    }
    if (attackerStateIndex < 0 ||
        attackerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleRoundCalculationStatus::invalid_attacker_state;
        return result;
    }
    const std::int32_t defenderStateIndex = battleBase->ownerStateIndex;
    if (defenderStateIndex < -1 ||
        defenderStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleRoundCalculationStatus::invalid_defender_state;
        return result;
    }

    StateDataRuntime::TeamIndexArray teamIndices{};
    if (!runtime.stateDataRuntime().copyTeamIndexByState(teamIndices)) {
        result.status = BattleRoundCalculationStatus::unknown_team_index;
        return result;
    }

    battle::BaseTypeOwnerRecords baseRecords{};
    for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
        const BaseRuntimeRecord* base = runtime.baseRuntime().base(
            static_cast<std::int32_t>(baseIndex));
        if (base == nullptr) {
            result.status = BattleRoundCalculationStatus::invalid_base_index;
            return result;
        }
        baseRecords[baseIndex] = {
            static_cast<std::int32_t>(base->baseTypeIndex),
            static_cast<std::int32_t>(base->ownerStateIndex)
        };
    }

    battle::BattleLossState baseState{};
    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        const auto soldiers = runtime.baseSoldierSlot(
            battleBaseIndex, static_cast<std::int32_t>(slot));
        if (!soldiers.has_value()) {
            result.status = BattleRoundCalculationStatus::unavailable_soldier_slot;
            return result;
        }
        baseState.soldiers[slot] = *soldiers;
    }

    const auto attackerSelection =
        battle::resolveCasualtyLossPartnerSelection(
            attackerStateIndex, enteredStateMask, teamIndices);
    const auto defenderSelection =
        battle::resolveCasualtyLossPartnerSelection(
            defenderStateIndex, enteredStateMask, teamIndices);
    if (!attackerSelection.has_value() || !defenderSelection.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_side_total;
        return result;
    }
    result.attackerLossPartners = *attackerSelection;
    result.defenderLossPartners = *defenderSelection;

    for (std::size_t state = 0; state < kStateCount; ++state) {
        const std::int32_t stateIndex = static_cast<std::int32_t>(state);
        const auto dispatch = runtime.baseDispatchPool(
            battleBaseIndex, stateIndex);
        const auto pending = runtime.pendingBaseSendAmount(
            battleBaseIndex, stateIndex);
        if (!dispatch.has_value() || !pending.has_value()) {
            result.status =
                BattleRoundCalculationStatus::unavailable_dispatch_slot;
            return result;
        }
        baseState.dispatchPool[state] = *dispatch;
        baseState.pendingSend[state] = *pending;
    }

    result.battleBaseIndex = battleBaseIndex;
    result.attackerStateIndex = attackerStateIndex;
    result.defenderStateIndex = defenderStateIndex;
    result.enteredStateMask = enteredStateMask;
    result.temporarySallyArmyBonus = temporarySallyArmyBonus;
    result.baseTypeOwnerSnapshot = baseRecords;
    result.teamIndexSnapshot = teamIndices;
    result.baseStateSnapshot = baseState;

    const auto sideTotal = [&baseState](
        std::int32_t anchorState,
        const battle::CasualtyLossPartnerSelection& selection)
        -> std::optional<std::int32_t>
    {
        const std::size_t anchorSlot = anchorState == -1
            ? kStateCount : static_cast<std::size_t>(anchorState);
        std::int64_t total = baseState.soldiers[anchorSlot];
        for (std::size_t partner = 0; partner < kStateCount; ++partner) {
            if (selection.coalitionMembers[partner]) {
                total += baseState.soldiers[partner];
            }
        }
        if (total < 0 ||
            total > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
        return static_cast<std::int32_t>(total);
    };

    const auto attackerTotal = sideTotal(
        attackerStateIndex, *attackerSelection);
    const auto defenderTotal = sideTotal(
        defenderStateIndex, *defenderSelection);
    if (!attackerTotal.has_value() || !defenderTotal.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_side_total;
        return result;
    }
    result.attackerSideTotal = *attackerTotal;
    result.defenderSideTotal = *defenderTotal;

    const auto trialCount = battle::casualtyTrialCount(
        baseState.soldiers, temporarySallyArmyBonus);
    if (!trialCount.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_trial_count;
        return result;
    }
    result.trialCount = *trialCount;

    battle::UnionParamContext unionContext{};
    unionContext.enteredStateMask = enteredStateMask;
    for (std::size_t state = 0; state < kStateCount; ++state) {
        unionContext.states[state].teamIndex = teamIndices[state];
        unionContext.states[state].ruined = ruinedStates[state];
        unionContext.baseSoldiers[state] = baseState.soldiers[state];
    }

    const auto attackerUnion = battle::getUnionParamForState(
        slice, battleBaseIndex, attackerStateIndex, 1,
        baseRecords, unionContext);
    const auto defenderUnion = battle::getUnionParamForState(
        slice, battleBaseIndex, defenderStateIndex, 1,
        baseRecords, unionContext);
    if (!attackerUnion.has_value() || !defenderUnion.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_union_parameter;
        return result;
    }
    result.attackerUnionParameter = *attackerUnion;
    result.defenderUnionParameter = *defenderUnion;

    const auto attackerCap = battle::participantCap(
        result.trialCount, result.attackerSideTotal);
    const auto defenderCap = battle::participantCap(
        result.trialCount, result.defenderSideTotal);
    if (!attackerCap.has_value() || !defenderCap.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_participant_cap;
        return result;
    }
    result.attackerParticipantCap = *attackerCap;
    result.defenderParticipantCap = *defenderCap;

    const auto attackerBaseRating = battle::initialSideRating(
        result.trialCount, result.attackerSideTotal,
        result.attackerUnionParameter);
    const auto defenderBaseRating = battle::initialSideRating(
        result.trialCount, result.defenderSideTotal,
        result.defenderUnionParameter);
    if (!attackerBaseRating.has_value() || !defenderBaseRating.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_side_rating;
        return result;
    }
    result.attackerBaseRating = *attackerBaseRating;
    result.defenderBaseRating = *defenderBaseRating;

    const BattleEffectCounters attackerEffects =
        itemCountersByState[static_cast<std::size_t>(attackerStateIndex)];
    const BattleEffectCounters defenderEffects = defenderStateIndex == -1
        ? BattleEffectCounters{}
        : itemCountersByState[static_cast<std::size_t>(defenderStateIndex)];
    const auto attackerRatings = battle::applyItemRatingModifiers(
        result.attackerBaseRating,
        attackerEffects.battle,
        attackerEffects.offense,
        attackerEffects.defense);
    const auto defenderRatings = battle::applyItemRatingModifiers(
        result.defenderBaseRating,
        defenderEffects.battle,
        defenderEffects.offense,
        defenderEffects.defense);
    if (!attackerRatings.has_value() || !defenderRatings.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_item_modifier;
        return result;
    }
    result.attackerRatings = *attackerRatings;
    result.defenderRatings = *defenderRatings;

    const auto attackerChance = battle::attackerCasualtyChancePercent(
        result.attackerRatings, result.defenderRatings);
    const auto defenderChance = battle::defenderCasualtyChancePercent(
        result.attackerRatings, result.defenderRatings);
    if (!attackerChance.has_value() || !defenderChance.has_value()) {
        result.status = BattleRoundCalculationStatus::invalid_casualty_chance;
        return result;
    }
    result.attackerCasualtyChancePercent = *attackerChance;
    result.defenderCasualtyChancePercent = *defenderChance;

    if (!battle::tryRollBattleTrials(
            engine, result.trialCount,
            result.attackerCasualtyChancePercent,
            result.defenderCasualtyChancePercent,
            result.casualties)) {
        result.status = BattleRoundCalculationStatus::invalid_random_roll;
        return result;
    }

    result.status = BattleRoundCalculationStatus::success;
    return result;
}



enum class BattleRoundApplicationStatus {
    success,
    invalid_calculation_result,
    stale_snapshot,
    overlapping_coalitions,
    invalid_loss_state,
    unknown_active_state,
    unknown_loss_counters,
    unknown_sally_state,
    invalid_sally_army,
    commit_failed
};

struct BattleGameResultCounterUpdate {
    std::int32_t activeStateIndex{-1};
    bool includedSallyArmy{false};
    std::int32_t activeStateShare{0};
    std::int32_t opposingCoalitionLosses{0};
    std::int32_t opposingLossCredit{0};
    std::int32_t activeStateLosses{0};
    std::array<std::int32_t, 2> previousCounters{{0, 0}};
    std::array<std::int32_t, 2> updatedCounters{{0, 0}};
};

// The optional context joins the Game-owned active-state selector and the two
// +0xA808 result counters with the existing MapRouteRuntime casualty owner.
struct BattleRoundGameCounterContext {
    std::int32_t activeStateIndex{-1};
    const SallyModeRuntimeState* sallyMode{nullptr};
    BombItemRuntimeState* bombItem{nullptr};
};



struct BattleRoundApplicationResult {
    BattleRoundApplicationStatus status{
        BattleRoundApplicationStatus::invalid_calculation_result};
    battle::CoalitionLossResult attackerLosses{};
    battle::CoalitionLossResult defenderLosses{};
    std::optional<BattleGameResultCounterUpdate> gameResultCounters{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleRoundApplicationStatus::success;
    }
};

// Apply both precomputed side casualty counts from the exact snapshot used by
// calculateBattleRound. Each loss kernel runs against the same pre-round state;
// only disjoint side slots are merged. This avoids inventing sequential-write
// semantics for allied attackers/defenders, which are rejected explicitly.
[[nodiscard]] inline BattleRoundApplicationResult applyBattleRoundCasualties(
    MapRouteRuntime& runtime,
    const BattleRoundCalculationResult& round,
    const BattleRoundGameCounterContext* counterContext = nullptr) noexcept
{
    BattleRoundApplicationResult result{};
    if (!round ||
        round.battleBaseIndex < 0 ||
        round.battleBaseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        round.attackerStateIndex < 0 ||
        round.attackerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        round.defenderStateIndex < -1 ||
        round.defenderStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        round.trialCount < 0 ||
        round.casualties.side0 < 0 ||
        round.casualties.side1 < 0) {
        result.status = BattleRoundApplicationStatus::invalid_calculation_result;
        return result;
    }

    const BaseRuntimeRecord* battleBase =
        runtime.baseRuntime().base(round.battleBaseIndex);
    if (battleBase == nullptr || !battleBase->occupied()) {
        result.status = BattleRoundApplicationStatus::stale_snapshot;
        return result;
    }

    // GetUpParam depends on every base's current type/owner, so validate the
    // complete 100-record input snapshot before applying any precomputed loss.
    for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
        const BaseRuntimeRecord* current = runtime.baseRuntime().base(
            static_cast<std::int32_t>(baseIndex));
        if (current == nullptr ||
            static_cast<std::int32_t>(current->baseTypeIndex) !=
                round.baseTypeOwnerSnapshot[baseIndex].baseTypeIndex ||
            static_cast<std::int32_t>(current->ownerStateIndex) !=
                round.baseTypeOwnerSnapshot[baseIndex].ownerStateIndex) {
            result.status = BattleRoundApplicationStatus::stale_snapshot;
            return result;
        }
    }

    StateDataRuntime::TeamIndexArray currentTeams{};
    if (!runtime.stateDataRuntime().copyTeamIndexByState(currentTeams) ||
        currentTeams != round.teamIndexSnapshot) {
        result.status = BattleRoundApplicationStatus::stale_snapshot;
        return result;
    }

    battle::BattleLossState currentState{};
    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        const auto value = runtime.baseSoldierSlot(
            round.battleBaseIndex, static_cast<std::int32_t>(slot));
        if (!value.has_value()) {
            result.status = BattleRoundApplicationStatus::stale_snapshot;
            return result;
        }
        currentState.soldiers[slot] = *value;
    }
    for (std::size_t state = 0; state < kStateCount; ++state) {
        const std::int32_t stateIndex = static_cast<std::int32_t>(state);
        const auto dispatch = runtime.baseDispatchPool(
            round.battleBaseIndex, stateIndex);
        const auto pending = runtime.pendingBaseSendAmount(
            round.battleBaseIndex, stateIndex);
        if (!dispatch.has_value() || !pending.has_value()) {
            result.status = BattleRoundApplicationStatus::stale_snapshot;
            return result;
        }
        currentState.dispatchPool[state] = *dispatch;
        currentState.pendingSend[state] = *pending;
    }


    std::optional<std::array<std::int32_t, 2>> previousCounters{};
    bool includedSallyArmy = false;
    std::int32_t remainingSallyArmySoldiers = 0;
    if (counterContext != nullptr) {
        if (counterContext->activeStateIndex < 0 ||
            counterContext->activeStateIndex >=
                static_cast<std::int32_t>(kStateCount)) {
            result.status = BattleRoundApplicationStatus::unknown_active_state;
            return result;
        }
        if (counterContext->bombItem == nullptr) {
            result.status = BattleRoundApplicationStatus::unknown_loss_counters;
            return result;
        }
        previousCounters =
            counterContext->bombItem->rawFields().lossCounters;
        if (!previousCounters.has_value()) {
            result.status = BattleRoundApplicationStatus::unknown_loss_counters;
            return result;
        }
        if (counterContext->sallyMode == nullptr ||
            !counterContext->sallyMode->rawFields().modeFlag.has_value()) {
            result.status = BattleRoundApplicationStatus::unknown_sally_state;
            return result;
        }
        if (round.temporarySallyArmyBonus < 0) {
            result.status = BattleRoundApplicationStatus::invalid_sally_army;
            return result;
        }

        const auto& sallyFields = counterContext->sallyMode->rawFields();
        bool sallyBaseSelected = false;
        if (*sallyFields.modeFlag != 0u) {
            if (!sallyFields.selectedBaseIndex.has_value()) {
                result.status = BattleRoundApplicationStatus::unknown_sally_state;
                return result;
            }
            sallyBaseSelected =
                *sallyFields.selectedBaseIndex == round.battleBaseIndex;
        }

        if (sallyBaseSelected) {
            if (!sallyFields.activeStateIndex.has_value()) {
                result.status = BattleRoundApplicationStatus::unknown_sally_state;
                return result;
            }
            if (*sallyFields.activeStateIndex !=
                counterContext->activeStateIndex) {
                result.status = BattleRoundApplicationStatus::stale_snapshot;
                return result;
            }

            const std::int32_t ownerStateIndex =
                static_cast<std::int32_t>(battleBase->ownerStateIndex);
            if (ownerStateIndex < -1 ||
                ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
                result.status = BattleRoundApplicationStatus::stale_snapshot;
                return result;
            }
            if (ownerStateIndex >= 0) {
                includedSallyArmy =
                    counterContext->sallyMode->isSallyBase(
                        round.battleBaseIndex,
                        ownerStateIndex,
                        round.teamIndexSnapshot[
                            static_cast<std::size_t>(ownerStateIndex)],
                        round.teamIndexSnapshot[
                            static_cast<std::size_t>(
                                counterContext->activeStateIndex)]);
            }
        }

        if (includedSallyArmy) {
            if (!sallyFields.provisionalArmyIndex.has_value() ||
                *sallyFields.provisionalArmyIndex < 0 ||
                *sallyFields.provisionalArmyIndex >=
                    static_cast<std::int32_t>(kNativeArmyDataRecordCount)) {
                result.status = BattleRoundApplicationStatus::invalid_sally_army;
                return result;
            }
            const auto armyWords = runtime.armyRecordRawWords(
                static_cast<std::size_t>(*sallyFields.provisionalArmyIndex));
            if (!armyWords.has_value() || (*armyWords)[2] < 0 ||
                (*armyWords)[2] != round.temporarySallyArmyBonus) {
                result.status = BattleRoundApplicationStatus::invalid_sally_army;
                return result;
            }
            remainingSallyArmySoldiers = (*armyWords)[2];
        } else if (round.temporarySallyArmyBonus != 0) {
            result.status = BattleRoundApplicationStatus::invalid_sally_army;
            return result;
        }
    }

    const battle::BattleLossState& original = round.baseStateSnapshot;
    if (currentState.soldiers != original.soldiers ||
        currentState.dispatchPool != original.dispatchPool ||
        currentState.pendingSend != original.pendingSend ||
        battleBase->ownerStateIndex != round.defenderStateIndex) {
        result.status = BattleRoundApplicationStatus::stale_snapshot;
        return result;
    }

    std::array<bool, kStateCount> attackerSlots{};
    attackerSlots[static_cast<std::size_t>(round.attackerStateIndex)] = true;
    for (std::size_t state = 0; state < kStateCount; ++state) {
        attackerSlots[state] = attackerSlots[state] ||
            round.attackerLossPartners.coalitionMembers[state];
    }

    std::array<bool, kStateCount> defenderSlots{};
    if (round.defenderStateIndex >= 0) {
        defenderSlots[static_cast<std::size_t>(round.defenderStateIndex)] = true;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            defenderSlots[state] = defenderSlots[state] ||
                round.defenderLossPartners.coalitionMembers[state];
        }
    }

    for (std::size_t state = 0; state < kStateCount; ++state) {
        if (attackerSlots[state] && defenderSlots[state]) {
            result.status = BattleRoundApplicationStatus::overlapping_coalitions;
            return result;
        }
    }

    battle::CoalitionLossRules attackerRules{};
    attackerRules.anchorSlot =
        static_cast<std::size_t>(round.attackerStateIndex);
    attackerRules.sideTotal = round.attackerSideTotal;
    attackerRules.coalitionMembers =
        round.attackerLossPartners.coalitionMembers;
    attackerRules.eligiblePartnerLosses =
        round.attackerLossPartners.eligiblePartnerLosses;

    battle::CoalitionLossRules defenderRules{};
    defenderRules.anchorSlot = round.defenderStateIndex == -1
        ? kStateCount : static_cast<std::size_t>(round.defenderStateIndex);
    defenderRules.sideTotal = round.defenderSideTotal;
    defenderRules.coalitionMembers =
        round.defenderLossPartners.coalitionMembers;
    defenderRules.eligiblePartnerLosses =
        round.defenderLossPartners.eligiblePartnerLosses;

    battle::BattleLossState attackerState = original;
    battle::BattleLossState defenderState = original;
    if (!battle::tryApplyCoalitionLosses(
            attackerState, round.casualties.side0, attackerRules,
            result.attackerLosses) ||
        !battle::tryApplyCoalitionLosses(
            defenderState, round.casualties.side1, defenderRules,
            result.defenderLosses)) {
        result.status = BattleRoundApplicationStatus::invalid_loss_state;
        return result;
    }

    battle::BattleLossState combined = original;
    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        const bool attackerChanged =
            attackerState.soldiers[slot] != original.soldiers[slot];
        const bool defenderChanged =
            defenderState.soldiers[slot] != original.soldiers[slot];
        if (attackerChanged && defenderChanged) {
            result.status = BattleRoundApplicationStatus::overlapping_coalitions;
            return result;
        }
        if (attackerChanged) combined.soldiers[slot] = attackerState.soldiers[slot];
        if (defenderChanged) combined.soldiers[slot] = defenderState.soldiers[slot];
    }
    for (std::size_t state = 0; state < kStateCount; ++state) {
        const bool attackerChanged =
            attackerState.dispatchPool[state] != original.dispatchPool[state];
        const bool defenderChanged =
            defenderState.dispatchPool[state] != original.dispatchPool[state];
        if (attackerChanged && defenderChanged) {
            result.status = BattleRoundApplicationStatus::overlapping_coalitions;
            return result;
        }
        if (attackerChanged) {
            combined.dispatchPool[state] = attackerState.dispatchPool[state];
        }
        if (defenderChanged) {
            combined.dispatchPool[state] = defenderState.dispatchPool[state];
        }
    }


    std::optional<BattleGameResultCounterUpdate> counterUpdate{};
    if (counterContext != nullptr) {
        const std::size_t activeState =
            static_cast<std::size_t>(counterContext->activeStateIndex);
        const bool activeOnAttacker = attackerSlots[activeState];
        const bool activeOnDefender = defenderSlots[activeState];
        if (activeOnAttacker && activeOnDefender) {
            result.status = BattleRoundApplicationStatus::overlapping_coalitions;
            return result;
        }

        BattleGameResultCounterUpdate update{};
        update.activeStateIndex = counterContext->activeStateIndex;
        update.includedSallyArmy = includedSallyArmy;
        update.previousCounters = *previousCounters;

        std::int32_t activeTemporarySoldiers = original.soldiers[activeState];
        if (includedSallyArmy) {
            activeTemporarySoldiers =
                bomb_item_detail::addNativeInt32(
                    activeTemporarySoldiers, round.temporarySallyArmyBonus);
        }

        std::int32_t activeSideTotal = 0;
        std::int32_t activeSideCasualties = 0;
        if (activeOnAttacker) {
            activeSideTotal = round.attackerSideTotal;
            activeSideCasualties = round.casualties.side0;
        } else if (activeOnDefender) {
            activeSideTotal = round.defenderSideTotal;
            activeSideCasualties = round.casualties.side1;
        }
        if (activeSideTotal > 0) {
            const std::int64_t share =
                (static_cast<std::int64_t>(activeTemporarySoldiers) *
                 activeSideCasualties) / activeSideTotal;
            if (share < 0 ||
                share > std::numeric_limits<std::int32_t>::max()) {
                result.status = BattleRoundApplicationStatus::invalid_loss_state;
                return result;
            }
            update.activeStateShare = static_cast<std::int32_t>(share);
        }

        // Native sp+0xA4 sums losses outside the active state's direct team:
        // faction slots not allied to active, followed by the neutral slot.
        std::int32_t opposingLosses = 0;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            if (state == activeState ||
                round.teamIndexSnapshot[state] ==
                    round.teamIndexSnapshot[activeState]) {
                continue;
            }
            const std::int32_t loss =
                bomb_item_detail::subtractNativeInt32(
                    original.soldiers[state], combined.soldiers[state]);
            opposingLosses =
                bomb_item_detail::addNativeInt32(opposingLosses, loss);
        }
        const std::int32_t neutralLoss =
            bomb_item_detail::subtractNativeInt32(
                original.soldiers[kStateCount],
                combined.soldiers[kStateCount]);
        opposingLosses =
            bomb_item_detail::addNativeInt32(opposingLosses, neutralLoss);
        update.opposingCoalitionLosses = opposingLosses;
        update.opposingLossCredit =
            std::min(opposingLosses, update.activeStateShare);

        std::int32_t activeLoss =
            bomb_item_detail::subtractNativeInt32(
                activeTemporarySoldiers, combined.soldiers[activeState]);
        if (includedSallyArmy) {
            activeLoss = bomb_item_detail::subtractNativeInt32(
                activeLoss, remainingSallyArmySoldiers);
        }
        update.activeStateLosses = activeLoss;
        update.updatedCounters = {{
            bomb_item_detail::saturatingCounterAdd(
                (*previousCounters)[0], update.opposingLossCredit),
            bomb_item_detail::saturatingCounterAdd(
                (*previousCounters)[1], update.activeStateLosses)
        }};
        counterUpdate = update;
    }

    // Both kernels preserve pending-send values. Make that a checked contract.
    if (combined.pendingSend != original.pendingSend) {
        result.status = BattleRoundApplicationStatus::invalid_loss_state;
        return result;
    }

    std::array<std::size_t, kBaseSoldierSlotCount> writtenSoldierSlots{};
    std::array<std::size_t, kStateCount> writtenDispatchSlots{};
    std::size_t writtenSoldierCount = 0;
    std::size_t writtenDispatchCount = 0;

    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        if (combined.soldiers[slot] == original.soldiers[slot]) continue;
        if (!runtime.setBaseSoldierSlot(
                round.battleBaseIndex, static_cast<std::int32_t>(slot),
                combined.soldiers[slot])) {
            for (std::size_t i = 0; i < writtenSoldierCount; ++i) {
                const std::size_t written = writtenSoldierSlots[i];
                (void)runtime.setBaseSoldierSlot(
                    round.battleBaseIndex, static_cast<std::int32_t>(written),
                    original.soldiers[written]);
            }
            result.status = BattleRoundApplicationStatus::commit_failed;
            return result;
        }
        writtenSoldierSlots[writtenSoldierCount++] = slot;
    }

    for (std::size_t state = 0; state < kStateCount; ++state) {
        if (combined.dispatchPool[state] == original.dispatchPool[state]) continue;
        const std::int32_t stateIndex = static_cast<std::int32_t>(state);
        if (!runtime.setBaseDispatchPool(
                round.battleBaseIndex, stateIndex,
                combined.dispatchPool[state])) {
            for (std::size_t i = 0; i < writtenDispatchCount; ++i) {
                const std::size_t written = writtenDispatchSlots[i];
                (void)runtime.setBaseDispatchPool(
                    round.battleBaseIndex, static_cast<std::int32_t>(written),
                    original.dispatchPool[written]);
            }
            for (std::size_t i = 0; i < writtenSoldierCount; ++i) {
                const std::size_t written = writtenSoldierSlots[i];
                (void)runtime.setBaseSoldierSlot(
                    round.battleBaseIndex, static_cast<std::int32_t>(written),
                    original.soldiers[written]);
            }
            result.status = BattleRoundApplicationStatus::commit_failed;
            return result;
        }
        writtenDispatchSlots[writtenDispatchCount++] = state;
    }

    if (counterContext != nullptr && counterUpdate.has_value()) {
        if (!counterContext->bombItem->setLossCounters(
                counterUpdate->updatedCounters)) {
            for (std::size_t i = 0; i < writtenDispatchCount; ++i) {
                const std::size_t written = writtenDispatchSlots[i];
                (void)runtime.setBaseDispatchPool(
                    round.battleBaseIndex, static_cast<std::int32_t>(written),
                    original.dispatchPool[written]);
            }
            for (std::size_t i = 0; i < writtenSoldierCount; ++i) {
                const std::size_t written = writtenSoldierSlots[i];
                (void)runtime.setBaseSoldierSlot(
                    round.battleBaseIndex, static_cast<std::int32_t>(written),
                    original.soldiers[written]);
            }
            result.status = BattleRoundApplicationStatus::commit_failed;
            return result;
        }
        result.gameResultCounters = counterUpdate;
    }

    result.status = BattleRoundApplicationStatus::success;
    return result;
}

inline BattleRoundApplicationResult applyBattleRoundCasualties(
    MapRouteRuntime& runtime,
    const BattleRoundCalculationResult& round,
    std::int32_t activeStateIndex,
    const SallyModeRuntimeState& sallyMode,
    BombItemRuntimeState& bombItem) noexcept
{
    const BattleRoundGameCounterContext context{
        activeStateIndex, &sallyMode, &bombItem
    };
    return applyBattleRoundCasualties(runtime, round, &context);
}


enum class BattleRoundOutcomeKind {
    attacker_eliminated,
    battle_continues,
    defender_eliminated_requires_settlement
};

enum class BattleRoundOutcomeStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    no_active_battle,
    invalid_attacker_state,
    invalid_defender_state,
    same_owner_no_battle,
    unknown_team_index,
    unavailable_soldier_slot,
    invalid_soldier_total
};

struct BattleRoundOutcomeResult {
    BattleRoundOutcomeStatus status{
        BattleRoundOutcomeStatus::invalid_base_index};
    std::int32_t baseIndex{-1};
    BattleRoundOutcomeKind outcome{
        BattleRoundOutcomeKind::attacker_eliminated};
    std::int32_t attackerStateIndex{-1};
    std::int32_t defenderStateIndex{-1};
    std::int32_t attackerSideTotal{0};
    std::int32_t defenderSideTotal{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleRoundOutcomeStatus::success;
    }
};

// Read-only DamageCalculate outcome gate after casualty application. It
// reproduces GetTotalSoldier(anchor): anchor plus every direct same-team
// partner, with no entered-mask, ruined-state or positive-partner gate.
[[nodiscard]] inline BattleRoundOutcomeResult evaluateBattleRoundOutcome(
    const MapRouteRuntime& runtime,
    std::int32_t baseIndex) noexcept
{
    BattleRoundOutcomeResult result{};
    const BaseRuntimeRecord* base = runtime.baseRuntime().base(baseIndex);
    if (base == nullptr) {
        result.status = BattleRoundOutcomeStatus::invalid_base_index;
        return result;
    }
    if (!base->occupied()) {
        result.status = BattleRoundOutcomeStatus::unoccupied_base;
        return result;
    }
    if (!base->battleAttackerStateIndex.has_value() ||
        *base->battleAttackerStateIndex == -1) {
        result.status = BattleRoundOutcomeStatus::no_active_battle;
        return result;
    }

    const std::int32_t attackerStateIndex =
        *base->battleAttackerStateIndex;
    const std::int32_t defenderStateIndex = base->ownerStateIndex;
    if (attackerStateIndex < 0 ||
        attackerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleRoundOutcomeStatus::invalid_attacker_state;
        return result;
    }
    if (defenderStateIndex < -1 ||
        defenderStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleRoundOutcomeStatus::invalid_defender_state;
        return result;
    }
    if (attackerStateIndex == defenderStateIndex) {
        result.status = BattleRoundOutcomeStatus::same_owner_no_battle;
        return result;
    }

    StateDataRuntime::TeamIndexArray teamIndices{};
    if (!runtime.stateDataRuntime().copyTeamIndexByState(teamIndices)) {
        result.status = BattleRoundOutcomeStatus::unknown_team_index;
        return result;
    }

    battle::BattleLossState state{};
    for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
        const auto soldiers = runtime.baseSoldierSlot(
            baseIndex, static_cast<std::int32_t>(slot));
        if (!soldiers.has_value()) {
            result.status = BattleRoundOutcomeStatus::unavailable_soldier_slot;
            return result;
        }
        state.soldiers[slot] = *soldiers;
    }

    const auto attackerSelection =
        battle::resolveCasualtyLossPartnerSelection(
            attackerStateIndex, 0, teamIndices);
    const auto defenderSelection =
        battle::resolveCasualtyLossPartnerSelection(
            defenderStateIndex, 0, teamIndices);
    if (!attackerSelection.has_value() || !defenderSelection.has_value()) {
        result.status = BattleRoundOutcomeStatus::invalid_soldier_total;
        return result;
    }

    const auto sideTotal = [&state](
        std::int32_t anchorState,
        const battle::CasualtyLossPartnerSelection& selection)
        -> std::optional<std::int32_t>
    {
        const std::size_t anchorSlot = anchorState == -1
            ? kStateCount : static_cast<std::size_t>(anchorState);
        if (state.soldiers[anchorSlot] < 0) return std::nullopt;
        std::int64_t total = state.soldiers[anchorSlot];
        for (std::size_t partner = 0; partner < kStateCount; ++partner) {
            if (!selection.coalitionMembers[partner]) continue;
            if (state.soldiers[partner] < 0) return std::nullopt;
            total += state.soldiers[partner];
        }
        if (total < 0 ||
            total > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
        return static_cast<std::int32_t>(total);
    };

    const auto attackerTotal = sideTotal(
        attackerStateIndex, *attackerSelection);
    const auto defenderTotal = sideTotal(
        defenderStateIndex, *defenderSelection);
    if (!attackerTotal.has_value() || !defenderTotal.has_value()) {
        result.status = BattleRoundOutcomeStatus::invalid_soldier_total;
        return result;
    }

    result.baseIndex = baseIndex;
    result.attackerStateIndex = attackerStateIndex;
    result.defenderStateIndex = defenderStateIndex;
    result.attackerSideTotal = *attackerTotal;
    result.defenderSideTotal = *defenderTotal;

    // Preserve native branch precedence: an empty attacker wins the first
    // decision even when the defender is also empty.
    if (*attackerTotal == 0) {
        result.outcome = BattleRoundOutcomeKind::attacker_eliminated;
    } else if (*defenderTotal > 0) {
        result.outcome = BattleRoundOutcomeKind::battle_continues;
    } else {
        result.outcome =
            BattleRoundOutcomeKind::defender_eliminated_requires_settlement;
    }
    result.status = BattleRoundOutcomeStatus::success;
    return result;
}



enum class BattleRoundOutcomeTransitionStatus {
    success,
    invalid_outcome,
    stale_outcome,
    settlement_required,
    write_failed
};

struct BattleRoundOutcomeTransitionResult {
    BattleRoundOutcomeTransitionStatus status{
        BattleRoundOutcomeTransitionStatus::invalid_outcome};
    BattleRoundOutcomeKind outcome{
        BattleRoundOutcomeKind::attacker_eliminated};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleRoundOutcomeTransitionStatus::success;
    }
};

// Apply only the two base-local non-settlement writes confirmed in
// DamageCalculate. Re-evaluate the outcome first so a stale read-only result
// cannot clear the wrong marker or raw word.
[[nodiscard]] inline BattleRoundOutcomeTransitionResult
applyBattleRoundOutcomeBaseFlags(
    MapRouteRuntime& runtime,
    const BattleRoundOutcomeResult& outcome) noexcept
{
    BattleRoundOutcomeTransitionResult result{};
    result.outcome = outcome.outcome;
    if (!outcome ||
        outcome.baseIndex < 0 ||
        outcome.baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = BattleRoundOutcomeTransitionStatus::invalid_outcome;
        return result;
    }

    const BattleRoundOutcomeResult current =
        evaluateBattleRoundOutcome(runtime, outcome.baseIndex);
    if (!current ||
        current.outcome != outcome.outcome ||
        current.attackerStateIndex != outcome.attackerStateIndex ||
        current.defenderStateIndex != outcome.defenderStateIndex ||
        current.attackerSideTotal != outcome.attackerSideTotal ||
        current.defenderSideTotal != outcome.defenderSideTotal) {
        result.status = BattleRoundOutcomeTransitionStatus::stale_outcome;
        return result;
    }

    switch (outcome.outcome) {
    case BattleRoundOutcomeKind::attacker_eliminated:
        if (!runtime.setBattleAttackerStateIndex(outcome.baseIndex, -1)) {
            result.status = BattleRoundOutcomeTransitionStatus::write_failed;
            return result;
        }
        result.status = BattleRoundOutcomeTransitionStatus::success;
        return result;
    case BattleRoundOutcomeKind::battle_continues:
        if (!runtime.setRawBattleWord20(outcome.baseIndex, 0)) {
            result.status = BattleRoundOutcomeTransitionStatus::write_failed;
            return result;
        }
        result.status = BattleRoundOutcomeTransitionStatus::success;
        return result;
    case BattleRoundOutcomeKind::defender_eliminated_requires_settlement:
        result.status = BattleRoundOutcomeTransitionStatus::settlement_required;
        return result;
    }
    result.status = BattleRoundOutcomeTransitionStatus::invalid_outcome;
    return result;
}


enum class BattleSettlementBranch {
    ordinary_capture,
    sally_nonzero_pending_transfer,
    sally_zero_pending_cleanup_then_capture
};

enum class BattleSettlementActionKind {
    set_base_user,
    copy_pending_send_to_soldier_slot,
    overwrite_dispatch_from_soldier_slot,
    clear_pending_send,
    army_init,
    write_game_byte,
    write_game_word,
    write_base_word,
    play_capture_sound,
    item_drop,
    event_check,
    assign_attacker_head_base
};

struct BattleSettlementAction {
    BattleSettlementActionKind kind{BattleSettlementActionKind::set_base_user};
    std::int32_t arg0{0};
    std::int32_t arg1{0};
    std::int32_t arg2{0};
    std::int32_t arg3{0};
};

enum class BattleSettlementPlanStatus {
    success,
    invalid_outcome,
    stale_outcome,
    invalid_base_owner,
    invalid_active_state,
    invalid_army_index,
    invalid_attacker_head_base,
    action_capacity_exceeded
};

struct BattleSettlementPlan {
    BattleSettlementPlanStatus status{
        BattleSettlementPlanStatus::invalid_outcome};
    BattleSettlementBranch branch{BattleSettlementBranch::ordinary_capture};
    std::int32_t baseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    std::int32_t defenderStateIndex{-1};
    std::int32_t activeStateIndex{-1};
    std::int32_t rawPendingSendWord{0};
    std::int32_t currentArmyIndex{-1};
    std::int32_t ownerBeforeSettlement{-1};
    std::int32_t baseTypeIndex{-1};
    std::int32_t attackerHeadBaseBefore{-1};
    std::array<std::int32_t, 5> battleSoldierSlots{};
    std::array<std::int32_t, kStateCount> teamIndexByState{};
    std::array<BattleSettlementAction, 16> actions{};
    std::size_t actionCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleSettlementPlanStatus::success;
    }
};

[[nodiscard]] inline bool battleSettlementHasSetBaseUserAction(
    const BattleSettlementPlan& plan,
    std::int32_t baseIndex,
    std::int32_t ownerStateIndex) noexcept
{
    if (plan.actionCount > plan.actions.size()) return false;
    for (std::size_t index = 0; index < plan.actionCount; ++index) {
        const BattleSettlementAction& action = plan.actions[index];
        if (action.kind == BattleSettlementActionKind::set_base_user &&
            action.arg0 == baseIndex && action.arg1 == ownerStateIndex) {
            return true;
        }
    }
    return false;
}


// Build (but do not execute) the exact ordered terminal-settlement request.
// IsSallyBase results are explicit caller inputs; active state, raw pending
// word and provisional army index belong to Game state outside MapRouteRuntime.
[[nodiscard]] inline BattleSettlementPlan buildBattleSettlementPlan(
    const MapRouteRuntime& runtime,
    const BattleRoundOutcomeResult& outcome,
    bool firstIsSallyBaseResult,
    bool zeroPendingIsSallyBaseRecheckResult,
    std::int32_t activeStateIndex,
    std::int32_t rawPendingSendWord,
    std::int32_t currentArmyIndex,
    std::int32_t attackerHeadBaseIndex) noexcept
{
    BattleSettlementPlan plan{};
    if (!outcome ||
        outcome.outcome !=
            BattleRoundOutcomeKind::defender_eliminated_requires_settlement ||
        outcome.baseIndex < 0 ||
        outcome.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        outcome.attackerStateIndex < 0 ||
        outcome.attackerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        outcome.defenderStateIndex < -1 ||
        outcome.defenderStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        plan.status = BattleSettlementPlanStatus::invalid_outcome;
        return plan;
    }

    const BaseRuntimeRecord* base =
        runtime.baseRuntime().base(outcome.baseIndex);
    const BattleRoundOutcomeResult current =
        evaluateBattleRoundOutcome(runtime, outcome.baseIndex);
    if (base == nullptr || !base->occupied() ||
        !current ||
        current.outcome != outcome.outcome ||
        current.attackerStateIndex != outcome.attackerStateIndex ||
        current.defenderStateIndex != outcome.defenderStateIndex ||
        current.attackerSideTotal != outcome.attackerSideTotal ||
        current.defenderSideTotal != outcome.defenderSideTotal) {
        plan.status = BattleSettlementPlanStatus::stale_outcome;
        return plan;
    }
    if (base->ownerStateIndex != outcome.defenderStateIndex) {
        plan.status = BattleSettlementPlanStatus::invalid_base_owner;
        return plan;
    }
    plan.baseIndex = outcome.baseIndex;
    plan.attackerStateIndex = outcome.attackerStateIndex;
    plan.defenderStateIndex = outcome.defenderStateIndex;
    plan.activeStateIndex = activeStateIndex;
    plan.rawPendingSendWord = rawPendingSendWord;
    plan.currentArmyIndex = currentArmyIndex;
    plan.ownerBeforeSettlement = base->ownerStateIndex;
    plan.baseTypeIndex = base->baseTypeIndex;
    plan.attackerHeadBaseBefore = attackerHeadBaseIndex;
    if (!runtime.stateDataRuntime().copyTeamIndexByState(
            plan.teamIndexByState)) {
        plan.status = BattleSettlementPlanStatus::stale_outcome;
        return plan;
    }
    for (std::size_t slot = 0; slot < plan.battleSoldierSlots.size(); ++slot) {
        const auto soldiers = runtime.baseSoldierSlot(
            outcome.baseIndex, static_cast<std::int32_t>(slot));
        if (!soldiers.has_value()) {
            plan.status = BattleSettlementPlanStatus::stale_outcome;
            return plan;
        }
        plan.battleSoldierSlots[slot] = *soldiers;
    }
    if (attackerHeadBaseIndex < -1 ||
        attackerHeadBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        plan.status = BattleSettlementPlanStatus::invalid_attacker_head_base;
        return plan;
    }

    const auto append = [&plan](
        BattleSettlementActionKind kind,
        std::int32_t arg0 = 0,
        std::int32_t arg1 = 0,
        std::int32_t arg2 = 0,
        std::int32_t arg3 = 0) noexcept -> bool
    {
        if (plan.actionCount >= plan.actions.size()) return false;
        plan.actions[plan.actionCount++] = {kind, arg0, arg1, arg2, arg3};
        return true;
    };

    const auto appendGameCleanup = [&append]() noexcept -> bool {
        return append(BattleSettlementActionKind::write_game_byte, 0xA698, 0)
            && append(BattleSettlementActionKind::write_game_byte, 0xA61C, 0)
            && append(BattleSettlementActionKind::write_game_byte, 0xA6C8, 0)
            && append(BattleSettlementActionKind::write_game_word, 0xA6AC, -1);
    };

    const auto appendOrdinaryCapture = [&]() noexcept -> bool {
        if (!append(BattleSettlementActionKind::play_capture_sound, 4) ||
            !append(BattleSettlementActionKind::item_drop, outcome.baseIndex) ||
            !append(BattleSettlementActionKind::event_check,
                    outcome.baseIndex, 2, 4, outcome.attackerStateIndex) ||
            !append(BattleSettlementActionKind::write_base_word,
                    outcome.baseIndex, 0x1C, -1) ||
            !append(BattleSettlementActionKind::set_base_user,
                    outcome.baseIndex, outcome.attackerStateIndex) ||
            !append(BattleSettlementActionKind::event_check,
                    outcome.baseIndex, 2, 6, outcome.attackerStateIndex)) {
            return false;
        }
        if (attackerHeadBaseIndex == -1) {
            if (!append(BattleSettlementActionKind::assign_attacker_head_base,
                        outcome.attackerStateIndex, outcome.baseIndex)) return false;
            if (!append(BattleSettlementActionKind::event_check,
                        outcome.baseIndex, 2, 5, outcome.attackerStateIndex)) {
                return false;
            }
        }
        return true;
    };

    if (firstIsSallyBaseResult) {
        if (activeStateIndex < 0 ||
            activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            plan.status = BattleSettlementPlanStatus::invalid_active_state;
            return plan;
        }
        if (currentArmyIndex < 0 ||
            currentArmyIndex >= static_cast<std::int32_t>(
                kNativeArmyDataRecordCount)) {
            plan.status = BattleSettlementPlanStatus::invalid_army_index;
            return plan;
        }

        if (rawPendingSendWord != 0) {
            plan.branch = BattleSettlementBranch::sally_nonzero_pending_transfer;
            if (base->ownerStateIndex != activeStateIndex &&
                !append(BattleSettlementActionKind::set_base_user,
                        outcome.baseIndex, activeStateIndex)) {
                plan.status = BattleSettlementPlanStatus::action_capacity_exceeded;
                return plan;
            }
            if (!append(BattleSettlementActionKind::copy_pending_send_to_soldier_slot,
                        outcome.baseIndex, activeStateIndex, rawPendingSendWord) ||
                !append(BattleSettlementActionKind::overwrite_dispatch_from_soldier_slot,
                        outcome.baseIndex, activeStateIndex) ||
                !append(BattleSettlementActionKind::clear_pending_send,
                        outcome.baseIndex, activeStateIndex, 0) ||
                !append(BattleSettlementActionKind::army_init, currentArmyIndex) ||
                !appendGameCleanup() ||
                !append(BattleSettlementActionKind::write_base_word,
                        outcome.baseIndex, 0x20, 0)) {
                plan.status = BattleSettlementPlanStatus::action_capacity_exceeded;
                return plan;
            }
            plan.status = BattleSettlementPlanStatus::success;
            return plan;
        }

        if (zeroPendingIsSallyBaseRecheckResult) {
            plan.branch =
                BattleSettlementBranch::sally_zero_pending_cleanup_then_capture;
            if (base->ownerStateIndex != activeStateIndex &&
                !append(BattleSettlementActionKind::set_base_user,
                        outcome.baseIndex, activeStateIndex)) {
                plan.status = BattleSettlementPlanStatus::action_capacity_exceeded;
                return plan;
            }
            if (!append(BattleSettlementActionKind::army_init, currentArmyIndex) ||
                !appendGameCleanup() ||
                !append(BattleSettlementActionKind::write_base_word,
                        outcome.baseIndex, 0x20, 0)) {
                plan.status = BattleSettlementPlanStatus::action_capacity_exceeded;
                return plan;
            }
        }
    }

    plan.branch = plan.branch ==
            BattleSettlementBranch::sally_zero_pending_cleanup_then_capture
        ? plan.branch
        : BattleSettlementBranch::ordinary_capture;
    if (!appendOrdinaryCapture()) {
        plan.status = BattleSettlementPlanStatus::action_capacity_exceeded;
        return plan;
    }

    plan.status = BattleSettlementPlanStatus::success;
    return plan;
}


enum class SallyPendingTransferApplicationStatus {
    success,
    invalid_plan,
    owner_transition_required,
    stale_runtime_state,
    missing_sally_state,
    missing_runtime_value,
    runtime_write_failed
};

struct SallyPendingTransferApplicationResult {
    SallyPendingTransferApplicationStatus status{
        SallyPendingTransferApplicationStatus::invalid_plan};
    std::int32_t transferredPendingWord{0};
    std::int32_t baseIndex{-1};
    std::int32_t activeStateIndex{-1};
    std::int32_t armyIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SallyPendingTransferApplicationStatus::success;
    }
};

// Apply the internal Sally nonzero-pending transfer after the planned
// SetBaseUser(active) owner transition has completed. That native SetBaseUser
// path clears +0xA698; when no owner transition was planned, the Sally flag
// must still be active here.
[[nodiscard]] inline SallyPendingTransferApplicationResult
applySallyNonzeroPendingSettlementTransfer(
    MapRouteRuntime& runtime,
    SallyModeRuntimeState& sallyMode,
    const BattleSettlementPlan& plan) noexcept
{
    SallyPendingTransferApplicationResult result{};
    result.baseIndex = plan.baseIndex;
    result.activeStateIndex = plan.activeStateIndex;
    result.armyIndex = plan.currentArmyIndex;
    result.transferredPendingWord = plan.rawPendingSendWord;

    if (!plan ||
        plan.branch != BattleSettlementBranch::sally_nonzero_pending_transfer ||
        plan.baseIndex < 0 ||
        plan.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        plan.activeStateIndex < 0 ||
        plan.activeStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        plan.currentArmyIndex < 0 ||
        plan.currentArmyIndex >= static_cast<std::int32_t>(
            kNativeArmyDataRecordCount) ||
        plan.rawPendingSendWord == 0) {
        result.status = SallyPendingTransferApplicationStatus::invalid_plan;
        return result;
    }

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(plan.baseIndex);
    if (base == nullptr || !base->occupied()) {
        result.status = SallyPendingTransferApplicationStatus::stale_runtime_state;
        return result;
    }
    if (base->ownerStateIndex != plan.activeStateIndex) {
        result.status =
            SallyPendingTransferApplicationStatus::owner_transition_required;
        return result;
    }
    if (base->battleAttackerStateIndex !=
        std::optional<std::int32_t>{plan.attackerStateIndex} ||
        !base->rawBattleWord20.has_value()) {
        result.status = SallyPendingTransferApplicationStatus::stale_runtime_state;
        return result;
    }

    const SallyModeRuntimeState::RawFields originalSally =
        sallyMode.rawFields();
    const bool activeOwnerTransitionPlanned =
        battleSettlementHasSetBaseUserAction(
            plan, plan.baseIndex, plan.activeStateIndex);
    if (!originalSally.modeFlag.has_value() ||
        (activeOwnerTransitionPlanned
             ? *originalSally.modeFlag != 0
             : *originalSally.modeFlag == 0) ||
        !originalSally.selectedBaseIndex.has_value() ||
        *originalSally.selectedBaseIndex != plan.baseIndex ||
        !originalSally.activeStateIndex.has_value() ||
        *originalSally.activeStateIndex != plan.activeStateIndex ||
        !originalSally.provisionalArmyIndex.has_value() ||
        *originalSally.provisionalArmyIndex != plan.currentArmyIndex) {
        result.status = SallyPendingTransferApplicationStatus::missing_sally_state;
        return result;
    }

    const auto oldSoldier = runtime.baseSoldierSlot(
        plan.baseIndex, plan.activeStateIndex);
    const auto oldDispatch = runtime.baseDispatchPool(
        plan.baseIndex, plan.activeStateIndex);
    const auto oldPending = runtime.pendingBaseSendAmount(
        plan.baseIndex, plan.activeStateIndex);
    const auto oldArmy = runtime.armyRecordRawWords(
        static_cast<std::size_t>(plan.currentArmyIndex));
    if (!oldSoldier.has_value() || !oldDispatch.has_value() ||
        !oldPending.has_value() || !oldArmy.has_value()) {
        result.status = SallyPendingTransferApplicationStatus::missing_runtime_value;
        return result;
    }
    if (*oldPending != plan.rawPendingSendWord || *oldPending == 0 ||
        (*oldArmy)[0] != plan.activeStateIndex) {
        result.status = SallyPendingTransferApplicationStatus::stale_runtime_state;
        return result;
    }

    SallyModeRuntimeState::RawFields nextSally = originalSally;
    nextSally.modeFlag = 0;
    nextSally.rawByteA61C = 0;
    nextSally.rawByteA6C8 = 0;
    nextSally.rawWordA6AC = -1;

    const auto rollback = [&]() noexcept {
        (void)runtime.setBaseSoldierSlot(
            plan.baseIndex, plan.activeStateIndex, *oldSoldier);
        (void)runtime.setBaseDispatchPool(
            plan.baseIndex, plan.activeStateIndex, *oldDispatch);
        (void)runtime.setPendingBaseSendAmount(
            plan.baseIndex, plan.activeStateIndex, *oldPending);
        (void)runtime.restoreArmyRecordRawWords(
            static_cast<std::size_t>(plan.currentArmyIndex), *oldArmy);
        sallyMode.restoreRawFields(originalSally);
        (void)runtime.setRawBattleWord20(
            plan.baseIndex, *base->rawBattleWord20);
    };

    if (!runtime.setBaseSoldierSlot(
            plan.baseIndex, plan.activeStateIndex, plan.rawPendingSendWord) ||
        !runtime.setBaseDispatchPool(
            plan.baseIndex, plan.activeStateIndex, plan.rawPendingSendWord) ||
        !runtime.setPendingBaseSendAmount(
            plan.baseIndex, plan.activeStateIndex, 0) ||
        !runtime.applyArmyInitPartialReset(
            static_cast<std::size_t>(plan.currentArmyIndex))) {
        rollback();
        result.status = SallyPendingTransferApplicationStatus::runtime_write_failed;
        return result;
    }

    sallyMode.restoreRawFields(nextSally);
    if (!runtime.setRawBattleWord20(plan.baseIndex, 0)) {
        rollback();
        result.status = SallyPendingTransferApplicationStatus::runtime_write_failed;
        return result;
    }

    result.status = SallyPendingTransferApplicationStatus::success;
    return result;
}


enum class SallyZeroPendingCleanupStatus {
    success,
    invalid_plan,
    owner_transition_required,
    stale_runtime_state,
    missing_sally_state,
    missing_runtime_value,
    runtime_write_failed
};

struct SallyZeroPendingCleanupResult {
    SallyZeroPendingCleanupStatus status{
        SallyZeroPendingCleanupStatus::invalid_plan};
    std::int32_t baseIndex{-1};
    std::int32_t activeStateIndex{-1};
    std::int32_t armyIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SallyZeroPendingCleanupStatus::success;
    }
};

// Apply only the internal Sally zero-pending cleanup that precedes ordinary
// capture. If the plan includes SetBaseUser(active), that caller-owned operation
// must already have cleared +0xA698; otherwise the Sally mode must still be active.
[[nodiscard]] inline SallyZeroPendingCleanupResult
applySallyZeroPendingSettlementCleanup(
    MapRouteRuntime& runtime,
    SallyModeRuntimeState& sallyMode,
    const BattleSettlementPlan& plan) noexcept
{
    SallyZeroPendingCleanupResult result{};
    result.baseIndex = plan.baseIndex;
    result.activeStateIndex = plan.activeStateIndex;
    result.armyIndex = plan.currentArmyIndex;

    if (!plan ||
        plan.branch !=
            BattleSettlementBranch::sally_zero_pending_cleanup_then_capture ||
        plan.baseIndex < 0 ||
        plan.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        plan.activeStateIndex < 0 ||
        plan.activeStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        plan.currentArmyIndex < 0 ||
        plan.currentArmyIndex >= static_cast<std::int32_t>(
            kNativeArmyDataRecordCount) ||
        plan.rawPendingSendWord != 0) {
        result.status = SallyZeroPendingCleanupStatus::invalid_plan;
        return result;
    }

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(plan.baseIndex);
    if (base == nullptr || !base->occupied()) {
        result.status = SallyZeroPendingCleanupStatus::stale_runtime_state;
        return result;
    }
    if (base->ownerStateIndex != plan.activeStateIndex) {
        result.status =
            SallyZeroPendingCleanupStatus::owner_transition_required;
        return result;
    }
    if (base->battleAttackerStateIndex !=
            std::optional<std::int32_t>{plan.attackerStateIndex} ||
        !base->rawBattleWord20.has_value()) {
        result.status = SallyZeroPendingCleanupStatus::stale_runtime_state;
        return result;
    }

    const SallyModeRuntimeState::RawFields originalSally =
        sallyMode.rawFields();
    const bool activeOwnerTransitionPlanned =
        battleSettlementHasSetBaseUserAction(
            plan, plan.baseIndex, plan.activeStateIndex);
    if (!originalSally.modeFlag.has_value() ||
        (activeOwnerTransitionPlanned
             ? *originalSally.modeFlag != 0
             : *originalSally.modeFlag == 0) ||
        !originalSally.selectedBaseIndex.has_value() ||
        *originalSally.selectedBaseIndex != plan.baseIndex ||
        !originalSally.activeStateIndex.has_value() ||
        *originalSally.activeStateIndex != plan.activeStateIndex ||
        !originalSally.provisionalArmyIndex.has_value() ||
        *originalSally.provisionalArmyIndex != plan.currentArmyIndex) {
        result.status = SallyZeroPendingCleanupStatus::missing_sally_state;
        return result;
    }

    const auto oldPending = runtime.pendingBaseSendAmount(
        plan.baseIndex, plan.activeStateIndex);
    const auto oldArmy = runtime.armyRecordRawWords(
        static_cast<std::size_t>(plan.currentArmyIndex));
    if (!oldPending.has_value() || !oldArmy.has_value()) {
        result.status = SallyZeroPendingCleanupStatus::missing_runtime_value;
        return result;
    }
    if (*oldPending != 0 || (*oldArmy)[0] != plan.activeStateIndex) {
        result.status = SallyZeroPendingCleanupStatus::stale_runtime_state;
        return result;
    }

    SallyModeRuntimeState::RawFields nextSally = originalSally;
    nextSally.modeFlag = 0;
    nextSally.rawByteA61C = 0;
    nextSally.rawByteA6C8 = 0;
    nextSally.rawWordA6AC = -1;

    const auto rollback = [&]() noexcept {
        (void)runtime.restoreArmyRecordRawWords(
            static_cast<std::size_t>(plan.currentArmyIndex), *oldArmy);
        sallyMode.restoreRawFields(originalSally);
        (void)runtime.setRawBattleWord20(
            plan.baseIndex, *base->rawBattleWord20);
    };

    if (!runtime.applyArmyInitPartialReset(
            static_cast<std::size_t>(plan.currentArmyIndex))) {
        rollback();
        result.status = SallyZeroPendingCleanupStatus::runtime_write_failed;
        return result;
    }

    sallyMode.restoreRawFields(nextSally);
    if (!runtime.setRawBattleWord20(plan.baseIndex, 0)) {
        rollback();
        result.status = SallyZeroPendingCleanupStatus::runtime_write_failed;
        return result;
    }

    result.status = SallyZeroPendingCleanupStatus::success;
    return result;
}


enum class BattleCaptureSetBaseUserPreparationStatus {
    success,
    invalid_plan,
    unsupported_branch,
    capture_callbacks_not_dispatched,
    stale_runtime_state,
    missing_sally_state,
    set_base_user_preparation_failed,
    battle_marker_write_failed
};

struct BattleCaptureSetBaseUserPreparationResult {
    BattleCaptureSetBaseUserPreparationStatus status{
        BattleCaptureSetBaseUserPreparationStatus::invalid_plan};
    SetBaseUserNotificationStatus setBaseUserStatus{
        SetBaseUserNotificationStatus::invalid_base_index};
    PreparedSetBaseUserTransition setBaseUser{};
    std::int32_t baseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    BattleSettlementBranch branch{BattleSettlementBranch::ordinary_capture};
    std::int32_t attackerHeadBaseBefore{-1};
    bool battleAttackerMarkerCleared{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCaptureSetBaseUserPreparationStatus::success;
    }
};

// Link the ordered battle settlement plan to SetBaseUser phase one.
// The caller must already have dispatched Sound(4), ItemDrop and
// EventCheck(2,4), in that order. This helper then clears BASE_DATA +0x1C
// and prepares (but does not execute) SetBaseUser(attacker). Its returned
// notification requests must still be dispatched before phase two.
[[nodiscard]] inline BattleCaptureSetBaseUserPreparationResult
prepareBattleCaptureSetBaseUserTransition(
    MapRouteRuntime& runtime,
    const BattleSettlementPlan& plan,
    bool preCaptureCallbacksDispatched,
    const SallyModeRuntimeState* sallyMode = nullptr) noexcept
{
    BattleCaptureSetBaseUserPreparationResult result{};
    result.baseIndex = plan.baseIndex;
    result.attackerStateIndex = plan.attackerStateIndex;
    result.branch = plan.branch;
    result.attackerHeadBaseBefore = plan.attackerHeadBaseBefore;

    if (!plan ||
        plan.baseIndex < 0 ||
        plan.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        plan.attackerStateIndex < 0 ||
        plan.attackerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        plan.defenderStateIndex < -1 ||
        plan.defenderStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        plan.ownerBeforeSettlement != plan.defenderStateIndex ||
        plan.baseTypeIndex < 0 ||
        plan.baseTypeIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
        return result;
    }

    if (plan.branch != BattleSettlementBranch::ordinary_capture &&
        plan.branch !=
            BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) {
        result.status =
            BattleCaptureSetBaseUserPreparationStatus::unsupported_branch;
        return result;
    }
    if (!preCaptureCallbacksDispatched) {
        result.status =
            BattleCaptureSetBaseUserPreparationStatus::capture_callbacks_not_dispatched;
        return result;
    }

    // Validate the action subsequence rather than assuming ordinary capture
    // starts at index zero: Sally's zero-pending cleanup is a prefix.
    std::size_t captureStart = 0;
    if (plan.branch ==
        BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) {
        if (plan.activeStateIndex < 0 ||
            plan.activeStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            plan.rawPendingSendWord != 0 ||
            plan.currentArmyIndex < 0 ||
            plan.currentArmyIndex >= static_cast<std::int32_t>(
                kNativeArmyDataRecordCount)) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
            return result;
        }
        if (plan.ownerBeforeSettlement != plan.activeStateIndex) {
            if (captureStart >= plan.actionCount ||
                plan.actions[captureStart].kind !=
                    BattleSettlementActionKind::set_base_user ||
                plan.actions[captureStart].arg0 != plan.baseIndex ||
                plan.actions[captureStart].arg1 != plan.activeStateIndex) {
                result.status =
                    BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
                return result;
            }
            ++captureStart;
        }
        const auto matches = [&plan](std::size_t index,
                                     BattleSettlementActionKind kind,
                                     std::int32_t arg0,
                                     std::int32_t arg1 = 0,
                                     std::int32_t arg2 = 0,
                                     std::int32_t arg3 = 0) noexcept {
            if (index >= plan.actionCount) return false;
            const auto& action = plan.actions[index];
            return action.kind == kind && action.arg0 == arg0 &&
                action.arg1 == arg1 && action.arg2 == arg2 &&
                action.arg3 == arg3;
        };
        if (!matches(captureStart++, BattleSettlementActionKind::army_init,
                     plan.currentArmyIndex) ||
            !matches(captureStart++, BattleSettlementActionKind::write_game_byte,
                     0xA698, 0) ||
            !matches(captureStart++, BattleSettlementActionKind::write_game_byte,
                     0xA61C, 0) ||
            !matches(captureStart++, BattleSettlementActionKind::write_game_byte,
                     0xA6C8, 0) ||
            !matches(captureStart++, BattleSettlementActionKind::write_game_word,
                     0xA6AC, -1) ||
            !matches(captureStart++, BattleSettlementActionKind::write_base_word,
                     plan.baseIndex, 0x20, 0)) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
            return result;
        }
    }

    const auto matches = [&plan](std::size_t index,
                                 BattleSettlementActionKind kind,
                                 std::int32_t arg0,
                                 std::int32_t arg1 = 0,
                                 std::int32_t arg2 = 0,
                                 std::int32_t arg3 = 0) noexcept {
        if (index >= plan.actionCount) return false;
        const auto& action = plan.actions[index];
        return action.kind == kind && action.arg0 == arg0 &&
            action.arg1 == arg1 && action.arg2 == arg2 &&
            action.arg3 == arg3;
    };
    if (!matches(captureStart, BattleSettlementActionKind::play_capture_sound, 4) ||
        !matches(captureStart + 1, BattleSettlementActionKind::item_drop,
                 plan.baseIndex) ||
        !matches(captureStart + 2, BattleSettlementActionKind::event_check,
                 plan.baseIndex, 2, 4, plan.attackerStateIndex) ||
        !matches(captureStart + 3, BattleSettlementActionKind::write_base_word,
                 plan.baseIndex, 0x1C, -1) ||
        !matches(captureStart + 4, BattleSettlementActionKind::set_base_user,
                 plan.baseIndex, plan.attackerStateIndex) ||
        !matches(captureStart + 5, BattleSettlementActionKind::event_check,
                 plan.baseIndex, 2, 6, plan.attackerStateIndex)) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
        return result;
    }

    const std::size_t trailing = plan.actionCount - (captureStart + 6);
    if (plan.attackerHeadBaseBefore < -1 ||
        plan.attackerHeadBaseBefore >= static_cast<std::int32_t>(kBaseCount) ||
        trailing != (plan.attackerHeadBaseBefore == -1 ? 2U : 0U)) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
        return result;
    }
    if (trailing == 2 &&
        (!matches(captureStart + 6,
                  BattleSettlementActionKind::assign_attacker_head_base,
                  plan.attackerStateIndex, plan.baseIndex) ||
         !matches(captureStart + 7, BattleSettlementActionKind::event_check,
                  plan.baseIndex, 2, 5, plan.attackerStateIndex))) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::invalid_plan;
        return result;
    }

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(plan.baseIndex);
    const std::int32_t expectedCurrentOwner =
        plan.branch == BattleSettlementBranch::ordinary_capture
            ? plan.ownerBeforeSettlement
            : plan.activeStateIndex;
    if (base == nullptr || !base->occupied() ||
        base->baseTypeIndex != plan.baseTypeIndex ||
        base->ownerStateIndex != expectedCurrentOwner ||
        base->battleAttackerStateIndex !=
            std::optional<std::int32_t>{plan.attackerStateIndex} ||
        !base->rawBattleWord20.has_value()) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::stale_runtime_state;
        return result;
    }

    std::array<std::int32_t, kStateCount> currentTeams{};
    if (!runtime.stateDataRuntime().copyTeamIndexByState(currentTeams) ||
        currentTeams != plan.teamIndexByState) {
        result.status = BattleCaptureSetBaseUserPreparationStatus::stale_runtime_state;
        return result;
    }
    for (std::size_t slot = 0; slot < plan.battleSoldierSlots.size(); ++slot) {
        const auto currentSoldiers = runtime.baseSoldierSlot(
            plan.baseIndex, static_cast<std::int32_t>(slot));
        if (!currentSoldiers.has_value() ||
            *currentSoldiers != plan.battleSoldierSlots[slot]) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::stale_runtime_state;
            return result;
        }
    }

    if (plan.branch ==
        BattleSettlementBranch::sally_zero_pending_cleanup_then_capture) {
        if (sallyMode == nullptr) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::missing_sally_state;
            return result;
        }
        const SallyModeRuntimeState::RawFields& raw = sallyMode->rawFields();
        const auto pending = runtime.pendingBaseSendAmount(
            plan.baseIndex, plan.activeStateIndex);
        const auto army = runtime.armyRecordRawWords(
            static_cast<std::size_t>(plan.currentArmyIndex));
        if (!raw.modeFlag.has_value() || *raw.modeFlag != 0 ||
            !raw.selectedBaseIndex.has_value() ||
            *raw.selectedBaseIndex != plan.baseIndex ||
            !raw.activeStateIndex.has_value() ||
            *raw.activeStateIndex != plan.activeStateIndex ||
            !raw.provisionalArmyIndex.has_value() ||
            *raw.provisionalArmyIndex != plan.currentArmyIndex ||
            raw.rawByteA61C != std::optional<std::uint8_t>{0} ||
            raw.rawByteA6C8 != std::optional<std::uint8_t>{0} ||
            raw.rawWordA6AC != std::optional<std::int32_t>{-1} ||
            !pending.has_value() || *pending != 0 ||
            !army.has_value() || (*army)[0] != -1 ||
            (*army)[1] != -1 || (*army)[2] != 0 ||
            *base->rawBattleWord20 != 0) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::stale_runtime_state;
            return result;
        }
    } else {
        const BattleRoundOutcomeResult current =
            evaluateBattleRoundOutcome(runtime, plan.baseIndex);
        if (!current ||
            current.outcome !=
                BattleRoundOutcomeKind::defender_eliminated_requires_settlement ||
            current.attackerStateIndex != plan.attackerStateIndex ||
            current.defenderStateIndex != plan.defenderStateIndex) {
            result.status = BattleCaptureSetBaseUserPreparationStatus::stale_runtime_state;
            return result;
        }
    }

    // Preparing SetBaseUser is read-only. Complete this preflight before
    // clearing the battle marker, so a failed preparation cannot half-apply.
    result.setBaseUser = runtime.prepareSetBaseUserTransition(
        plan.baseIndex, plan.attackerStateIndex);
    result.setBaseUserStatus = result.setBaseUser.status;
    if (!result.setBaseUser ||
        result.setBaseUser.previousOwnerStateIndex != expectedCurrentOwner ||
        result.setBaseUser.newOwnerStateIndex != plan.attackerStateIndex) {
        result.status =
            BattleCaptureSetBaseUserPreparationStatus::set_base_user_preparation_failed;
        return result;
    }

    if (!runtime.setBattleAttackerStateIndex(plan.baseIndex, -1)) {
        result.status =
            BattleCaptureSetBaseUserPreparationStatus::battle_marker_write_failed;
        return result;
    }

    result.battleAttackerMarkerCleared = true;
    result.status = BattleCaptureSetBaseUserPreparationStatus::success;
    return result;
}


enum class BattleCaptureSetBaseUserPhaseTwoStatus {
    success,
    invalid_preparation,
    stale_battle_marker,
    set_base_user_apply_failed
};

struct BattleCaptureSetBaseUserPhaseTwoResult {
    BattleCaptureSetBaseUserPhaseTwoStatus status{
        BattleCaptureSetBaseUserPhaseTwoStatus::invalid_preparation};
    SetBaseUserTransitionApplyStatus applyStatus{
        SetBaseUserTransitionApplyStatus::invalid_preparation};
    SetBaseUserTransitionApplyResult setBaseUser{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCaptureSetBaseUserPhaseTwoStatus::success;
    }
};

// Enter the existing SetBaseUser phase-two apply only after the caller has
// dispatched phase-one EventCheck(4,5), then optional PopupSetIn.
[[nodiscard]] inline BattleCaptureSetBaseUserPhaseTwoResult
applyBattleCaptureSetBaseUserAfterNotifications(
    MapRouteRuntime& runtime,
    const BattleCaptureSetBaseUserPreparationResult& preparation,
    bool setBaseUserNotificationsDispatched,
    std::int32_t activeStateIndex,
    std::int32_t gameBgmModeFlagA7E4,
    std::uint32_t enteredStateMaskA7EC,
    const std::array<std::int32_t,kStateCount>& getSoldierTotalByState,
    const std::array<std::int32_t,kStateCount>& speedBonusTimer0ByState,
    SallyModeRuntimeState& sallyMode) noexcept
{
    BattleCaptureSetBaseUserPhaseTwoResult result{};
    if (!preparation || !preparation.battleAttackerMarkerCleared ||
        !preparation.setBaseUser ||
        preparation.baseIndex != preparation.setBaseUser.baseIndex ||
        preparation.attackerStateIndex != preparation.setBaseUser.newOwnerStateIndex) {
        result.status =
            BattleCaptureSetBaseUserPhaseTwoStatus::invalid_preparation;
        return result;
    }

    const PreparedSetBaseUserTransition& prepared = preparation.setBaseUser;
    const BaseRuntimeRecord* base =
        runtime.baseRuntime().base(prepared.baseIndex);
    if (base == nullptr || !base->occupied() ||
        base->baseTypeIndex != prepared.baseTypeIndex ||
        base->ownerStateIndex != prepared.previousOwnerStateIndex ||
        base->battleAttackerStateIndex !=
            std::optional<std::int32_t>{-1}) {
        result.status =
            BattleCaptureSetBaseUserPhaseTwoStatus::stale_battle_marker;
        return result;
    }

    result.setBaseUser = runtime.applySetBaseUserTransitionAfterNotifications(
        prepared,
        setBaseUserNotificationsDispatched,
        activeStateIndex,
        gameBgmModeFlagA7E4,
        enteredStateMaskA7EC,
        getSoldierTotalByState,
        speedBonusTimer0ByState,
        sallyMode);
    result.applyStatus = result.setBaseUser.status;
    if (!result.setBaseUser) {
        result.status =
            BattleCaptureSetBaseUserPhaseTwoStatus::set_base_user_apply_failed;
        return result;
    }

    result.status = BattleCaptureSetBaseUserPhaseTwoStatus::success;
    return result;
}

enum class BattleCapturePostSetBaseUserStatus {
    success,
    invalid_plan,
    invalid_phase_two,
    invalid_phase_three,
    bgm_not_dispatched,
    stale_runtime_state,
    sorted_base_refresh_failed
};

struct BattleCapturePostSetBaseUserResult {
    BattleCapturePostSetBaseUserStatus status{
        BattleCapturePostSetBaseUserStatus::invalid_plan};
    SortedBaseDataUpdateStatus sortedBaseRefreshStatus{
        SortedBaseDataUpdateStatus::invalid_base_record};
    BattleSettlementAction eventCheck26{};
    std::int32_t baseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    bool hasEventCheck26{false};
    bool attackerHeadBaseAssignmentPending{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCapturePostSetBaseUserStatus::success;
    }
};

// Complete SetBaseUser's local phase-three tail (including BGM acknowledgement
// and the explicit sorted-base refresh) before exposing battle EventCheck(2,6).
[[nodiscard]] inline BattleCapturePostSetBaseUserResult
completeBattleCaptureAfterSetBaseUser(
    MapRouteRuntime& runtime,
    const BattleSettlementPlan& plan,
    const BattleCaptureSetBaseUserPreparationResult& preparation,
    const SetBaseUserTransitionApplyResult& phaseTwo,
    const SetBaseUserPostHeadContinuationResult& phaseThree,
    bool pendingBgmRequestDispatched) noexcept
{
    BattleCapturePostSetBaseUserResult result{};
    if (!plan ||
        plan.baseIndex < 0 ||
        plan.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        plan.attackerStateIndex < 0 ||
        plan.attackerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
        plan.attackerHeadBaseBefore < -1 ||
        plan.attackerHeadBaseBefore >= static_cast<std::int32_t>(kBaseCount) ||
        (plan.branch != BattleSettlementBranch::ordinary_capture &&
         plan.branch !=
             BattleSettlementBranch::sally_zero_pending_cleanup_then_capture)) {
        result.status = BattleCapturePostSetBaseUserStatus::invalid_plan;
        return result;
    }
    if (!preparation || !preparation.battleAttackerMarkerCleared ||
        !preparation.setBaseUser ||
        preparation.baseIndex != plan.baseIndex ||
        preparation.attackerStateIndex != plan.attackerStateIndex ||
        preparation.branch != plan.branch ||
        preparation.attackerHeadBaseBefore != plan.attackerHeadBaseBefore) {
        result.status = BattleCapturePostSetBaseUserStatus::invalid_phase_two;
        return result;
    }
    if (!phaseTwo || phaseTwo.transitionGeneration == 0 ||
        phaseTwo.changedBaseIndex != plan.baseIndex ||
        phaseTwo.newOwnerStateIndex != plan.attackerStateIndex ||
        phaseTwo.changedBaseIndex != preparation.setBaseUser.baseIndex ||
        phaseTwo.changedBaseTypeIndex != preparation.setBaseUser.baseTypeIndex ||
        phaseTwo.previousOwnerStateIndex !=
            preparation.setBaseUser.previousOwnerStateIndex ||
        phaseTwo.newOwnerStateIndex != preparation.setBaseUser.newOwnerStateIndex) {
        result.status = BattleCapturePostSetBaseUserStatus::invalid_phase_two;
        return result;
    }
    if (!phaseThree || !phaseThree.sortedBaseRefreshPending ||
        phaseThree.bgm.status != phaseTwo.pendingBgmRequest.status ||
        phaseThree.bgm.bgmIndex != phaseTwo.pendingBgmRequest.bgmIndex) {
        result.status = BattleCapturePostSetBaseUserStatus::invalid_phase_three;
        return result;
    }
    if (phaseThree.bgm.status == SetBaseUserBgmRequestStatus::request_bgm &&
        !pendingBgmRequestDispatched) {
        result.status = BattleCapturePostSetBaseUserStatus::bgm_not_dispatched;
        return result;
    }

    bool hasBattleEventCheck26 = false;
    bool hasAttackerHeadAssignment = false;
    bool hasBattleEventCheck25 = false;
    for (std::size_t index = 0; index < plan.actionCount; ++index) {
        const auto& action = plan.actions[index];
        if (action.kind == BattleSettlementActionKind::event_check &&
            action.arg0 == plan.baseIndex && action.arg1 == 2 &&
            action.arg2 == 6 && action.arg3 == plan.attackerStateIndex) {
            hasBattleEventCheck26 = true;
        }
        if (action.kind == BattleSettlementActionKind::assign_attacker_head_base &&
            action.arg0 == plan.attackerStateIndex && action.arg1 == plan.baseIndex) {
            hasAttackerHeadAssignment = true;
        }
        if (action.kind == BattleSettlementActionKind::event_check &&
            action.arg0 == plan.baseIndex && action.arg1 == 2 &&
            action.arg2 == 5 && action.arg3 == plan.attackerStateIndex) {
            hasBattleEventCheck25 = true;
        }
    }
    const bool expectedHeadAssignment = plan.attackerHeadBaseBefore == -1;
    if (!hasBattleEventCheck26 ||
        hasAttackerHeadAssignment != expectedHeadAssignment ||
        hasBattleEventCheck25 != expectedHeadAssignment) {
        result.status = BattleCapturePostSetBaseUserStatus::invalid_plan;
        return result;
    }

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(plan.baseIndex);
    const auto attackerHead = runtime.stateDataRuntime().mainHeadBaseIndex(
        plan.attackerStateIndex);
    if (base == nullptr || !base->occupied() ||
        base->baseTypeIndex != phaseTwo.changedBaseTypeIndex ||
        base->ownerStateIndex != plan.attackerStateIndex ||
        base->battleAttackerStateIndex != std::optional<std::int32_t>{-1} ||
        !attackerHead.has_value() ||
        *attackerHead != plan.attackerHeadBaseBefore) {
        result.status = BattleCapturePostSetBaseUserStatus::stale_runtime_state;
        return result;
    }

    const SortedBaseDataUpdateStatus sortedStatus =
        runtime.updateSortedBaseData();
    result.sortedBaseRefreshStatus = sortedStatus;
    if (sortedStatus != SortedBaseDataUpdateStatus::success) {
        result.status = BattleCapturePostSetBaseUserStatus::sorted_base_refresh_failed;
        return result;
    }

    result.eventCheck26 = {
        BattleSettlementActionKind::event_check,
        plan.baseIndex, 2, 6, plan.attackerStateIndex};
    result.baseIndex = plan.baseIndex;
    result.attackerStateIndex = plan.attackerStateIndex;
    result.hasEventCheck26 = true;
    result.attackerHeadBaseAssignmentPending =
        plan.attackerHeadBaseBefore == -1;
    result.status = BattleCapturePostSetBaseUserStatus::success;
    return result;
}

enum class BattleCaptureAttackerHeadBaseApplyStatus {
    success,
    no_assignment_required,
    invalid_completion,
    event_check26_not_dispatched,
    stale_attacker_head,
    state_data_write_failed
};

struct BattleCaptureAttackerHeadBaseApplyResult {
    BattleCaptureAttackerHeadBaseApplyStatus status{
        BattleCaptureAttackerHeadBaseApplyStatus::invalid_completion};
    BattleSettlementAction eventCheck25{};
    bool hasEventCheck25{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleCaptureAttackerHeadBaseApplyStatus::success ||
            status == BattleCaptureAttackerHeadBaseApplyStatus::no_assignment_required;
    }
};

// Apply the optional attacker STATE_DATA +0x04 write only after the caller
// confirms EventCheck(2,6). EventCheck(2,5) is returned after that write.
[[nodiscard]] inline BattleCaptureAttackerHeadBaseApplyResult
applyBattleCaptureAttackerHeadBaseAfterEventCheck26(
    MapRouteRuntime& runtime,
    const BattleSettlementPlan& plan,
    const BattleCapturePostSetBaseUserResult& completion,
    bool eventCheck26Dispatched) noexcept
{
    BattleCaptureAttackerHeadBaseApplyResult result{};
    if (!completion || !completion.hasEventCheck26 ||
        completion.baseIndex != plan.baseIndex ||
        completion.attackerStateIndex != plan.attackerStateIndex ||
        completion.eventCheck26.kind != BattleSettlementActionKind::event_check ||
        completion.eventCheck26.arg0 != plan.baseIndex ||
        completion.eventCheck26.arg1 != 2 ||
        completion.eventCheck26.arg2 != 6 ||
        completion.eventCheck26.arg3 != plan.attackerStateIndex) {
        result.status = BattleCaptureAttackerHeadBaseApplyStatus::invalid_completion;
        return result;
    }
    if (!eventCheck26Dispatched) {
        result.status =
            BattleCaptureAttackerHeadBaseApplyStatus::event_check26_not_dispatched;
        return result;
    }
    if (!completion.attackerHeadBaseAssignmentPending) {
        result.status =
            BattleCaptureAttackerHeadBaseApplyStatus::no_assignment_required;
        return result;
    }
    if (!plan || plan.attackerHeadBaseBefore != -1 ||
        plan.baseIndex < 0 ||
        plan.baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
        plan.attackerStateIndex < 0 ||
        plan.attackerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = BattleCaptureAttackerHeadBaseApplyStatus::invalid_completion;
        return result;
    }

    const BaseRuntimeRecord* base = runtime.baseRuntime().base(plan.baseIndex);
    const auto currentHead = runtime.stateDataRuntime().mainHeadBaseIndex(
        plan.attackerStateIndex);
    if (base == nullptr || !base->occupied() ||
        base->ownerStateIndex != plan.attackerStateIndex ||
        !currentHead.has_value() || *currentHead != -1) {
        result.status = BattleCaptureAttackerHeadBaseApplyStatus::stale_attacker_head;
        return result;
    }
    if (!runtime.stateDataRuntime().setMainHeadBaseIndex(
            plan.attackerStateIndex, plan.baseIndex)) {
        result.status =
            BattleCaptureAttackerHeadBaseApplyStatus::state_data_write_failed;
        return result;
    }

    result.eventCheck25 = {
        BattleSettlementActionKind::event_check,
        plan.baseIndex, 2, 5, plan.attackerStateIndex};
    result.hasEventCheck25 = true;
    result.status = BattleCaptureAttackerHeadBaseApplyStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
