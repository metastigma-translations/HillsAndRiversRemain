#pragma once

// Native Scene::Game::ArmyArrival() decisions for arrivals that can be
// completed without the separate GetBasePath/SetArmyMove AI relay service.

#include "map_route_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

enum class ArmyArrivalStatus {
    battle_started,
    merged_into_target,
    waiting_for_existing_battle,
    get_base_path_required,
    route_relay_required,
    route_relay_prepared,
    route_relay_started,
    event_check_not_dispatched,
    invalid_army_slot,
    invalid_army_owner,
    invalid_target_base,
    invalid_target_owner,
    unknown_target_battle_marker,
    invalid_existing_attacker,
    unknown_team_index,
    invalid_important_base,
    get_base_path_failed,
    route_speed_timer_unavailable,
    route_chain_unavailable,
    route_speed_update_failed,
    route_dispatch_unavailable,
    invalid_path_direction,
    unknown_direction_reservation,
    route_release_failed,
    battle_handoff_failed,
    merge_failed,
    army_init_failed,
    progress_commit_failed
};

struct ArmyArrivalEventCheckRequest {
    std::int32_t eventType{2};
    std::int32_t selector{0};
    std::int32_t argument3{0};
    std::int32_t argument4{0};
};

struct ArmyArrivalRouteAnimationRequest {
    std::size_t armySlot{0};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t direction{-1};
    std::int32_t ownerStateIndex{-1};
};

struct ArmyArrivalResult {
    ArmyArrivalStatus status{ArmyArrivalStatus::invalid_army_slot};
    std::size_t armySlot{0};
    std::int32_t armyOwnerStateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t targetOwnerStateIndex{-1};
    std::int32_t existingAttackerStateIndex{-1};
    std::int32_t importantBaseIndex{-1};
    std::optional<std::int32_t> requestedRelayDirection{};
    std::optional<ArmyArrivalEventCheckRequest> routeStartEventCheck{};
    std::optional<ArmyArrivalRouteAnimationRequest> routeAnimation{};
    bool routeReservationReleased{false};
    bool routeRelayPrepared{false};
    bool dispatchAccountingCommitted{false};
    bool armyInitialized{false};

    [[nodiscard]] bool completed() const noexcept {
        return status == ArmyArrivalStatus::battle_started ||
            status == ArmyArrivalStatus::merged_into_target ||
            status == ArmyArrivalStatus::waiting_for_existing_battle ||
            status == ArmyArrivalStatus::route_relay_prepared ||
            status == ArmyArrivalStatus::route_relay_started;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return completed();
    }
};

namespace army_arrival_detail {

enum class AllianceStatus {
    allied,
    opposed,
    unknown_team
};

[[nodiscard]] inline AllianceStatus isSameOrAllied(
    const StateDataRuntime& stateData,
    std::int32_t firstState,
    std::int32_t secondState) noexcept
{
    if (firstState == secondState) return AllianceStatus::allied;
    if (firstState == -1 || secondState == -1) {
        return AllianceStatus::opposed;
    }
    const auto firstTeam = stateData.teamIndex(firstState);
    const auto secondTeam = stateData.teamIndex(secondState);
    if (!firstTeam.has_value() || !secondTeam.has_value()) {
        return AllianceStatus::unknown_team;
    }
    return *firstTeam == *secondTeam
        ? AllianceStatus::allied
        : AllianceStatus::opposed;
}

[[nodiscard]] inline bool validStateOrNeutral(std::int32_t state) noexcept {
    return state >= -1 &&
        state < static_cast<std::int32_t>(kStateCount);
}

} // namespace army_arrival_detail

// The caller must dispatch EventCheck(2,2,targetBase,0) before entering
// ArmyArrival. For an AI army whose +0x04 important-base field is neither -1
// nor the reached target, the caller must also supply GetBasePath's result.
// nullopt means GetBasePath has not been evaluated; -1 means no path exists.
// A valid free route direction starts the next native SetArmyMove route.
 // The returned EventCheck(2,0,sourceBase,0) must be dispatched by the engine
 // before commitArmyDispatch() is applied; the route animation is returned as
 // an explicit presentation request.
