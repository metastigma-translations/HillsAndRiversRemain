#pragma once

// Portable implementation of the ARMY_DATA movement portion of
// Scene::Game::BattleFunc(). The native path/camera selector at a segment
// origin and the actual ArmyArrival settlement remain separate operations.

#include "game_turn_countdown.hpp"
#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

inline constexpr std::size_t kNativeHoldEffectCounterSlot = 4;

enum class BattleFuncMovementPassStatus {
    success,
    army_table_unavailable,
    invalid_owner_state,
    invalid_target_base,
    unknown_hold_timer,
    unknown_target_shield,
    invalid_target_owner_state,
    unknown_team_index,
    invalid_chain_index,
    movement_commit_failed
};

enum class BattleFuncArmyMovementStatus {
    inactive,
    advanced,
    held,
    shield_blocked,
    network_client_paused
};

struct BattleFuncArmyMovementResult {
    BattleFuncArmyMovementStatus status{BattleFuncArmyMovementStatus::inactive};
    std::int32_t previousProgress{-1};
    std::int32_t currentProgress{-1};
    bool pathSegmentOriginReached{false};
    bool pathSegmentDestinationReached{false};
    // Native GetArmyPath()/geometry selection is required at the segment
    // origin; this pass reports the boundary but does not invent a direction.
    bool pathGeometrySelectionRequired{false};
    bool arrivalRequested{false};
};

struct BattleFuncEventCheckRequest {
    std::size_t armySlot{0};
    std::int32_t eventType{0};
    std::int32_t selector{0};
    std::int32_t argument3{0};
    std::int32_t argument4{0};
};

struct BattleFuncArmyArrivalRequest {
    std::size_t armySlot{0};
    std::int32_t targetBaseIndex{-1};
};

struct BattleFuncMovementPassResult {
    BattleFuncMovementPassStatus status{
        BattleFuncMovementPassStatus::army_table_unavailable};
    std::array<BattleFuncArmyMovementResult, kNativeArmyDataRecordCount> armies{};
    std::array<BattleFuncEventCheckRequest, 2 * kNativeArmyDataRecordCount>
        eventChecks{};
    std::array<BattleFuncArmyArrivalRequest, kNativeArmyDataRecordCount>
        arrivals{};
    std::size_t activeArmyCount{0};
    std::size_t advancedArmyCount{0};
    std::size_t heldArmyCount{0};
    std::size_t networkPausedArmyCount{0};
    std::size_t eventCheckCount{0};
    std::size_t arrivalCount{0};
    bool networkArrivalPacketRequested{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BattleFuncMovementPassStatus::success;
    }
};

namespace battle_func_movement_detail {

[[nodiscard]] inline std::int32_t addNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept
{
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t subtractNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept
{
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) - static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

struct PendingArmyUpdate {
    bool active{false};
    bool networkClientPaused{false};
    bool held{false};
    bool shieldBlocked{false};
    bool arrivalRequested{false};
    bool pathSegmentOriginReached{false};
    bool pathSegmentDestinationReached{false};
    bool pathGeometrySelectionRequired{false};
    std::int32_t previousProgress{-1};
    std::int32_t nextProgress{-1};
    std::int32_t holdTimer{0};
    std::int32_t progressLimit{0};
    std::int32_t segmentSpan{1};
    std::int32_t preEntryBoundary{0};
    std::int32_t nextVisualState{-1};
    std::int32_t targetBaseIndex{-1};
};

} // namespace battle_func_movement_detail

// Execute one native BattleFunc() army-movement pass. This advances progress
// by one native unit, not one second or one logical turn. Side effects which
// belong to Script::EventCheck and ArmyArrival are returned in native order
// for the Game/process owner to dispatch.
[[nodiscard]] inline BattleFuncMovementPassResult
runBattleFuncMovementPass(
    MapRouteRuntime& mapRuntime,
    std::int32_t gameModeSelectorA7E4,
    bool networkIsServer)
{
    using namespace battle_func_movement_detail;

    BattleFuncMovementPassResult result{};
    NativeArmyDataSnapshot armySnapshot{};
    if (!mapRuntime.copyNativeArmyDataSnapshot(armySnapshot)) {
        result.status = BattleFuncMovementPassStatus::army_table_unavailable;
        return result;
    }

    const bool networkMode =
        gameModeSelectorA7E4 == kGameNetworkModeSelector;
    const bool networkClient = networkMode && !networkIsServer;
    std::array<PendingArmyUpdate, kNativeArmyDataRecordCount> pending{};

    // Preflight every active row before changing any progress. The original
    // indexes STATE_DATA by the row owner and BASE_DATA by +0x14 directly;
    // the portable runtime rejects incomplete/out-of-range inputs instead.
    for (std::size_t armySlot = 0;
         armySlot < kNativeArmyDataRecordCount;
         ++armySlot) {
        const auto& raw = armySnapshot[armySlot];
        const std::int32_t ownerState = raw[0];
        const std::int32_t progress = raw[7];
        if (ownerState == -1 || progress < 0) continue;

        PendingArmyUpdate& update = pending[armySlot];
        update.active = true;
        update.previousProgress = progress;
        update.nextProgress = progress;
        update.progressLimit = raw[8];
        update.segmentSpan = raw[9];
        update.preEntryBoundary =
            subtractNativeInt32(update.progressLimit, update.segmentSpan);
        update.targetBaseIndex = raw[5];
        ++result.activeArmyCount;

        if (ownerState < 0 ||
            ownerState >= static_cast<std::int32_t>(kStateCount)) {
            result.status = BattleFuncMovementPassStatus::invalid_owner_state;
            return result;
        }
        const auto holdTimer = mapRuntime.stateDataRuntime().processPassEffectCounter(
            ownerState, kNativeHoldEffectCounterSlot);
        if (!holdTimer.has_value()) {
            result.status = BattleFuncMovementPassStatus::unknown_hold_timer;
            return result;
        }
        update.holdTimer = *holdTimer;
        update.held = *holdTimer != 0;
        update.networkClientPaused = networkClient;

        // The native early branch for any nonzero Hold timer and Network clients skips the
        // shield/ownership gate but still reaches the common boundary/event
        // and arrival checks below.
        if (!update.held && !networkClient) {
            const BaseRuntimeRecord* target =
                update.targetBaseIndex >= 0 &&
                update.targetBaseIndex < static_cast<std::int32_t>(kBaseCount)
                    ? mapRuntime.baseRuntime().base(update.targetBaseIndex)
                    : nullptr;
            if (target == nullptr) {
                result.status = BattleFuncMovementPassStatus::invalid_target_base;
                return result;
            }
            if (!target->shieldDuration30.has_value()) {
                result.status = BattleFuncMovementPassStatus::unknown_target_shield;
                return result;
            }

            bool hostile = false;
            if (*target->shieldDuration30 > 0) {
                const std::int32_t targetOwner = target->ownerStateIndex;
                if (targetOwner < -1 ||
                    targetOwner >= static_cast<std::int32_t>(kStateCount)) {
                    result.status =
                        BattleFuncMovementPassStatus::invalid_target_owner_state;
                    return result;
                }
                if (targetOwner != ownerState) {
                    if (targetOwner == -1) {
                        hostile = true;
                    } else {
                        const auto attackingTeam =
                            mapRuntime.stateDataRuntime().teamIndex(ownerState);
                        const auto defendingTeam =
                            mapRuntime.stateDataRuntime().teamIndex(targetOwner);
                        if (!attackingTeam.has_value() || !defendingTeam.has_value()) {
                            result.status =
                                BattleFuncMovementPassStatus::unknown_team_index;
                            return result;
                        }
                        hostile = *attackingTeam != *defendingTeam;
                    }
                }
            }

            const std::int32_t incremented = addNativeInt32(progress, 1);
            if (hostile && progress < update.preEntryBoundary) {
                // Native BattleFunc waits one progress unit before the target
                // entry while the hostile target's Shield duration is positive.
                const std::int32_t lastPreEntry =
                    subtractNativeInt32(update.preEntryBoundary, 1);
                update.nextProgress = incremented < lastPreEntry
                    ? incremented : lastPreEntry;
                update.shieldBlocked = update.nextProgress == progress;
            } else {
                update.nextProgress = incremented;
            }
        }

        update.pathSegmentOriginReached =
            update.nextProgress == update.segmentSpan;
        update.pathSegmentDestinationReached =
            update.nextProgress == update.preEntryBoundary;
        update.pathGeometrySelectionRequired = update.pathSegmentOriginReached;
        if (update.pathSegmentDestinationReached &&
            !update.pathSegmentOriginReached) {
            const std::int32_t visualState = raw[6] ^ 1;
            if (visualState < 0 || visualState > 3) {
                result.status = BattleFuncMovementPassStatus::invalid_chain_index;
                return result;
            }
            update.nextVisualState = visualState;
        }
        update.arrivalRequested =
            update.nextProgress > update.progressLimit && !networkClient;
        if (update.arrivalRequested &&
            (update.targetBaseIndex < 0 ||
             update.targetBaseIndex >= static_cast<std::int32_t>(kBaseCount))) {
            result.status = BattleFuncMovementPassStatus::invalid_target_base;
            return result;
        }
    }

    // Commit the progress/visual writes after every active row has passed its
    // input checks. A failed commit restores the original thirty-row image.
    for (std::size_t armySlot = 0;
         armySlot < kNativeArmyDataRecordCount;
         ++armySlot) {
        PendingArmyUpdate& update = pending[armySlot];
        if (!update.active) continue;

        if (update.networkClientPaused) {
            ++result.networkPausedArmyCount;
        } else if (update.held) {
            // Native BattleFunc branches around the +0x1C store entirely for
            // any nonzero Hold timer; do not model this as a same-value write.
            ++result.heldArmyCount;
        } else {
            const auto committed = mapRuntime.applyArmyProgressCandidate(
                armySlot, update.nextProgress, 0);
            if (!committed.has_value() ||
                committed->status != ArmyProgressUpdateStatus::updated) {
                (void)mapRuntime.restoreNativeArmyDataSnapshot(armySnapshot);
                result.status =
                    BattleFuncMovementPassStatus::movement_commit_failed;
                return result;
            }
            if (committed->changed()) ++result.advancedArmyCount;
        }

        if (update.nextVisualState >= 0 &&
            !mapRuntime.setArmyMovementVisualState(
                armySlot, update.nextVisualState)) {
            (void)mapRuntime.restoreNativeArmyDataSnapshot(armySnapshot);
            result.status = BattleFuncMovementPassStatus::movement_commit_failed;
            return result;
        }

        // The native common tail calls EventCheck(3,0,armyIndex,0) once for
        // each active row after the progress/Hold/Network gate.
        result.eventChecks[result.eventCheckCount++] = {
            armySlot, 3, 0, static_cast<std::int32_t>(armySlot), 0
        };

        if (update.nextProgress > update.progressLimit && !networkClient) {
            update.arrivalRequested = true;
            result.eventChecks[result.eventCheckCount++] = {
                armySlot, 2, 2, update.targetBaseIndex, 0
            };
            result.arrivals[result.arrivalCount++] = {
                armySlot, update.targetBaseIndex
            };
        }

        result.armies[armySlot] = {
            update.networkClientPaused
                ? BattleFuncArmyMovementStatus::network_client_paused
                : (update.held
                    ? BattleFuncArmyMovementStatus::held
                    : (update.shieldBlocked
                        ? BattleFuncArmyMovementStatus::shield_blocked
                        : BattleFuncArmyMovementStatus::advanced)),
            update.previousProgress,
            update.nextProgress,
            update.pathSegmentOriginReached,
            update.pathSegmentDestinationReached,
            update.pathGeometrySelectionRequired,
            update.arrivalRequested
        };
    }

    result.networkArrivalPacketRequested =
        networkMode && networkIsServer && result.arrivalCount != 0;
    result.status = BattleFuncMovementPassStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