[[nodiscard]] inline ArmyArrivalResult resolveArmyArrival(
    MapRouteRuntime& mapRuntime,
    std::size_t armySlot,
    bool arrivalEventCheckDispatched,
    std::optional<std::int32_t> getBasePathDirection = std::nullopt)
{
    using namespace army_arrival_detail;

    ArmyArrivalResult result{};
    result.armySlot = armySlot;
    if (!arrivalEventCheckDispatched) {
        result.status = ArmyArrivalStatus::event_check_not_dispatched;
        return result;
    }

    const ArmyRouteState* army = mapRuntime.armyRoute(armySlot);
    if (army == nullptr) {
        result.status = ArmyArrivalStatus::invalid_army_slot;
        return result;
    }
    const auto armyWords = army->rawWords();
    const std::int32_t armyOwner = armyWords[0];
    const std::int32_t importantBase = armyWords[1];
    const std::int32_t targetBaseIndex = armyWords[5];
    if (armyOwner < 0 ||
        armyOwner >= static_cast<std::int32_t>(kStateCount)) {
        result.status = ArmyArrivalStatus::invalid_army_owner;
        return result;
    }
    if (targetBaseIndex < 0 ||
        targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = ArmyArrivalStatus::invalid_target_base;
        return result;
    }
    const BaseRuntimeRecord* target =
        mapRuntime.baseRuntime().base(targetBaseIndex);
    if (target == nullptr || !target->occupied()) {
        result.status = ArmyArrivalStatus::invalid_target_base;
        return result;
    }

    const std::int32_t targetOwner =
        static_cast<std::int32_t>(target->ownerStateIndex);
    if (!validStateOrNeutral(targetOwner)) {
        result.status = ArmyArrivalStatus::invalid_target_owner;
        return result;
    }
    if (!target->battleAttackerStateIndex.has_value()) {
        result.status = ArmyArrivalStatus::unknown_target_battle_marker;
        return result;
    }
    const std::int32_t existingAttacker =
        *target->battleAttackerStateIndex;
    if (!validStateOrNeutral(existingAttacker)) {
        result.status = ArmyArrivalStatus::invalid_existing_attacker;
        return result;
    }
    if (importantBase != -1 &&
        (importantBase < 0 ||
         importantBase >= static_cast<std::int32_t>(kBaseCount))) {
        result.status = ArmyArrivalStatus::invalid_important_base;
        return result;
    }

    result.armyOwnerStateIndex = armyOwner;
    result.targetBaseIndex = targetBaseIndex;
    result.targetOwnerStateIndex = targetOwner;
    result.existingAttackerStateIndex = existingAttacker;
    result.importantBaseIndex = importantBase;

    const AllianceStatus armyWithTarget = isSameOrAllied(
        mapRuntime.stateDataRuntime(), armyOwner, targetOwner);
    if (armyWithTarget == AllianceStatus::unknown_team) {
        result.status = ArmyArrivalStatus::unknown_team_index;
        return result;
    }

    bool shouldMerge = false;
    bool shouldBattle = false;
    const bool targetHasNoBattle = existingAttacker == -1;

    if (targetHasNoBattle) {
        shouldBattle = armyWithTarget == AllianceStatus::opposed;
        shouldMerge = !shouldBattle;

        // Native AI return-to-important-base branch. GetBasePath is evaluated
        // after the old reservation is cleared; keep the portable operation
        // mutation-free until that missing path result is supplied.
        if (!shouldBattle && importantBase != -1 &&
            importantBase != targetBaseIndex) {
            if (!getBasePathDirection.has_value()) {
                result.status = ArmyArrivalStatus::get_base_path_required;
                return result;
            }
            const std::int32_t direction = *getBasePathDirection;
            result.requestedRelayDirection = direction;
            if (direction < -1 ||
                direction >= static_cast<std::int32_t>(kDirectionReservationCount)) {
                result.status = ArmyArrivalStatus::invalid_path_direction;
                return result;
            }
            if (direction >= 0) {
                const auto reserved = mapRuntime.isDirectionReserved(
                    targetBaseIndex, direction, armyOwner);
                if (!reserved.has_value()) {
                    result.status = ArmyArrivalStatus::unknown_direction_reservation;
                    return result;
                }
                if (!*reserved) {
                    MapRouteRuntime staged = mapRuntime;
                    const auto released = staged.completeRouteSegment(armySlot);
                    if (!released.has_value() ||
                        *released != ArmyRouteOperationStatus::success) {
                        result.status = ArmyArrivalStatus::route_release_failed;
                        return result;
                    }

                    auto relayWords = staged.armyRecordRawWords(armySlot);
                    if (!relayWords.has_value()) {
                        result.status = ArmyArrivalStatus::invalid_army_slot;
                        return result;
                    }
                    // ArmyArrival promotes the reached target to ARMY_DATA
                    // +0x0C before calling SetArmyMove(index,direction,true).
                    (*relayWords)[3] = targetBaseIndex;
                    if (!staged.restoreArmyRecordRawWords(armySlot, *relayWords)) {
                        result.status = ArmyArrivalStatus::progress_commit_failed;
                        return result;
                    }

                    const auto route = staged.issueRouteSegment(armySlot, direction);
                    if (!route.has_value() ||
                        route->status != ArmyRouteOperationStatus::success) {
                        result.status = ArmyArrivalStatus::invalid_path_direction;
                        return result;
                    }

                    const auto chain = staged.findChainDirection(
                        targetBaseIndex, route->nextBaseIndex);
                    if (chain.status != ChainDirectionStatus::found ||
                        !chain.direction.has_value() ||
                        !staged.setArmyChainIndex(
                            armySlot, static_cast<std::int32_t>(*chain.direction))) {
                        result.status = ArmyArrivalStatus::route_chain_unavailable;
                        return result;
                    }

                    const auto speedTimer =
                        staged.stateDataRuntime().processPassEffectCounter(
                            armyOwner, 0u);
                    if (!speedTimer.has_value()) {
                        result.status = ArmyArrivalStatus::route_speed_timer_unavailable;
                        return result;
                    }
                    const auto speed = staged.updateArmySpeed(
                        armySlot, *speedTimer, true);
                    if (!speed) {
                        result.status = ArmyArrivalStatus::route_speed_update_failed;
                        return result;
                    }

                    // SetArmyMove emits EventCheck(2,0,source,0) before
                    // subtracting the army from that source's dispatch pool.
                    if (!staged.baseDispatchPool(targetBaseIndex, armyOwner).has_value()) {
                        result.status = ArmyArrivalStatus::route_dispatch_unavailable;
                        return result;
                    }

                    result.routeReservationReleased = true;
                    result.routeRelayPrepared = true;
                    result.requestedRelayDirection = direction;
                    result.routeStartEventCheck = ArmyArrivalEventCheckRequest{
                        2, 0, targetBaseIndex, 0
                    };
                    result.routeAnimation = ArmyArrivalRouteAnimationRequest{
                        armySlot,
                        targetBaseIndex,
                        route->nextBaseIndex,
                        direction,
                        armyOwner
                    };
                    result.status = ArmyArrivalStatus::route_relay_prepared;
                    mapRuntime = std::move(staged);
                    return result;
                }
                // A direction already reserved by this faction follows the
                // native fallback-to-merge path.
            }
            shouldMerge = true;
        }
    } else {
        // Existing battle: join the base owner side, or the currently
        // attacking side. Otherwise wait by setting +0x1C to +0x20.
        if (armyWithTarget == AllianceStatus::allied) {
            shouldMerge = true;
        } else {
            const AllianceStatus armyWithAttacker = isSameOrAllied(
                mapRuntime.stateDataRuntime(), armyOwner, existingAttacker);
            if (armyWithAttacker == AllianceStatus::unknown_team) {
                result.status = ArmyArrivalStatus::unknown_team_index;
                return result;
            }
            shouldMerge = armyWithAttacker == AllianceStatus::allied;
        }
        shouldBattle = false;
    }

    MapRouteRuntime staged = mapRuntime;
    if (shouldMerge || shouldBattle) {
        const auto released = staged.completeRouteSegment(armySlot);
        if (!released.has_value() ||
            *released != ArmyRouteOperationStatus::success) {
            result.status = ArmyArrivalStatus::route_release_failed;
            return result;
        }
        result.routeReservationReleased = true;

        if (shouldBattle) {
            const auto handoff = staged.handoffArmyToBattle(armySlot);
            if (!handoff.has_value() ||
                *handoff != ArmyBattleHandoffStatus::success) {
                result.status = ArmyArrivalStatus::battle_handoff_failed;
                return result;
            }
        } else {
            const auto merged = staged.mergeArmyIntoTargetBase(armySlot);
            if (!merged.has_value() ||
                *merged != ArmyArrivalMergeStatus::success) {
                result.status = ArmyArrivalStatus::merge_failed;
                return result;
            }
        }

        if (!staged.applyArmyInitPartialReset(armySlot)) {
            result.status = ArmyArrivalStatus::army_init_failed;
            return result;
        }
        result.armyInitialized = true;
        result.status = shouldBattle
            ? ArmyArrivalStatus::battle_started
            : ArmyArrivalStatus::merged_into_target;
        mapRuntime = std::move(staged);
        return result;
    }

    // The target has a different active attacker and this army belongs to
    // neither side. Native ArmyArrival resets progress to the threshold and
    // preserves the route row/reservation; BattleFunc will retry next pass.
    auto waitingWords = armyWords;
    waitingWords[7] = waitingWords[8];
    if (!staged.restoreArmyRecordRawWords(armySlot, waitingWords)) {
        result.status = ArmyArrivalStatus::progress_commit_failed;
        return result;
    }
    result.status = ArmyArrivalStatus::waiting_for_existing_battle;
    mapRuntime = std::move(staged);
    return result;
}

} // namespace hills_and_rivers::game
