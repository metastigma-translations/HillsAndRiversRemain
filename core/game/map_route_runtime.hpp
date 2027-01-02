#pragma once

#include "army_route_reservations.hpp"
#include "base_data_native_snapshot.hpp"
#include "add_soldier_runtime.hpp"
#include "army_movement_speed.hpp"
#include "army_path_geometry.hpp"
#include "base_dispatch_runtime.hpp"
#include "bomb_item_runtime.hpp"
#include "sally_mode_runtime_state.hpp"
#include "base_runtime_state.hpp"
#include "sorted_base_data.hpp"
#include "state_base_type_counters.hpp"
#include "state_data_runtime.hpp"
#include "state_data_native_snapshot.hpp"
#include "turn_end_reinforcement.hpp"
#include "turn_end_reinforcement_runtime.hpp"
#include "turn_end_special_bases.hpp"
#include "game_turn_effect_timers.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

enum class NativeBasePathStatus {
    found,
    no_path,
    invalid_start_base,
    invalid_target_base,
    invalid_owner_state,
    unknown_team_index,
    unknown_state_counter
};

struct NativeBasePathResult {
    NativeBasePathStatus status{NativeBasePathStatus::no_path};
    std::int32_t direction{-1};
    std::int32_t pathLength{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeBasePathStatus::found;
    }
};

enum class ArmyArrivalMergeStatus {
    success,
    invalid_target_base,
    invalid_owner_state
};

enum class NativeBaseDataSnapshotStatus {
    success,
    invalid_neighbor_index,
    invalid_passability_rule,
    invalid_item_drop_code,
    invalid_item_drop_threshold,
    sorted_base_refresh_failed
};

enum class NativeStateDataSnapshotStatus {
    success,
    state_data_projection_failed
};

enum class BaseOwnershipTransitionStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    invalid_base_type,
    invalid_new_owner_state,
    invalid_previous_owner_state
};

enum class SetBaseUserNotificationStatus {
    success,
    invalid_base_index,
    unoccupied_base,
    invalid_base_type,
    invalid_new_owner_state,
    invalid_previous_owner_state
};

struct EventCheckCallRequest {
    std::int32_t eventType{4};
    std::int32_t eventCode{5};
    std::int32_t newOwnerStateIndex{-1};
    std::int32_t argument3{0};
};

struct PopupSetInCallRequest {
    std::int32_t baseIndex{-1};
    std::int32_t baseTypeIndex{-1};
    std::int32_t newOwnerStateIndex{-1};
};

struct SetBaseUserNotificationRequests {
    SetBaseUserNotificationStatus status{
        SetBaseUserNotificationStatus::invalid_base_index};
    bool ownershipChanged{false};
    std::optional<EventCheckCallRequest> eventCheck{};
    std::optional<PopupSetInCallRequest> popupSetIn{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetBaseUserNotificationStatus::success;
    }
};

enum class PreviousOwnerFieldHqCleanupStatus {
    success,
    no_previous_owner,
    not_targeted_base,
    invalid_previous_owner_state,
    invalid_base_index
};

struct PreviousOwnerFieldHqClearCallRequest {
    std::int32_t previousOwnerStateIndex{-1};
    std::int32_t changedBaseIndex{-1};
    std::int32_t targetValue{-1};
    std::int32_t durationSlot8Value{0};
};

struct PreviousOwnerFieldHqCleanupRequestResult {
    PreviousOwnerFieldHqCleanupStatus status{
        PreviousOwnerFieldHqCleanupStatus::invalid_base_index};
    std::optional<PreviousOwnerFieldHqClearCallRequest> request{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return request.has_value();
    }
};

enum class SetBaseUserCannonCleanupStatus {
    success,
    invalid_changed_base,
    unoccupied_changed_base,
    invalid_new_owner_state,
    invalid_cannon_owner_state,
    invalid_target_base,
    invalid_target_owner_state,
    invalid_team_index
};

struct SetBaseUserCannonCleanupResult {
    SetBaseUserCannonCleanupStatus status{
        SetBaseUserCannonCleanupStatus::invalid_changed_base};
    std::size_t existingCannonTargetsCleared{0};
    bool changedCannonTargetCleared{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetBaseUserCannonCleanupStatus::success;
    }
};

enum class SetBaseUserBgmRequestStatus {
    request_bgm,
    skipped_same_owner,
    skipped_mode_flag_two,
    invalid_previous_owner_state,
    invalid_new_owner_state,
    invalid_active_state,
    invalid_state_counter
};

struct SetBaseUserBgmRequestResult {
    SetBaseUserBgmRequestStatus status{
        SetBaseUserBgmRequestStatus::invalid_active_state};
    std::optional<std::int32_t> bgmIndex{};
    std::int32_t totalOccupiedBaseCount{0};
    std::int32_t activeStateBaseCount{0};
    std::int32_t enteredNonUnionBaseCount{0};
    std::int32_t twoThirdsTotalBoundary{0};
    std::int32_t halfTotalBoundary{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return bgmIndex.has_value();
    }
};

enum class PreviousOwnerHeadBaseRequestStatus {
    request_set_new_head,
    no_previous_owner,
    head_base_not_changed_base,
    invalid_previous_owner_state,
    invalid_changed_base,
    unoccupied_changed_base
};

enum class ArmySpeedRefreshCollectionStatus {
    success,
    not_raw_type_two,
    invalid_changed_base,
    unoccupied_changed_base,
    invalid_base_type,
    invalid_new_owner_state,
    invalid_previous_owner_state
};

struct SetNewHeadEventCheckCallRequest {
    std::int32_t eventType{2};
    std::int32_t eventCode{5};
    std::int32_t headBaseIndex{-1};
    std::int32_t previousOwnerStateIndex{-1};
};

struct SetNewHeadFieldHqClearCallRequest {
    std::int32_t previousOwnerStateIndex{-1};
    std::int32_t fieldHqBaseIndex{-1};
    std::int32_t targetValue{-1};
    std::int32_t durationSlot8Value{0};
};

struct SetNewHeadCandidateScore {
    std::int32_t baseIndex{-1};
    std::int32_t score{0};
    std::optional<std::int32_t> chainDirection{};
};

struct PreviousOwnerSetNewHeadSelectionResult {
    PreviousOwnerHeadBaseRequestStatus status{
        PreviousOwnerHeadBaseRequestStatus::invalid_changed_base};
    std::size_t candidateCount{0};
    std::array<SetNewHeadCandidateScore,kBaseCount> candidates{};
    std::int32_t bestScore{0};
    std::optional<std::int32_t> selectedBaseIndex{};
    // nullopt means native code left STATE_DATA +0x04 untouched; -1 is an
    // explicit write made only by the empty-candidate branch.
    std::optional<std::int32_t> stateDataMainHeadBaseWrite{};
    std::optional<SetNewHeadFieldHqClearCallRequest> fieldHqClear{};
    std::optional<SetNewHeadEventCheckCallRequest> eventCheck{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == PreviousOwnerHeadBaseRequestStatus::request_set_new_head;
    }
};

struct ArmySpeedRefreshRequest {
    std::size_t armySlot{0};
    // false maps to SetArmySpeed(armySlot,false), recalculating thresholds
    // without starting a new route or resetting ARMY_DATA +0x1C.
    bool resetRoute{false};
};

struct ArmySpeedRefreshRequestResult {
    ArmySpeedRefreshCollectionStatus status{
        ArmySpeedRefreshCollectionStatus::invalid_changed_base};
    std::array<ArmySpeedRefreshRequest,kNativeArmyDataRecordCount> requests{};
    std::size_t requestCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ArmySpeedRefreshCollectionStatus::success;
    }
};

enum class ArmySpeedRefreshApplyStatus {
    success,
    candidate_collection_failed,
    army_speed_update_failed
};

struct ArmySpeedRefreshApplyResult {
    ArmySpeedRefreshApplyStatus status{
        ArmySpeedRefreshApplyStatus::candidate_collection_failed};
    ArmySpeedRefreshCollectionStatus collectionStatus{
        ArmySpeedRefreshCollectionStatus::invalid_changed_base};
    std::array<ArmySpeedCalculationResult,kNativeArmyDataRecordCount> updates{};
    std::size_t requestCount{0};
    std::size_t appliedCount{0};
    std::optional<std::size_t> failedArmySlot{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ArmySpeedRefreshApplyStatus::success;
    }
};

enum class SpeedUpExpiryArmyRefreshStatus {
    success,
    invalid_state_index,
    incomplete_native_army_snapshot,
    army_speed_update_failed
};

struct SpeedUpExpiryArmyRefreshResult {
    SpeedUpExpiryArmyRefreshStatus status{
        SpeedUpExpiryArmyRefreshStatus::invalid_state_index};
    std::array<ArmySpeedCalculationResult,kNativeArmyDataRecordCount> updates{};
    std::size_t candidateCount{0};
    std::size_t appliedCount{0};
    std::optional<std::size_t> failedArmySlot{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SpeedUpExpiryArmyRefreshStatus::success;
    }
};

enum class ArmyBattleHandoffStatus {
    success,
    same_owner_no_battle,
    invalid_target_base,
    invalid_owner_state
};

enum class SallyBaseBattleHandoffStatus {
    success,
    same_owner_no_battle,
    no_previous_owner,
    not_sally_selected_base,
    sally_mode_flag_unknown,
    sally_mode_inactive,
    invalid_target_base,
    invalid_previous_owner_state,
    invalid_base_owner_state,
    invalid_active_state,
    provisional_army_unknown,
    sally_selected_base_unknown,
    invalid_provisional_army,
    invalid_army_owner_state,
    sally_mode_clear_failed
};

struct BaseOwnershipTransitionResult {
    BaseOwnershipTransitionStatus status{
        BaseOwnershipTransitionStatus::invalid_base_index};
    std::optional<SallyBaseBattleHandoffStatus> sallyHandoffStatus{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BaseOwnershipTransitionStatus::success;
    }
};

// Phase 1 token captures the base identity and pre-transition owner/type.
// Phase 2 rejects it if the underlying BASE_DATA row changed in between.
struct PreparedSetBaseUserTransition {
    SetBaseUserNotificationStatus status{
        SetBaseUserNotificationStatus::invalid_base_index};
    std::int32_t baseIndex{-1};
    std::int32_t baseTypeIndex{-1};
    std::int32_t previousOwnerStateIndex{-1};
    std::int32_t newOwnerStateIndex{-1};
    SetBaseUserNotificationRequests notifications{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetBaseUserNotificationStatus::success;
    }
};

enum class SetBaseUserTransitionApplyStatus {
    success,
    invalid_preparation,
    notifications_not_dispatched,
    stale_preparation,
    invalid_active_state,
    unknown_state_team_index,
    unknown_previous_owner_head_base,
    unknown_previous_owner_field_hq,
    invalid_state_counter,
    cannon_cleanup_failed,
    ownership_transition_failed,
    army_refresh_collection_failed,
    bgm_request_failed
};

// Phase-two output: after the core ownership/Sally writes, the caller executes
// SetNewHead, then the Field HQ writes, then ArmySpeed, then BGM, then sorted data.
struct SetBaseUserTransitionApplyResult {
    SetBaseUserTransitionApplyStatus status{
        SetBaseUserTransitionApplyStatus::invalid_preparation};
    std::uint64_t transitionGeneration{0};
    std::int32_t changedBaseIndex{-1};
    std::int32_t changedBaseTypeIndex{-1};
    std::int32_t previousOwnerStateIndex{-1};
    std::int32_t newOwnerStateIndex{-1};
    std::int32_t previousOwnerHeadBaseIndex{-1};
    std::int32_t previousOwnerFieldHqTargetBaseIndex{-1};
    std::int32_t activeStateIndex{-1};
    std::int32_t gameBgmModeFlagA7E4{0};
    std::uint32_t enteredStateMaskA7EC{0};
    std::array<std::int32_t,kStateCount> teamIndexByState{};
    SetBaseUserCannonCleanupResult cannonCleanup{};
    BaseOwnershipTransitionResult ownership{};
    PreviousOwnerSetNewHeadSelectionResult setNewHeadSelection{};
    PreviousOwnerFieldHqCleanupRequestResult fieldHq{};
    ArmySpeedRefreshRequestResult armySpeedRequests{};
    std::array<std::int32_t,kStateCount> speedBonusTimer0ByState{};
    SetBaseUserBgmRequestResult pendingBgmRequest{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetBaseUserTransitionApplyStatus::success;
    }
};

enum class SetBaseUserPostHeadContinuationStatus {
    success,
    invalid_phase_two_result,
    set_new_head_state_not_applied,
    set_new_head_event_check_not_dispatched,
    stale_phase_two_continuation,
    field_hq_apply_failed,
    army_speed_update_failed,
    bgm_request_failed
};

enum class SetNewHeadStateWritesApplyStatus {
    success,
    invalid_phase_two,
    stale_phase_two,
    state_data_write_failed
};

struct SetNewHeadStateWritesApplyResult {
    SetNewHeadStateWritesApplyStatus status{
        SetNewHeadStateWritesApplyStatus::invalid_phase_two};
    StateDataRuntimeStatus stateDataStatus{StateDataRuntimeStatus::not_applicable};
    bool mainHeadWritten{false};
    bool fieldHqCleared{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetNewHeadStateWritesApplyStatus::success;
    }
};

struct SetBaseUserPostHeadContinuationResult {
    SetBaseUserPostHeadContinuationStatus status{
        SetBaseUserPostHeadContinuationStatus::invalid_phase_two_result};
    StateDataRuntimeStatus fieldHqStatus{
        StateDataRuntimeStatus::not_applicable};
    ArmySpeedRefreshApplyResult armySpeed{};
    SetBaseUserBgmRequestResult bgm{};
    bool sortedBaseRefreshPending{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == SetBaseUserPostHeadContinuationStatus::success;
    }
};

enum class ArmyPendingSendCancelStatus {
    success,
    invalid_source_base,
    invalid_state_index,
    invalid_army_slot,
    sally_mode_flag_unknown,
    sally_mode_inactive,
    sally_mode_clear_failed
};

enum class TouchGaugeSelectionStatus {
    success,
    invalid_base_index,
    invalid_state_index,
    invalid_army_slot,
    invalid_dispatch_pool
};

struct TouchGaugeSelectionResult {
    TouchGaugeSelectionStatus status{TouchGaugeSelectionStatus::invalid_base_index};
    std::int32_t selectedAmount{0};
    std::int32_t remainingGarrison{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TouchGaugeSelectionStatus::success;
    }
};

enum class IsTroopsStatus {
    allowed,
    invalid_source_base,
    invalid_state_index,
    invalid_active_state,
    invalid_direction,
    unknown_hold_timer,
    hold_active,
    unknown_source_garrison,
    insufficient_source_garrison,
    unknown_passability_counter,
    no_passable_unreserved_direction
};

struct IsTroopsResult {
    IsTroopsStatus status{IsTroopsStatus::no_passable_unreserved_direction};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t stateIndex{-1};
    std::int32_t allowedDirection{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == IsTroopsStatus::allowed;
    }
};

enum class TroopRouteAuthorization {
    rejected,
    accepted
};

enum class TroopSendCommitStatus {
    success,
    route_not_authorized,
    no_pending_selection,
    invalid_army_slot,
    invalid_source_base,
    invalid_owner_state,
    route_setup_failed,
    dispatch_commit_failed,
    sally_mode_flag_unknown,
    sally_mode_inactive,
    sally_mode_clear_failed
};

struct TroopSendCommitResult {
    TroopSendCommitStatus status{TroopSendCommitStatus::invalid_army_slot};
    ArmyRouteOperationStatus routeStatus{ArmyRouteOperationStatus::invalid_source_base};
    std::int32_t nextBaseIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TroopSendCommitStatus::success;
    }
};

// Small owning integration boundary for map links, army route projections,
// and per-base outgoing-direction reservations. This is not a full Game model.
using NativeArmyDataSnapshot = std::array<
    ArmyRouteState::RawWords, kNativeArmyDataRecordCount>;

// Full in-memory native BASE_DATA image: 100 records × 0xB4 bytes.
using CompleteNativeBaseDataSnapshot = NativeBaseDataSnapshot;

// Coherent raw image of the three native map-owned tables. This intentionally
// excludes Game globals, Script state and animation/presentation objects.
struct NativeMapWorldSnapshot {
    CompleteNativeBaseDataSnapshot baseData{};
    NativeStateDataSnapshot stateData{};
    NativeArmyDataSnapshot armyData{};
};

enum class NativeMapWorldSnapshotStatus {
    success,
    army_table_size_mismatch,
    state_data_restore_failed,
    base_data_restore_failed,
    army_data_restore_failed,
    state_data_snapshot_unavailable,
    base_data_snapshot_unavailable,
    army_data_snapshot_unavailable
};

struct NativeMapWorldSnapshotResult {
    NativeMapWorldSnapshotStatus status{NativeMapWorldSnapshotStatus::state_data_restore_failed};
    NativeStateDataSnapshotStatus stateDataStatus{NativeStateDataSnapshotStatus::success};
    NativeBaseDataSnapshotStatus baseDataStatus{NativeBaseDataSnapshotStatus::success};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeMapWorldSnapshotStatus::success;
    }
};


enum class ExpressionAction3Status {
    success,
    invalid_state_index,
    invalid_team_index,
    state_team_index_unavailable,
    stale_state_team_index,
    native_map_world_snapshot_unavailable,
    sally_state_unavailable,
    invalid_sally_active_state,
    invalid_base_owner_state,
    unknown_battle_attacker,
    unknown_base_soldier_slot,
    unknown_dispatch_pool,
    entered_state_mask_unavailable,
    provisional_sally_army_unavailable,
    army_record_unavailable,
    army_record_write_failed,
    base_record_write_failed,
    unreserved_route_setup_failed,
    army_speed_timer_unavailable,
    army_speed_calculation_failed,
    battle_handoff_failed
};

struct BetrayRouteAnimationRequest {
    std::size_t armySlot{0};
    std::int32_t sourceBaseIndex{-1};
    std::int32_t targetBaseIndex{-1};
    std::int32_t direction{-1};
};

struct BetrayBattleHandoffRequest {
    std::size_t armySlot{0};
    std::int32_t baseIndex{-1};
    std::int32_t attackerStateIndex{-1};
    std::int32_t soldierCount{0};

    [[nodiscard]] bool operator==(
        const BetrayBattleHandoffRequest& other) const noexcept {
        return armySlot == other.armySlot &&
            baseIndex == other.baseIndex &&
            attackerStateIndex == other.attackerStateIndex &&
            soldierCount == other.soldierCount;
    }
};

struct BetrayFuncResult {
    ExpressionAction3Status status{ExpressionAction3Status::invalid_state_index};
    std::int32_t stateIndex{-1};
    std::int32_t oldTeamIndex{-1};
    std::int32_t newTeamIndex{-1};
    bool betrayFuncInvoked{false};
    bool sallyArmyTransferred{false};
    std::vector<std::size_t> allocatedArmySlots{};
    std::vector<std::size_t> armyInitIndices{};
    std::vector<std::size_t> unroutedArmySlots{};
    std::vector<BetrayRouteAnimationRequest> routeAnimationRequests{};
    std::vector<BetrayBattleHandoffRequest> battleHandoffRequests{};
    // These are host-side requests: the raw marker is cleared by this runtime,
    // but AttackAnimationList::erase_key remains a presentation-owner effect.
    std::vector<std::int32_t> attackAnimationEraseRequests{};
    // ArmyInit clears Game +0xA800 only when it names this row. Keep that
    // canonical Game scalar outside MapRouteRuntime and return its staged value.
    std::optional<std::int32_t> matchArmyIndexA800After{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ExpressionAction3Status::success;
    }
};


class MapRouteRuntime {
private:
    struct PreparedBaseOwnershipTransition {
        std::int32_t baseIndex{-1};
        std::int32_t baseTypeIndex{-1};
        std::int32_t previousOwnerStateIndex{-1};
        std::int32_t newOwnerStateIndex{-1};
        std::optional<std::int32_t> previousOwnerCountAfterDecrement{};
    };

public:
    explicit MapRouteRuntime(MapState map, std::size_t armySlotCount)
        : map_(std::move(map)), stateDataRuntime_(map_), baseRuntime_(map_),
          stateBaseTypeCounters_(map_), armyRoutes_(armySlotCount) {
        // initBase/load-map construction calls updateSortedBaseData().
        (void)sortedBaseData_.update(baseRuntime_);
    }

    [[nodiscard]] const MapState& map() const noexcept {
        return map_;
    }

    [[nodiscard]] const BaseRuntimeState& baseRuntime() const noexcept {
        return baseRuntime_;
    }

    [[nodiscard]] StateDataRuntime& stateDataRuntime() noexcept {
        return stateDataRuntime_;
    }

    [[nodiscard]] const StateDataRuntime& stateDataRuntime() const noexcept {
        return stateDataRuntime_;
    }

    // Native Game::GetBaseNum(state): signed sum of the eight STATE_DATA
    // base-type counters for that state. MapData initialization seeds these
    // counters from the complete 100-row MapState; restored STATE_DATA rows
    // replace them with their exact raw +0x64..+0x83 values.
    [[nodiscard]] std::optional<std::int32_t> baseCountForState(
        std::int32_t stateIndex) const noexcept {
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return std::nullopt;
        }
        std::int32_t count = 0;
        for (std::size_t typeIndex = 0;
             typeIndex < kStateBaseTypeCounterCount;
             ++typeIndex) {
            const auto value = stateBaseTypeCounters_.value(
                stateIndex, static_cast<std::int32_t>(typeIndex));
            if (!value.has_value()) return std::nullopt;
            count = detail::addNativeInt32(count, *value);
        }
        return count;
    }

    // Native Game::getNeutralBaseCount() = occupied BASE_DATA rows minus the
    // four STATE_DATA GetBaseNum totals. Do not clamp negative/raw values.
    [[nodiscard]] std::optional<std::int32_t> neutralBaseCount() const noexcept {
        std::int32_t totalOccupied = 0;
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* record =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (record == nullptr) return std::nullopt;
            if (record->occupied()) ++totalOccupied;
        }

        std::int32_t playerOwnedTotal = 0;
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            const auto stateCount =
                baseCountForState(static_cast<std::int32_t>(stateIndex));
            if (!stateCount.has_value()) return std::nullopt;
            playerOwnedTotal = detail::addNativeInt32(
                playerOwnedTotal, *stateCount);
        }
        return detail::subtractNativeInt32(
            totalOccupied, playerOwnedTotal);
    }

        // Exact read-only projection of Game::GetSoldier(state), which the
    // native Game::getSoldierCount(int) method tail-calls in both ARM slices.
    // State -1 maps to BASE_DATA slot 4 and returns before any ARMY_DATA scan.
    // States 0..3 additionally sum +0x08 from every matching-owner row in the
    // complete 30-entry ARMY_DATA table. Missing required rows stay unknown.
    [[nodiscard]] std::optional<std::int32_t> nativeGetSoldierCount(
        std::int32_t stateIndex) const noexcept {
        if (stateIndex < -1 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            // Native GetSoldier rejects values outside [-1,3] and returns zero.
            return std::int32_t{0};
        }

        const std::int32_t soldierSlot = stateIndex == -1 ? 4 : stateIndex;
        std::int32_t total = 0;
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* record =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (record == nullptr) return std::nullopt;
            if (!record->occupied()) continue;
            total = add_soldier_detail::addNativeInt32(
                total, record->soldierCounts[static_cast<std::size_t>(soldierSlot)]);
        }

        // GetSoldier(-1) returns immediately after the occupied BASE_DATA scan.
        if (stateIndex == -1) return total;

        std::array<AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount>
            armySnapshot{};
        if (!copyAddSoldierArmySnapshot(armySnapshot)) {
            return std::nullopt;
        }
        for (const AddSoldierArmyRecordSnapshot& army : armySnapshot) {
            if (army.ownerStateIndex == stateIndex) {
                total = add_soldier_detail::addNativeInt32(
                    total, army.soldierCount);
            }
        }
        return total;
    }

// Explicit native refresh point: SetBaseUser tail, TurnEndFunc, initBase
    // and suspendLoad all call updateSortedBaseData. Owner writes do not
    // silently reorder the cached list before those callsites are reached.
    [[nodiscard]] SortedBaseDataUpdateStatus updateSortedBaseData() noexcept {
        return sortedBaseData_.update(baseRuntime_);
    }

    [[nodiscard]] const SortedBaseData::IndexArray&
    sortedBaseIndices() const noexcept {
        return sortedBaseData_.indices();
    }

    [[nodiscard]] bool sortedBaseDataInitialized() const noexcept {
        return sortedBaseData_.initialized();
    }

    [[nodiscard]] std::optional<std::int32_t> baseSoldierSlot(
        std::int32_t baseIndex, std::int32_t slot) const noexcept {
        return baseRuntime_.soldierSlot(baseIndex, slot);
    }

    [[nodiscard]] bool setBaseSoldierSlot(
        std::int32_t baseIndex,
        std::int32_t slot,
        std::int32_t value) noexcept {
        return baseRuntime_.setSoldierSlot(baseIndex, slot, value);
    }

    // Applies the result of AddSoldier after the caller has computed the
    // native cap/Sally-Base-adjusted final soldier count. Owner -1 is the
    // native no-op for the neutral soldier slot.
    // Core touchGauge partition. The caller supplies the requested integer
    // quantity and active state; UI/CGPoint hit testing is outside this layer.
    // The active owner's own base retains at least one soldier when its pool
    // is nonzero. Dispatch pool itself is unchanged by the selection.
    [[nodiscard]] TouchGaugeSelectionResult applyTouchGaugeSelection(
        std::int32_t selectedBaseIndex,
        std::int32_t activeStateIndex,
        std::size_t armySlot,
        std::int32_t requestedAmount) noexcept
    {
        if (selectedBaseIndex < 0 ||
            selectedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {TouchGaugeSelectionStatus::invalid_base_index, 0, 0};
        }
        if (activeStateIndex < 0 ||
            activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {TouchGaugeSelectionStatus::invalid_state_index, 0, 0};
        }
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return {TouchGaugeSelectionStatus::invalid_army_slot, 0, 0};
        }

        const BaseRuntimeRecord* selectedBase = baseRuntime_.base(selectedBaseIndex);
        const auto dispatchPool = baseDispatchRuntime_.dispatchPool(
            selectedBaseIndex, activeStateIndex);
        if (selectedBase == nullptr || !dispatchPool.has_value()) {
            return {TouchGaugeSelectionStatus::invalid_base_index, 0, 0};
        }
        if (*dispatchPool < 0) {
            return {TouchGaugeSelectionStatus::invalid_dispatch_pool, 0, 0};
        }

        std::int32_t maximumSelection = *dispatchPool;
        if (selectedBase->ownerStateIndex == activeStateIndex &&
            maximumSelection > 0) {
            --maximumSelection;
        }

        std::int32_t selectedAmount = requestedAmount < 0
            ? 0 : requestedAmount;
        if (selectedAmount > maximumSelection) {
            selectedAmount = maximumSelection;
        }
        const std::int32_t remainingGarrison =
            *dispatchPool - selectedAmount;

        const bool garrisonWritten = baseRuntime_.setSoldierSlot(
            selectedBaseIndex, activeStateIndex, remainingGarrison);
        const bool pendingWritten = baseDispatchRuntime_.setPendingSendAmount(
            selectedBaseIndex, activeStateIndex, selectedAmount);
        if (!garrisonWritten || !pendingWritten) {
            return {TouchGaugeSelectionStatus::invalid_base_index, 0, 0};
        }
        armyRoutes_[armySlot]->soldierCount = selectedAmount;
        return {TouchGaugeSelectionStatus::success,
                selectedAmount, remainingGarrison};
    }

    [[nodiscard]] BaseSoldierUpdateStatus applyAddSoldierFinalCount(
        std::int32_t baseIndex,
        std::int32_t stateIndex,
        std::int32_t finalSoldierCount) noexcept
    {
        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return BaseSoldierUpdateStatus::invalid_base_index;
        }
        if (stateIndex == -1) {
            return BaseSoldierUpdateStatus::ignored_neutral_slot;
        }
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return BaseSoldierUpdateStatus::invalid_state_index;
        }

        const auto oldSoldierCount = baseRuntime_.soldierSlot(
            baseIndex, stateIndex);
        const auto oldDispatchPool = baseDispatchRuntime_.dispatchPool(
            baseIndex, stateIndex);
        if (!oldSoldierCount.has_value() || !oldDispatchPool.has_value()) {
            return BaseSoldierUpdateStatus::invalid_base_index;
        }

        const std::int32_t delta = detail::subtractNativeInt32(
            finalSoldierCount, *oldSoldierCount);
        const std::int32_t newDispatchPool =
            detail::addNativeInt32(*oldDispatchPool, delta);

        const bool soldierUpdated = baseRuntime_.setSoldierSlot(
            baseIndex, stateIndex, finalSoldierCount);
        const bool poolUpdated = baseDispatchRuntime_.setDispatchPool(
            baseIndex, stateIndex, newDispatchPool);
        return soldierUpdated && poolUpdated
            ? BaseSoldierUpdateStatus::success
            : BaseSoldierUpdateStatus::invalid_base_index;
    }

    // Full data/runtime projection of Scene::Game::AddSoldier(base,state,amount).
    // The complete 30-row ARMY_DATA snapshot and raw Sally scalars are explicit
    // inputs because MapRouteRuntime's route records are a partial projection.
    // The native caller must provide every row, including empty owner==-1 rows.
    [[nodiscard]] NativeAddSoldierResult applyNativeAddSoldier(
        std::int32_t baseIndex,
        std::int32_t stateIndex,
        std::int32_t amount,
        std::int32_t gameModeSelector,
        const SallyModeRuntimeState& sallyMode,
        const std::array<
            AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount>& armySnapshot) noexcept
    {
        AddSoldierSnapshot snapshot{};
        for (std::size_t index = 0; index < kBaseCount; ++index) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(index));
            if (base == nullptr) {
                NativeAddSoldierResult failed{};
                failed.status = NativeAddSoldierStatus::invalid_base_index;
                failed.baseIndex = baseIndex;
                failed.stateIndex = stateIndex;
                failed.amount = amount;
                return failed;
            }
            AddSoldierBaseRecordSnapshot& target = snapshot.bases[index];
            target.occupied = base->occupied();
            target.ownerStateIndex = base->ownerStateIndex;
            target.soldierCounts = base->soldierCounts;
        }
        snapshot.armies = armySnapshot;

        std::optional<std::int32_t> oldDispatchPool;
        if (stateIndex != -1) {
            oldDispatchPool = baseDispatchRuntime_.dispatchPool(
                baseIndex, stateIndex);
        }

        const SallyModeRuntimeState::RawFields& rawSally =
            sallyMode.rawFields();
        NativeAddSoldierResult result = calculateNativeAddSoldier(
            snapshot,
            baseIndex,
            stateIndex,
            amount,
            gameModeSelector,
            rawSally.modeFlag,
            rawSally.provisionalArmyIndex,
            oldDispatchPool);
        if (result.status != NativeAddSoldierStatus::success) {
            return result;
        }

        const BaseSoldierUpdateStatus commit = applyAddSoldierFinalCount(
            baseIndex, stateIndex, result.finalSoldierCount);
        if (commit != BaseSoldierUpdateStatus::success) {
            result.status = NativeAddSoldierStatus::commit_failed;
        }
        return result;
    }

    [[nodiscard]] const BaseDispatchRuntime& baseDispatchRuntime() const noexcept {
        return baseDispatchRuntime_;
    }

    [[nodiscard]] std::optional<std::int32_t> baseDispatchPool(
        std::int32_t baseIndex, std::int32_t stateIndex) const noexcept {
        return baseDispatchRuntime_.dispatchPool(baseIndex, stateIndex);
    }

    [[nodiscard]] std::optional<std::int32_t> pendingBaseSendAmount(
        std::int32_t baseIndex, std::int32_t stateIndex) const noexcept {
        return baseDispatchRuntime_.pendingSendAmount(baseIndex, stateIndex);
    }

    [[nodiscard]] bool setBaseDispatchPool(
        std::int32_t baseIndex, std::int32_t stateIndex,
        std::int32_t value) noexcept {
        return baseDispatchRuntime_.setDispatchPool(baseIndex, stateIndex, value);
    }

    [[nodiscard]] bool setPendingBaseSendAmount(
        std::int32_t baseIndex, std::int32_t stateIndex,
        std::int32_t value) noexcept {
        return baseDispatchRuntime_.setPendingSendAmount(
            baseIndex, stateIndex, value);
    }

    // Manual troop(direction) commit after the caller has evaluated IsTroops
    // and supplied its authorization result. A positive pending selection is
    // required before route reservation; successful route setup is followed
    // by the documented +0x8C debit and +0xA0 clear. The native EventCheck
    // callback is not executed by this projection; Game +0xA698 is external.
    [[nodiscard]] TroopSendCommitResult commitSelectedArmySend(
        std::size_t armySlot,
        std::int32_t direction,
        TroopRouteAuthorization routeAuthorization) noexcept
    {
        if (routeAuthorization != TroopRouteAuthorization::accepted) {
            return {TroopSendCommitStatus::route_not_authorized,
                    ArmyRouteOperationStatus::invalid_direction, -1};
        }
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return {TroopSendCommitStatus::invalid_army_slot,
                    ArmyRouteOperationStatus::invalid_source_base, -1};
        }

        const ArmyRouteState& army = *armyRoutes_[armySlot];
        if (army.sourceBaseIndex < 0 ||
            army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {TroopSendCommitStatus::invalid_source_base,
                    ArmyRouteOperationStatus::invalid_source_base, -1};
        }
        if (army.ownerStateIndex < 0 ||
            army.ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {TroopSendCommitStatus::invalid_owner_state,
                    ArmyRouteOperationStatus::invalid_owner_state, -1};
        }
        const auto pending = baseDispatchRuntime_.pendingSendAmount(
            army.sourceBaseIndex, army.ownerStateIndex);
        if (!pending.has_value()) {
            return {TroopSendCommitStatus::invalid_source_base,
                    ArmyRouteOperationStatus::invalid_source_base, -1};
        }
        if (*pending <= 0) {
            return {TroopSendCommitStatus::no_pending_selection,
                    ArmyRouteOperationStatus::success, -1};
        }

        const auto route = issueRouteSegment(armySlot, direction);
        if (!route.has_value() || !static_cast<bool>(*route)) {
            return {TroopSendCommitStatus::route_setup_failed,
                    route.has_value()
                        ? route->status
                        : ArmyRouteOperationStatus::invalid_source_base,
                    -1};
        }

        const auto accounting = commitArmyDispatch(armySlot);
        if (!accounting.has_value() ||
            *accounting != ArmyDispatchAccountingStatus::success) {
            // Route reservation has already been created. Undo only that bit
            // if the separately validated accounting step unexpectedly fails.
            (void)releaseArmyRouteSegment(reservations_, *armyRoutes_[armySlot]);
            return {TroopSendCommitStatus::dispatch_commit_failed,
                    ArmyRouteOperationStatus::success, route->nextBaseIndex};
        }
        return {TroopSendCommitStatus::success,
                ArmyRouteOperationStatus::success, route->nextBaseIndex};
    }

    // Sally-mode manual send wrapper. It requires a known active Game flag,
    // executes the tested route/dispatch commit, and clears +0xA698 only on
    // success. The stale +0xABB8 provisional index is deliberately preserved.
    [[nodiscard]] TroopSendCommitResult commitSelectedSallyArmySend(
        std::size_t armySlot,
        std::int32_t direction,
        TroopRouteAuthorization routeAuthorization,
        SallyModeRuntimeState& sallyMode) noexcept
    {
        const auto modeFlag = sallyMode.rawFields().modeFlag;
        if (!modeFlag.has_value()) {
            return {TroopSendCommitStatus::sally_mode_flag_unknown,
                    ArmyRouteOperationStatus::invalid_direction, -1};
        }
        if (*modeFlag == 0) {
            return {TroopSendCommitStatus::sally_mode_inactive,
                    ArmyRouteOperationStatus::invalid_direction, -1};
        }

        const TroopSendCommitResult result = commitSelectedArmySend(
            armySlot, direction, routeAuthorization);
        if (!result) return result;
        if (!sallyMode.clearModeFlagAfterManualSend()) {
            return {TroopSendCommitStatus::sally_mode_clear_failed,
                    result.routeStatus, result.nextBaseIndex};
        }
        return result;
    }

    [[nodiscard]] std::optional<ArmyDispatchAccountingStatus> commitArmyDispatch(
        std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return commitArmyDispatchAccounting(
            baseDispatchRuntime_, *armyRoutes_[armySlot]);
    }

    [[nodiscard]] std::optional<BaseNativePosition> baseNativePosition(
        std::int32_t baseIndex) const noexcept {
        return baseRuntime_.nativePosition84_88(baseIndex);
    }

    [[nodiscard]] bool setBaseTypeIndex(
        std::int32_t baseIndex, std::int8_t value) noexcept {
        return baseRuntime_.setBaseTypeIndex(baseIndex, value);
    }

    [[nodiscard]] bool setBaseOwnerStateIndex(
        std::int32_t baseIndex, std::int8_t value) noexcept {
        return baseRuntime_.setOwnerStateIndex(baseIndex, value);
    }

    [[nodiscard]] bool setBaseTurnEndCounter24(
        std::int32_t baseIndex, std::int32_t rawValue) noexcept {
        return baseRuntime_.setTurnEndCounter24(baseIndex, rawValue);
    }

    [[nodiscard]] bool setBaseShieldDuration30(
        std::int32_t baseIndex, std::int32_t rawValue) noexcept {
        return baseRuntime_.setShieldDuration30(baseIndex, rawValue);
    }

    // Capture/commit the process-pass timer portion of TurnEndFunc().
    // Bomb/Field-HQ logical-turn slots 7/8 and unused slots 5/6/9 are
    // deliberately outside this projection and remain untouched.
    [[nodiscard]] std::optional<GameTurnEffectTimerPassSnapshot>
    captureProcessPassTimerSnapshot() const noexcept {
        GameTurnEffectTimerPassSnapshot snapshot{};
        for (std::size_t state = 0; state < kStateCount; ++state) {
            for (std::size_t slot = 0;
                 slot < kGameTurnPerPassEffectCounterCount; ++slot) {
                const auto value = stateDataRuntime_.processPassEffectCounter(
                    static_cast<std::int32_t>(state), slot);
                if (!value.has_value()) return std::nullopt;
                snapshot.stateEffectCounters[state][slot] = *value;
            }
        }
        for (std::size_t base = 0; base < kBaseCount; ++base) {
            const auto value = baseRuntime_.shieldDuration30(
                static_cast<std::int32_t>(base));
            if (!value.has_value()) return std::nullopt;
            snapshot.baseShieldDurations[base] = *value;
        }
        return snapshot;
    }

    // Commit the timer helper's complete next snapshot atomically. The five
    // per-pass counters and all 100 Shield words are covered; slots 5/6/7/8/9
    // in the STATE_DATA effect array are not written by this operation.
    [[nodiscard]] bool commitProcessPassTimerSnapshot(
        const GameTurnEffectTimerPassSnapshot& snapshot) noexcept {
        MapRouteRuntime staged = *this;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            for (std::size_t slot = 0;
                 slot < kGameTurnPerPassEffectCounterCount; ++slot) {
                if (!staged.stateDataRuntime_.setProcessPassEffectCounter(
                        static_cast<std::int32_t>(state), slot,
                        snapshot.stateEffectCounters[state][slot])) {
                    return false;
                }
            }
        }
        for (std::size_t base = 0; base < kBaseCount; ++base) {
            if (!staged.baseRuntime_.setShieldDuration30(
                    static_cast<std::int32_t>(base),
                    snapshot.baseShieldDurations[base])) {
                return false;
            }
        }
        *this = std::move(staged);
        return true;
    }

    [[nodiscard]] bool setBaseCannonTargetIndex28(
        std::int32_t baseIndex, std::int32_t targetBaseIndex) noexcept {
        return baseRuntime_.setCannonTargetIndex28(baseIndex, targetBaseIndex);
    }

    [[nodiscard]] bool setBattleAttackerStateIndex(
        std::int32_t baseIndex, std::int32_t attackerStateIndex) noexcept {
        return baseRuntime_.setBattleAttackerStateIndex(
            baseIndex, attackerStateIndex);
    }

    [[nodiscard]] bool setRawBattleWord20(
        std::int32_t baseIndex, std::int32_t value) noexcept {
        return baseRuntime_.setRawBattleWord20(baseIndex, value);
    }

    // The full ordered path, including any Sally branch, is exposed below.
    // This two-argument form is the common no-Sally ownership transfer.
    [[nodiscard]] BaseOwnershipTransitionStatus setBaseUserOwnerTransition(
        std::int32_t baseIndex,
        std::int32_t newOwnerStateIndex) noexcept
    {
        PreparedBaseOwnershipTransition prepared{};
        const auto status = beginBaseUserOwnerTransition(
            baseIndex, newOwnerStateIndex, prepared);
        if (status != BaseOwnershipTransitionStatus::success) return status;
        finishBaseUserOwnerTransition(prepared);
        return BaseOwnershipTransitionStatus::success;
    }

    // Runtime SetArmySpeed(index,resetRoute). GetUpParam(owner,2) starts
    // at 100 and adds 100 for each occupied raw-type-2 base of that owner.
    // STATE_DATA +0x3C[0] is supplied by the caller.
    [[nodiscard]] ArmySpeedCalculationResult updateArmySpeed(
        std::size_t armySlot,
        std::int32_t speedBonusTimer0,
        bool resetRoute) noexcept
    {
        if (armySlot >= armyRoutes_.size() ||
            !armyRoutes_[armySlot].has_value()) {
            ArmySpeedCalculationResult result{};
            result.status = ArmySpeedCalculationStatus::unconfigured_army_slot;
            return result;
        }

        ArmyRouteState& army = *armyRoutes_[armySlot];
        if (army.ownerStateIndex < 0 ||
            army.ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            ArmySpeedCalculationResult result{};
            result.status = ArmySpeedCalculationStatus::invalid_owner_state;
            return result;
        }

        std::int32_t getUpParam2 = 100;
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied() ||
                base->ownerStateIndex != army.ownerStateIndex) {
                continue;
            }
            if (base->baseTypeIndex < 0 ||
                base->baseTypeIndex >=
                    static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
                ArmySpeedCalculationResult result{};
                result.status =
                    ArmySpeedCalculationStatus::invalid_up_param_base_type;
                return result;
            }
            if (base->baseTypeIndex == 2) getUpParam2 += 100;
        }

        return applySetArmySpeed(
            army, getUpParam2, speedBonusTimer0, resetRoute);
    }

    // Collect the exact raw-type-2 SetBaseUser refresh candidates.
    // The returned requests represent SetArmySpeed(index,false); the actual
    // threshold/proportional-progress calculation remains a separate caller step.
    [[nodiscard]] ArmySpeedRefreshRequestResult
    collectSetBaseUserArmySpeedRefreshRequests(
        std::int32_t changedBaseIndex,
        std::int32_t newOwnerStateIndex,
        std::int32_t previousOwnerStateIndex) const noexcept
    {
        ArmySpeedRefreshRequestResult result{};
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status =
                ArmySpeedRefreshCollectionStatus::invalid_changed_base;
            return result;
        }

        const BaseRuntimeRecord* changedBase = baseRuntime_.base(changedBaseIndex);
        if (changedBase == nullptr || !changedBase->occupied()) {
            result.status =
                ArmySpeedRefreshCollectionStatus::unoccupied_changed_base;
            return result;
        }
        const std::int32_t rawBaseTypeIndex = changedBase->baseTypeIndex;
        if (rawBaseTypeIndex < 0 ||
            rawBaseTypeIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
            result.status = ArmySpeedRefreshCollectionStatus::invalid_base_type;
            return result;
        }
        if (rawBaseTypeIndex != 2) {
            result.status = ArmySpeedRefreshCollectionStatus::not_raw_type_two;
            return result;
        }
        if (newOwnerStateIndex < 0 ||
            newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status =
                ArmySpeedRefreshCollectionStatus::invalid_new_owner_state;
            return result;
        }
        if (previousOwnerStateIndex != -1 &&
            (previousOwnerStateIndex < 0 ||
             previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount))) {
            result.status =
                ArmySpeedRefreshCollectionStatus::invalid_previous_owner_state;
            return result;
        }

        const std::size_t scanCount =
            armyRoutes_.size() < kNativeArmyDataRecordCount
                ? armyRoutes_.size()
                : kNativeArmyDataRecordCount;
        for (std::size_t armySlot = 0; armySlot < scanCount; ++armySlot) {
            if (!armyRoutes_[armySlot].has_value()) continue;
            const ArmyRouteState& army = *armyRoutes_[armySlot];
            if (army.ownerStateIndex == -1 ||
                army.movementProgress.rawValue() < 0) {
                continue;
            }
            if (army.ownerStateIndex != newOwnerStateIndex &&
                army.ownerStateIndex != previousOwnerStateIndex) {
                continue;
            }

            result.requests[result.requestCount++] =
                ArmySpeedRefreshRequest{armySlot, false};
        }

        result.status = ArmySpeedRefreshCollectionStatus::success;
        return result;
    }

    // Applies the raw-type-2 SetBaseUser loop after its preceding native
    // side effects (owner/Sally, previous-owner debit, SetNewHead and Field HQ).
    // The timer array maps STATE_DATA[state].+0x3C[0]; it is read separately
    // for each army's owner, exactly as SetArmySpeed does.
    [[nodiscard]] ArmySpeedRefreshApplyResult applySetBaseUserArmySpeedRefreshes(
        std::int32_t changedBaseIndex,
        std::int32_t newOwnerStateIndex,
        std::int32_t previousOwnerStateIndex,
        const std::array<std::int32_t,kStateCount>& speedBonusTimer0ByState) noexcept
    {
        ArmySpeedRefreshApplyResult result{};
        const ArmySpeedRefreshRequestResult requests =
            collectSetBaseUserArmySpeedRefreshRequests(
                changedBaseIndex,
                newOwnerStateIndex,
                previousOwnerStateIndex);
        result.collectionStatus = requests.status;
        result.requestCount = requests.requestCount;

        // SetBaseUser skips this loop entirely for every raw type except 2.
        if (requests.status ==
            ArmySpeedRefreshCollectionStatus::not_raw_type_two) {
            result.status = ArmySpeedRefreshApplyStatus::success;
            return result;
        }
        if (!requests) {
            result.status =
                ArmySpeedRefreshApplyStatus::candidate_collection_failed;
            return result;
        }

        for (std::size_t requestIndex = 0;
             requestIndex < requests.requestCount;
             ++requestIndex) {
            const ArmySpeedRefreshRequest& request =
                requests.requests[requestIndex];
            if (request.armySlot >= armyRoutes_.size() ||
                !armyRoutes_[request.armySlot].has_value()) {
                result.updates[requestIndex].status =
                    ArmySpeedCalculationStatus::unconfigured_army_slot;
                result.status =
                    ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                result.failedArmySlot = request.armySlot;
                return result;
            }

            const std::int32_t ownerStateIndex =
                armyRoutes_[request.armySlot]->ownerStateIndex;
            if (ownerStateIndex < 0 ||
                ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
                result.updates[requestIndex].status =
                    ArmySpeedCalculationStatus::invalid_owner_state;
                result.status =
                    ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                result.failedArmySlot = request.armySlot;
                return result;
            }

            result.updates[requestIndex] = updateArmySpeed(
                request.armySlot,
                speedBonusTimer0ByState[
                    static_cast<std::size_t>(ownerStateIndex)],
                request.resetRoute);
            if (!result.updates[requestIndex]) {
                result.status =
                    ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                result.failedArmySlot = request.armySlot;
                return result;
            }
            ++result.appliedCount;
        }

        result.status = ArmySpeedRefreshApplyStatus::success;
        return result;
    }

    // Called only when STATE_DATA +0x3C[0] changes from 1 to 0 in
    // TurnEndFunc. Native code scans ARMY_DATA rows 0..29 in order and calls
    // SetArmySpeed(row,false) only for the expired state's active/moving rows:
    // owner +0x00 matches and signed progress +0x1C is nonnegative. This uses
    // the same owned-base GetUpParam(owner,2) and speed calculation as the
    // ordinary runtime update, but supplies timer zero after expiry. Each
    // native SetArmySpeed call is sequential; if a later record is invalid,
    // earlier successful updates remain applied and are reported.
    [[nodiscard]] SpeedUpExpiryArmyRefreshResult
    refreshArmiesAfterSpeedUpExpires(std::int32_t ownerStateIndex) noexcept {
        SpeedUpExpiryArmyRefreshResult result{};
        if (ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = SpeedUpExpiryArmyRefreshStatus::invalid_state_index;
            return result;
        }

        if (!hasCompleteNativeArmyDataSnapshot()) {
            result.status =
                SpeedUpExpiryArmyRefreshStatus::incomplete_native_army_snapshot;
            for (std::size_t armySlot = 0;
                 armySlot < armyRoutes_.size() &&
                 armySlot < kNativeArmyDataRecordCount;
                 ++armySlot) {
                if (!armyRoutes_[armySlot].has_value()) {
                    result.failedArmySlot = armySlot;
                    break;
                }
            }
            return result;
        }

        for (std::size_t armySlot = 0;
             armySlot < kNativeArmyDataRecordCount; ++armySlot) {
            const ArmyRouteState& army = *armyRoutes_[armySlot];
            if (army.ownerStateIndex != ownerStateIndex ||
                army.movementProgress.rawValue() < 0) {
                continue;
            }

            ++result.candidateCount;
            result.updates[armySlot] = updateArmySpeed(
                armySlot, 0, false);
            if (!result.updates[armySlot]) {
                result.status =
                    SpeedUpExpiryArmyRefreshStatus::army_speed_update_failed;
                result.failedArmySlot = armySlot;
                return result;
            }
            ++result.appliedCount;
        }

        result.status = SpeedUpExpiryArmyRefreshStatus::success;
        return result;
    }

    [[nodiscard]] NeighborLookupResult lookupNeighbor(
        std::int32_t baseIndex, std::int32_t direction) const noexcept {
        return lookupRuntimeNeighborBase(map_, baseRuntime_, baseIndex, direction);
    }

    [[nodiscard]] ChainDirectionResult findChainDirection(
        std::int32_t baseIndex, std::int32_t targetBaseIndex) const noexcept {
        return findRuntimeChainDirection(map_, baseRuntime_, baseIndex, targetBaseIndex);
    }

    // Paired ARMv6/ARMv7 Scene::Game::IsTroops(base,state,direction,minimum):
    // - positive STATE_DATA[state].+0x3C[4] (Hold) rejects immediately;
    // - minimum is enforced only when BASE_DATA[base].owner equals Game +0xA7E8;
    // - the chosen direction (or every slot for direction -1) must pass
    //   IsPassable and its BASE_DATA +0x54 reservation bit must be clear.
    // The active Game state is supplied separately because the native routine
    // compares against +0xA7E8, not against its state argument.
    [[nodiscard]] IsTroopsResult checkIsTroops(
        std::int32_t sourceBaseIndex,
        std::int32_t stateIndex,
        std::int32_t activeGameStateIndex,
        std::int32_t direction,
        std::int32_t minimumSoldierCount) const noexcept
    {
        if (sourceBaseIndex < 0 ||
            sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {IsTroopsStatus::invalid_source_base,
                    sourceBaseIndex, stateIndex, -1};
        }
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {IsTroopsStatus::invalid_state_index,
                    sourceBaseIndex, stateIndex, -1};
        }
        if (activeGameStateIndex < 0 ||
            activeGameStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {IsTroopsStatus::invalid_active_state,
                    sourceBaseIndex, stateIndex, -1};
        }
        if (direction != -1 &&
            (direction < 0 ||
             direction >= static_cast<std::int32_t>(kMapDirectionSlotCount))) {
            return {IsTroopsStatus::invalid_direction,
                    sourceBaseIndex, stateIndex, -1};
        }

        const auto holdTimer =
            stateDataRuntime_.processPassEffectCounter(stateIndex, 4u);
        if (!holdTimer.has_value()) {
            return {IsTroopsStatus::unknown_hold_timer,
                    sourceBaseIndex, stateIndex, -1};
        }
        if (*holdTimer > 0) {
            return {IsTroopsStatus::hold_active,
                    sourceBaseIndex, stateIndex, -1};
        }

        const BaseRuntimeRecord* source = baseRuntime_.base(sourceBaseIndex);
        if (source == nullptr || !source->occupied()) {
            return {IsTroopsStatus::invalid_source_base,
                    sourceBaseIndex, stateIndex, -1};
        }

        const std::int32_t requiredSoldiers =
            source->ownerStateIndex == activeGameStateIndex
                ? minimumSoldierCount : 0;
        const std::optional<std::int32_t> sourceSoldiers =
            baseRuntime_.soldierSlot(sourceBaseIndex, stateIndex);
        if (!sourceSoldiers.has_value()) {
            return {IsTroopsStatus::unknown_source_garrison,
                    sourceBaseIndex, stateIndex, -1};
        }
        if (requiredSoldiers > *sourceSoldiers) {
            return {IsTroopsStatus::insufficient_source_garrison,
                    sourceBaseIndex, stateIndex, -1};
        }

        const std::int32_t firstDirection = direction == -1 ? 0 : direction;
        const std::int32_t directionLimit =
            direction == -1 ? static_cast<std::int32_t>(kMapDirectionSlotCount)
                            : direction + 1;

        for (std::int32_t candidateDirection = firstDirection;
             candidateDirection < directionLimit;
             ++candidateDirection) {
            const std::uint8_t rule =
                map_.bases[static_cast<std::size_t>(sourceBaseIndex)]
                    .passabilityRules[static_cast<std::size_t>(candidateDirection)];

            bool passable = false;
            if (rule == 0) {
                passable = static_cast<bool>(lookupRuntimeNeighborBase(
                    map_, baseRuntime_, sourceBaseIndex, candidateDirection));
            } else if (rule == 1) {
                const auto passabilityCounter =
                    stateDataRuntime_.processPassEffectCounter(stateIndex, 3u);
                if (!passabilityCounter.has_value()) {
                    return {IsTroopsStatus::unknown_passability_counter,
                            sourceBaseIndex, stateIndex, -1};
                }
                passable = *passabilityCounter > 0;
            }

            if (!passable) continue;

            const auto reserved = isDirectionReserved(
                sourceBaseIndex, candidateDirection, stateIndex);
            if (!reserved.has_value()) {
                return {IsTroopsStatus::invalid_direction,
                        sourceBaseIndex, stateIndex, -1};
            }
            if (!*reserved) {
                return {IsTroopsStatus::allowed,
                        sourceBaseIndex, stateIndex, candidateDirection};
            }
        }

        return {IsTroopsStatus::no_passable_unreserved_direction,
                sourceBaseIndex, stateIndex, -1};
    }

    // Mirrors native Scene::Game::GetBasePath(start, target, owner):
    // breadth-first search outward from target over passable occupied bases
    // owned by owner or its union partners. start is an endpoint and is
    // admitted even when it is not owned by owner. Game +0xA890 receives the
    // shortest edge count when a path is found.
    [[nodiscard]] NativeBasePathResult findBasePath(
        std::int32_t startBaseIndex,
        std::int32_t targetBaseIndex,
        std::int32_t ownerStateIndex) const noexcept
    {
        constexpr std::int32_t kUnvisited = 0x7FFD;
        constexpr std::int32_t kStartSentinel = 0x7FFE;
        constexpr std::int32_t kBlocked = 0x7FFF;

        if (startBaseIndex < 0 ||
            startBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {NativeBasePathStatus::invalid_start_base, -1, 0};
        }
        if (targetBaseIndex < 0 ||
            targetBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {NativeBasePathStatus::invalid_target_base, -1, 0};
        }
        if (ownerStateIndex < -1 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {NativeBasePathStatus::invalid_owner_state, -1, 0};
        }

        const BaseRuntimeRecord* startBase = baseRuntime_.base(startBaseIndex);
        const BaseRuntimeRecord* targetBase = baseRuntime_.base(targetBaseIndex);
        if (startBase == nullptr || !startBase->occupied()) {
            return {NativeBasePathStatus::invalid_start_base, -1, 0};
        }
        if (targetBase == nullptr || !targetBase->occupied()) {
            return {NativeBasePathStatus::invalid_target_base, -1, 0};
        }

        std::optional<std::int32_t> ownerTeam{};
        if (ownerStateIndex >= 0) {
            ownerTeam = stateDataRuntime_.teamIndex(ownerStateIndex);
            if (!ownerTeam.has_value()) {
                return {NativeBasePathStatus::unknown_team_index, -1, 0};
            }
        }

        std::array<std::int32_t, kBaseCount> distance{};
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied()) {
                distance[baseIndex] = kBlocked;
                continue;
            }

            if (ownerStateIndex == -1 ||
                base->ownerStateIndex == ownerStateIndex) {
                distance[baseIndex] = kUnvisited;
                continue;
            }

            const std::int32_t baseOwner = base->ownerStateIndex;
            if (baseOwner < 0 ||
                baseOwner >= static_cast<std::int32_t>(kStateCount)) {
                distance[baseIndex] = kBlocked;
                continue;
            }
            const auto baseTeam = stateDataRuntime_.teamIndex(baseOwner);
            if (!baseTeam.has_value()) {
                return {NativeBasePathStatus::unknown_team_index, -1, 0};
            }
            distance[baseIndex] = *baseTeam == *ownerTeam
                ? kUnvisited : kBlocked;
        }

        // The native routine marks these endpoints after its ownership pass:
        // the search origin is target (distance 0), while start is a sentinel
        // detected when an expansion reaches it.
        distance[static_cast<std::size_t>(startBaseIndex)] = kStartSentinel;
        distance[static_cast<std::size_t>(targetBaseIndex)] = 0;
        if (startBaseIndex == targetBaseIndex) {
            return {NativeBasePathStatus::no_path, -1, 0};
        }

        std::optional<std::int32_t> ownerPassabilityCounter{};
        if (ownerStateIndex >= 0) {
            ownerPassabilityCounter =
                stateDataRuntime_.processPassEffectCounter(ownerStateIndex, 3u);
        }

        std::array<std::size_t, kBaseCount> queue{};
        std::size_t readIndex = 0;
        std::size_t writeIndex = 0;
        queue[writeIndex++] = static_cast<std::size_t>(targetBaseIndex);

        while (readIndex < writeIndex) {
            const std::size_t currentBaseIndex = queue[readIndex++];
            const std::int32_t currentDistance = distance[currentBaseIndex];

            for (std::size_t direction = 0;
                 direction < kDirectionReservationCount;
                 ++direction) {
                const BaseRuntimeRecord* currentBase =
                    baseRuntime_.base(static_cast<std::int32_t>(currentBaseIndex));
                if (currentBase == nullptr || !currentBase->occupied()) {
                    continue;
                }

                const std::uint8_t passabilityRule =
                    map_.bases[currentBaseIndex].passabilityRules[direction];
                bool passable = false;
                switch (passabilityRule) {
                case 0:
                    passable = true;
                    break;
                case 1:
                    if (ownerStateIndex < 0) {
                        return {NativeBasePathStatus::invalid_owner_state, -1, 0};
                    }
                    if (!ownerPassabilityCounter.has_value()) {
                        return {NativeBasePathStatus::unknown_state_counter, -1, 0};
                    }
                    passable = *ownerPassabilityCounter > 0;
                    break;
                case 2:
                case 3:
                default:
                    passable = false;
                    break;
                }
                if (!passable) continue;

                const std::int8_t linkedIndex =
                    map_.bases[currentBaseIndex].neighborBaseIndices[direction];
                if (linkedIndex < 0 ||
                    linkedIndex >= static_cast<std::int8_t>(kBaseCount)) {
                    continue;
                }
                const std::size_t neighborIndex =
                    static_cast<std::size_t>(linkedIndex);
                const BaseRuntimeRecord* neighborBase =
                    baseRuntime_.base(static_cast<std::int32_t>(neighborIndex));
                if (neighborBase == nullptr || !neighborBase->occupied()) {
                    continue;
                }

                const std::int32_t neighborDistance = distance[neighborIndex];
                if (neighborDistance == kBlocked) continue;

                if (neighborDistance == kStartSentinel) {
                    // GetBasePath returns the numeric direction from start
                    // toward the adjacent BFS node, not the reverse direction
                    // used while expanding outward from target.
                    const auto& startLinks =
                        map_.bases[static_cast<std::size_t>(startBaseIndex)]
                            .neighborBaseIndices;
                    for (std::size_t startDirection = 0;
                         startDirection < kDirectionReservationCount;
                         ++startDirection) {
                        if (startLinks[startDirection] ==
                            static_cast<std::int8_t>(currentBaseIndex)) {
                            return {
                                NativeBasePathStatus::found,
                                static_cast<std::int32_t>(startDirection),
                                currentDistance + 1
                            };
                        }
                    }
                    // Native code returns -1 immediately if the reverse link
                    // from start to the discovered adjacent base is absent.
                    return {NativeBasePathStatus::no_path, -1, 0};
                }

                const std::int32_t candidateDistance = currentDistance + 1;
                if (neighborDistance <= candidateDistance) continue;

                distance[neighborIndex] = candidateDistance;
                if (writeIndex >= queue.size()) {
                    return {NativeBasePathStatus::no_path, -1, 0};
                }
                queue[writeIndex++] = neighborIndex;
            }
        }

        return {NativeBasePathStatus::no_path, -1, 0};
    }

    [[nodiscard]] TurnEndReinforcementResult
    calculateTurnEndReinforcement(
        std::int32_t stateIndex,
        battle::NativeBattleSlice slice) const noexcept
    {
        TurnEndReinforcementResult invalid{};
        invalid.stateIndex = stateIndex;
        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return invalid;
        }

        const auto goldMineCount = stateBaseTypeCounters_.value(
            stateIndex, 6);
        if (!goldMineCount.has_value()) return invalid;

        battle::BaseTypeOwnerRecords ownerRecords{};
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr) return invalid;
            ownerRecords[baseIndex] = battle::BaseTypeOwnerRecord{
                base->occupied()
                    ? static_cast<std::int32_t>(base->baseTypeIndex)
                    : -1,
                static_cast<std::int32_t>(base->ownerStateIndex)
            };
        }

        return calculateTurnEndReinforcementAmount(
            slice, stateIndex, ownerRecords, *goldMineCount);
    }

    // Compose the entered-state part of native turnEnd(). The caller supplies
    // raw Game gates/selectors and all 30 ARMY_DATA owner/+0x08 rows because
    // those Game globals/records are not yet owned by this runtime.
    //
    // Per entered state, the order is:
    //   Bomb slot-7 decrement/expiry marker;
    //   calculate the one reinforcement amount from current bases and count[6];
    //   AddSoldier to the primary +0x04 head if it is not -1;
    //   AddSoldier to an active Field-HQ +0x10 target using the same amount;
    //   decrement Field-HQ slot 8 and clear +0x10 at zero.
    //
    // The operation is staged. If either AddSoldier call or a required state
    // field fails validation, no soldier, dispatch-pool, or StateData write is
    // committed. BombAnimation positions and all UI/audio callbacks remain
    // explicit outputs for the engine-side caller.
    [[nodiscard]] TurnEndReinforcementPassResult
    applyTurnEndReinforcementPass(
        battle::NativeBattleSlice slice,
        std::int32_t gameA850,
        std::uint32_t enteredStateMask,
        std::int32_t gameModeSelector,
        const SallyModeRuntimeState& sallyMode)
    {
        TurnEndReinforcementPassResult result{};
        if (gameA850 != -1) return result;

        result.enteredStateLoop = true;
        constexpr std::uint32_t kAllStateBits =
            (std::uint32_t{1} << static_cast<std::uint32_t>(kStateCount)) - 1u;
        if ((enteredStateMask & kAllStateBits) == 0) return result;

        LogicalTurnTimedBaseEffectsSnapshot snapshot{};
        std::array<std::int32_t,kStateCount> mainHeadByState{};
        mainHeadByState.fill(-1);

        // Preflight every field read for entered states before any write.
        for (std::size_t state = 0; state < kStateCount; ++state) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(state);
            if ((enteredStateMask & stateBit) == 0) continue;

            const std::int32_t stateIndex = static_cast<std::int32_t>(state);
            const auto mainHead =
                stateDataRuntime_.mainHeadBaseIndex(stateIndex);
            const auto bombTarget =
                stateDataRuntime_.bombTargetBaseIndex(stateIndex);
            const auto bombDuration =
                stateDataRuntime_.bombDurationSlot7(stateIndex);
            const auto fieldHqTarget =
                stateDataRuntime_.fieldHqBaseIndex(stateIndex);
            const auto fieldHqDuration =
                stateDataRuntime_.fieldHqDurationSlot8(stateIndex);
            if (!mainHead.has_value() || !bombTarget.has_value() ||
                !bombDuration.has_value() || !fieldHqTarget.has_value() ||
                !fieldHqDuration.has_value()) {
                result.status =
                    TurnEndReinforcementPassStatus::unknown_state_data;
                result.failedState = stateIndex;
                return result;
            }

            mainHeadByState[state] = *mainHead;
            snapshot.bombTargetBaseIndex[state] = *bombTarget;
            snapshot.bombDurationSlot7[state] = *bombDuration;
            snapshot.fieldHqTargetBaseIndex[state] = *fieldHqTarget;
            snapshot.fieldHqDurationSlot8[state] = *fieldHqDuration;
        }

        // Calculate one amount per entered state before asking the pure timer
        // pass to build its Field-HQ request list. This same amount is then
        // used for both headquarters.
        for (std::size_t state = 0; state < kStateCount; ++state) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(state);
            if ((enteredStateMask & stateBit) == 0) continue;

            const std::int32_t stateIndex = static_cast<std::int32_t>(state);
            const auto amount =
                calculateTurnEndReinforcement(stateIndex, slice);
            if (!amount) {
                result.status =
                    TurnEndReinforcementPassStatus::reinforcement_calculation_failed;
                result.failedState = stateIndex;
                return result;
            }
            result.reinforcementAmountByState[state] =
                amount.reinforcementAmount;

            const std::int32_t mainHead = mainHeadByState[state];
            if (mainHead != -1 &&
                (mainHead < 0 ||
                 mainHead >= static_cast<std::int32_t>(kBaseCount))) {
                result.status =
                    TurnEndReinforcementPassStatus::invalid_primary_head_base;
                result.failedState = stateIndex;
                return result;
            }

            if (snapshot.fieldHqDurationSlot8[state] > 0) {
                const std::int32_t target =
                    snapshot.fieldHqTargetBaseIndex[state];
                if (target < 0 ||
                    target >= static_cast<std::int32_t>(kBaseCount)) {
                    result.status =
                        TurnEndReinforcementPassStatus::invalid_field_hq_target_base;
                    result.failedState = stateIndex;
                    return result;
                }
            }
        }

        bool addSoldierWillRun = false;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(state);
            if ((enteredStateMask & stateBit) == 0) continue;
            addSoldierWillRun = addSoldierWillRun
                || mainHeadByState[state] != -1
                || snapshot.fieldHqDurationSlot8[state] > 0;
        }

        std::array<AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount>
            armySnapshot{};
        if (addSoldierWillRun &&
            !copyAddSoldierArmySnapshot(armySnapshot, &result.failedArmySlot)) {
            result.status =
                TurnEndReinforcementPassStatus::incomplete_army_snapshot;
            return result;
        }

        result.timedEffects = advanceLogicalTurnTimedBaseEffects(
            snapshot,
            gameA850,
            enteredStateMask,
            result.reinforcementAmountByState);

        // Native turnEnd reads BASE_DATA +0x84/+0x88 for each non--1 Bomb
        // target and appends the world point to its local BombAnimation vector.
        // Resolve every target before mutating the staged runtime; an invalid
        // index fails the whole pass instead of fabricating a coordinate.
        for (std::size_t index = 0;
             index < result.timedEffects.bombAnimationTargetCount; ++index) {
            const BombAnimationTargetRequest& target =
                result.timedEffects.bombAnimationTargets[index];
            const auto position = baseRuntime_.nativePosition84_88(
                target.targetBaseIndex);
            if (!position.has_value()) {
                result.status =
                    TurnEndReinforcementPassStatus::invalid_bomb_target_base;
                result.failedState = target.stateIndex;
                return result;
            }
            result.bombAnimationPositions[result.bombAnimationPositionCount++] = {
                target.stateIndex, target.targetBaseIndex, *position
            };
        }

        MapRouteRuntime staged = *this;

        // Field-HQ requests are emitted in ascending state order. Consume them
        // while walking the same entered-state order so primary HQ always gets
        // its AddSoldier call before that state's temporary Field HQ.
        std::size_t fieldRequestIndex = 0;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            const std::uint32_t stateBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(state);
            if ((enteredStateMask & stateBit) == 0) continue;

            const std::int32_t stateIndex = static_cast<std::int32_t>(state);

            // Bomb +0x3C[7] is decremented before the headquarters writes.
            if (result.timedEffects.next.bombDurationSlot7[state] !=
                snapshot.bombDurationSlot7[state]) {
                if (!staged.stateDataRuntime_.setBombDurationSlot7(
                        stateIndex,
                        result.timedEffects.next.bombDurationSlot7[state])) {
                    result.status =
                        TurnEndReinforcementPassStatus::state_data_write_failed;
                    result.failedState = stateIndex;
                    return result;
                }
            }

            // Primary HQ: +0x04 == -1 means no primary target for this state.
            const std::int32_t mainHead = mainHeadByState[state];
            if (mainHead != -1) {
                NativeAddSoldierResult add = staged.applyNativeAddSoldier(
                    mainHead,
                    stateIndex,
                    result.reinforcementAmountByState[state],
                    gameModeSelector,
                    sallyMode,
                    armySnapshot);
                result.primaryHqAddResults[state] = add;
                if (!add) {
                    result.status =
                        TurnEndReinforcementPassStatus::primary_hq_add_soldier_failed;
                    result.failedState = stateIndex;
                    result.failedAddSoldier = add;
                    return result;
                }
                result.primaryHqApplied[state] = true;
            }

            // Field HQ: same amount, after primary AddSoldier, then its slot-8
            // duration is decremented and its target is cleared at zero.
            if (fieldRequestIndex < result.timedEffects.fieldHqReinforcementCount &&
                result.timedEffects.fieldHqReinforcements[fieldRequestIndex]
                    .stateIndex == stateIndex) {
                const FieldHqReinforcementRequest& request =
                    result.timedEffects.fieldHqReinforcements[fieldRequestIndex++];
                NativeAddSoldierResult add = staged.applyNativeAddSoldier(
                    request.targetBaseIndex,
                    stateIndex,
                    request.reinforcementAmount,
                    gameModeSelector,
                    sallyMode,
                    armySnapshot);
                result.fieldHqAddResults[state] = add;
                if (!add) {
                    result.status =
                        TurnEndReinforcementPassStatus::field_hq_add_soldier_failed;
                    result.failedState = stateIndex;
                    result.failedAddSoldier = add;
                    return result;
                }
                result.fieldHqApplied[state] = true;
            }

            if (result.timedEffects.next.fieldHqDurationSlot8[state] !=
                snapshot.fieldHqDurationSlot8[state]) {
                if (!staged.stateDataRuntime_.setFieldHqDurationSlot8(
                        stateIndex,
                        result.timedEffects.next.fieldHqDurationSlot8[state]) ||
                    !staged.stateDataRuntime_.setFieldHqBaseIndex(
                        stateIndex,
                        result.timedEffects.next.fieldHqTargetBaseIndex[state])) {
                    result.status =
                        TurnEndReinforcementPassStatus::state_data_write_failed;
                    result.failedState = stateIndex;
                    return result;
                }
            }
        }

        *this = std::move(staged);
        return result;
    }

    // Native turnEndFort(): this is deliberately separate from Gold Mine so
    // the caller can dispatch PopupSetIn / sound 15 before turnEndGoldMine().
    [[nodiscard]] TurnEndSpecialBaseTransitionResult
    applyTurnEndFort() noexcept
    {
        TurnEndSpecialBaseTransitionResult result{};
        result.fortTransformedBaseIndices.fill(-1);
        result.goldMineTransformedBaseIndices.fill(-1);

        // Preflight all eligible Fort rows and both affected state counters.
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied() ||
                base->baseTypeIndex != 5 || base->ownerStateIndex == -1) {
                continue;
            }

            const std::int32_t owner = base->ownerStateIndex;
            if (owner < 0 || owner >= static_cast<std::int32_t>(kStateCount)) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::invalid_owner_state;
                return result;
            }
            if (!base->turnEndCounter24.has_value()) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::missing_turn_counter24;
                return result;
            }
            if (!stateBaseTypeCounters_.value(owner, 5).has_value() ||
                !stateBaseTypeCounters_.value(owner, 1).has_value()) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::missing_state_type_counter;
                return result;
            }
        }

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied() ||
                base->baseTypeIndex != 5 || base->ownerStateIndex == -1) {
                continue;
            }
            const std::int32_t owner = base->ownerStateIndex;
            const std::int32_t nextCounter =
                turn_end_special_base_detail::addOneNativeInt32(
                    *base->turnEndCounter24);
            (void)baseRuntime_.setTurnEndCounter24(
                static_cast<std::int32_t>(baseIndex), nextCounter);

            if (nextCounter > 4) {
                const std::int32_t oldFortCount =
                    *stateBaseTypeCounters_.value(owner, 5);
                const std::int32_t newCastleCount =
                    *stateBaseTypeCounters_.value(owner, 1);
                (void)baseRuntime_.setBaseTypeIndex(
                    static_cast<std::int32_t>(baseIndex), 1);
                (void)stateBaseTypeCounters_.setValue(
                    owner, 5,
                    turn_end_special_base_detail::subtractNativeInt32(
                        oldFortCount, 1));
                (void)stateBaseTypeCounters_.setValue(
                    owner, 1,
                    turn_end_special_base_detail::addNativeInt32(
                        newCastleCount, 1));
                result.fortTransformedBaseIndices[
                    result.fortTransformCount++] =
                        static_cast<std::int32_t>(baseIndex);
            }
        }

        result.fortPopupSetInRequestCount = result.fortTransformCount;
        result.fortSoundEffect15RequestCount = result.fortTransformCount;
        result.status = TurnEndSpecialBaseTransitionStatus::success;
        return result;
    }

    // Native turnEndGoldMine(): call only after the Fort phase and its
    // PopupSetIn / sound callbacks have completed.
    [[nodiscard]] TurnEndSpecialBaseTransitionResult
    applyTurnEndGoldMine() noexcept
    {
        TurnEndSpecialBaseTransitionResult result{};
        result.fortTransformedBaseIndices.fill(-1);
        result.goldMineTransformedBaseIndices.fill(-1);

        // Preflight all eligible Gold Mine rows and both affected counters.
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied() ||
                base->baseTypeIndex != 6 || base->ownerStateIndex == -1) {
                continue;
            }

            const std::int32_t owner = base->ownerStateIndex;
            if (owner < 0 || owner >= static_cast<std::int32_t>(kStateCount)) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::invalid_owner_state;
                return result;
            }
            if (!base->turnEndCounter24.has_value()) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::missing_turn_counter24;
                return result;
            }
            if (!stateBaseTypeCounters_.value(owner, 6).has_value() ||
                !stateBaseTypeCounters_.value(owner, 7).has_value()) {
                result.status =
                    TurnEndSpecialBaseTransitionStatus::missing_state_type_counter;
                return result;
            }
        }

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base == nullptr || !base->occupied() ||
                base->baseTypeIndex != 6 || base->ownerStateIndex == -1) {
                continue;
            }
            const std::int32_t owner = base->ownerStateIndex;
            const std::int32_t nextCounter =
                turn_end_special_base_detail::addOneNativeInt32(
                    *base->turnEndCounter24);
            (void)baseRuntime_.setTurnEndCounter24(
                static_cast<std::int32_t>(baseIndex), nextCounter);

            if (nextCounter > 2) {
                const std::int32_t oldGoldMineCount =
                    *stateBaseTypeCounters_.value(owner, 6);
                const std::int32_t newTypeSevenCount =
                    *stateBaseTypeCounters_.value(owner, 7);
                (void)baseRuntime_.setBaseTypeIndex(
                    static_cast<std::int32_t>(baseIndex), 7);
                (void)stateBaseTypeCounters_.setValue(
                    owner, 6,
                    turn_end_special_base_detail::subtractNativeInt32(
                        oldGoldMineCount, 1));
                (void)stateBaseTypeCounters_.setValue(
                    owner, 7,
                    turn_end_special_base_detail::addNativeInt32(
                        newTypeSevenCount, 1));
                result.goldMineTransformedBaseIndices[
                    result.goldMineTransformCount++] =
                        static_cast<std::int32_t>(baseIndex);
            }
        }

        result.status = TurnEndSpecialBaseTransitionStatus::success;
        return result;
    }

    // Compatibility/composition helper. The staged MapRouteRuntime keeps the
    // former all-or-nothing behavior for callers that do not need to interleave
    // Fort UI/audio callbacks before Gold Mine processing.
    [[nodiscard]] TurnEndSpecialBaseTransitionResult
    applyTurnEndFortAndGoldMine() noexcept
    {
        MapRouteRuntime staged = *this;
        const auto fort = staged.applyTurnEndFort();
        if (!fort) return fort;
        const auto goldMine = staged.applyTurnEndGoldMine();
        if (!goldMine) return goldMine;

        TurnEndSpecialBaseTransitionResult result = fort;
        result.goldMineTransformedBaseIndices =
            goldMine.goldMineTransformedBaseIndices;
        result.goldMineTransformCount = goldMine.goldMineTransformCount;
        result.status = TurnEndSpecialBaseTransitionStatus::success;
        *this = std::move(staged);
        return result;
    }

    [[nodiscard]] const StateBaseTypeCounters& stateBaseTypeCounters() const noexcept {
        return stateBaseTypeCounters_;
    }

    [[nodiscard]] std::optional<std::int32_t> stateBaseTypeCounter(
        std::int32_t ownerStateIndex, std::int32_t counterIndex) const noexcept {
        return stateBaseTypeCounters_.value(ownerStateIndex, counterIndex);
    }

    [[nodiscard]] bool setStateBaseTypeCounter(
        std::int32_t ownerStateIndex,
        std::int32_t counterIndex,
        std::int32_t rawValue) noexcept {
        return stateBaseTypeCounters_.setValue(ownerStateIndex, counterIndex, rawValue);
    }

    [[nodiscard]] PassabilityRuleResult evaluatePassabilityRule(
        std::int32_t baseIndex,
        std::int32_t ownerStateIndex,
        std::int32_t direction) const noexcept {
        const auto counter = stateBaseTypeCounters_.value(
            ownerStateIndex,
            static_cast<std::int32_t>(kPassabilityRule1CounterIndex));
        return evaluateRuntimePassabilityRule(
            map_, baseRuntime_, baseIndex, ownerStateIndex, direction, counter);
    }

    [[nodiscard]] TraversalResult findFirstPassableNeighbor(
        std::int32_t baseIndex, std::int32_t ownerStateIndex) const noexcept {
        if (ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {TraversalStatus::invalid_owner_state, -1, std::nullopt};
        }
        const auto counter = stateBaseTypeCounters_.value(
            ownerStateIndex,
            static_cast<std::int32_t>(kPassabilityRule1CounterIndex));
        return findFirstRuntimePassableNeighbor(
            map_, baseRuntime_, baseIndex, ownerStateIndex, counter);
    }

    // Called after BombAnimation::update(). The boolean is the native
    // post-update animation-list gate: updateBombItem() leaves +0xA806 set
    // when the animation list has no pending item to resolve.
    //
    // This is the complete four-STATE_DATA updateBombItem pass. It preserves
    // the native ordered five-slot walk, one shared reduction value, owner
    // clamp, Game +0xA808/+0xA80C bookkeeping, Sally provisional-army writes,
    // ArmyInit partial reset, battle-attacker cleanup, and Bomb-field clears.
    // All participating state is staged so unknown inputs cannot half-apply.
    [[nodiscard]] BombItemUpdateResult applyBombItemUpdateAfterAnimation(
        bool animationHasPendingEffects,
        BombItemRuntimeState& bombState,
        SallyModeRuntimeState& sallyMode)
    {
        BombItemUpdateResult result{};
        const auto initialBombFields = bombState.rawFields();
        if (!initialBombFields.animationFlag.has_value()) {
            result.status = BombItemUpdateStatus::unknown_animation_flag;
            return result;
        }
        if (*initialBombFields.animationFlag == 0) {
            result.status = BombItemUpdateStatus::not_active;
            return result;
        }
        if (!animationHasPendingEffects) {
            result.status = BombItemUpdateStatus::animation_not_ready;
            return result;
        }

        MapRouteRuntime staged = *this;
        BombItemRuntimeState stagedBomb = bombState;
        SallyModeRuntimeState stagedSally = sallyMode;
        const auto activeStateValue = stagedSally.rawFields().activeStateIndex;
        if (!activeStateValue.has_value()) {
            result.status = BombItemUpdateStatus::unknown_active_state;
            return result;
        }
        const std::int32_t activeState = *activeStateValue;

        // Native IsSallyBase() is only consulted on the active-state slots
        // described below. Keep its missing team-index inputs distinct from a
        // proven false predicate; never substitute faction index for team ID.
        const auto isSallyBase = [&](std::int32_t baseIndex,
                                     std::int32_t baseOwner) -> std::optional<bool> {
            const SallyModeRuntimeState::RawFields& raw = stagedSally.rawFields();
            if (!raw.modeFlag.has_value()) return std::nullopt;
            if (*raw.modeFlag == 0) return false;
            if (baseOwner == -1) return false;
            if (!raw.activeStateIndex.has_value() ||
                *raw.activeStateIndex < 0) {
                return std::nullopt;
            }

            // Resolve team identity before +0xA620, as native IsSallyBase does.
            // A known team mismatch is false even when selected-base data is
            // unavailable; a matching team still requires that saved index.
            // Native IsSallyBase reads active-state team first, then owner team.
            const auto activeTeam =
                staged.stateDataRuntime_.teamIndex(*raw.activeStateIndex);
            const auto ownerTeam = staged.stateDataRuntime_.teamIndex(baseOwner);
            return stagedSally.evaluateIsSallyBase(
                baseIndex, baseOwner, ownerTeam, activeTeam);
        };

        const auto provisionalArmy = [&]() -> std::optional<std::size_t> {
            const auto index =
                stagedSally.rawFields().provisionalArmyIndex;
            if (!index.has_value() || *index < 0 ||
                static_cast<std::size_t>(*index) >= staged.armyRoutes_.size() ||
                !staged.armyRoutes_[static_cast<std::size_t>(*index)].has_value()) {
                return std::nullopt;
            }
            return static_cast<std::size_t>(*index);
        };

        for (std::size_t state = 0; state < kStateCount; ++state) {
            const std::int32_t stateIndex = static_cast<std::int32_t>(state);
            const auto targetValue =
                staged.stateDataRuntime_.bombTargetBaseIndex(stateIndex);
            if (!targetValue.has_value()) {
                result.status = BombItemUpdateStatus::unknown_state_data;
                return result;
            }
            if (*targetValue == -1) continue;

            const auto durationValue =
                staged.stateDataRuntime_.bombDurationSlot7(stateIndex);
            if (!durationValue.has_value()) {
                result.status = BombItemUpdateStatus::unknown_state_data;
                return result;
            }
            if (*durationValue != -1) continue;

            const auto variantValue =
                staged.stateDataRuntime_.bombVariantIndex(stateIndex);
            if (!variantValue.has_value()) {
                result.status = BombItemUpdateStatus::unknown_state_data;
                return result;
            }

            const std::int32_t targetBaseIndex = *targetValue;
            const BaseRuntimeRecord* initialBase =
                staged.baseRuntime_.base(targetBaseIndex);
            if (initialBase == nullptr) {
                result.status = BombItemUpdateStatus::invalid_target_base;
                return result;
            }
            const auto firstSoldierSlot =
                staged.baseRuntime_.soldierSlot(targetBaseIndex, 0);
            if (!firstSoldierSlot.has_value()) {
                result.status = BombItemUpdateStatus::unknown_base_soldier_slot;
                return result;
            }

            std::int32_t reductionSeed = *firstSoldierSlot;
            // The initial +0x08 soldier slot includes the provisional Sally
            // army only for active state 0 and a true IsSallyBase(target).
            if (activeState == 0) {
                const auto sally = isSallyBase(
                    targetBaseIndex, initialBase->ownerStateIndex);
                if (!sally.has_value()) {
                    result.status = BombItemUpdateStatus::unknown_sally_state;
                    return result;
                }
                if (*sally) {
                    const auto armyIndex = provisionalArmy();
                    if (!armyIndex.has_value()) {
                        result.status = BombItemUpdateStatus::invalid_sally_army;
                        return result;
                    }
                    reductionSeed = bomb_item_detail::addNativeInt32(
                        reductionSeed,
                        staged.armyRoutes_[*armyIndex]->soldierCount);
                }
            }

            // STATE_DATA +0x0C selects the exact native reduction arithmetic:
            // floor(n/2), floor(3n/4), or n. The calculation is in 32-bit
            // ARM words; unknown selectors leave the initialized reduction 0.
            std::int32_t sharedReduction =
                bomb_item_detail::initialReduction(
                    reductionSeed, *variantValue);
            result.targetBaseByState[state] = targetBaseIndex;
            ++result.processedBombCount;

            // updateBombItem walks physical BASE_DATA slots 0,1,2,3,neutral
            // in that order. When the current slot is the owner slot, it
            // clamps the one shared reduction to n-1; subsequent slots see
            // the clamped value, earlier slots have already consumed the old
            // value. This order is observable and intentionally not batched.
            for (std::int32_t slot = 0; slot < 5; ++slot) {
                const BaseRuntimeRecord* currentBase =
                    staged.baseRuntime_.base(targetBaseIndex);
                if (currentBase == nullptr) {
                    result.status = BombItemUpdateStatus::invalid_target_base;
                    return result;
                }
                const std::int32_t slotOwner = slot == 4 ? -1 : slot;
                if (slotOwner == currentBase->ownerStateIndex) {
                    const std::int32_t ownerMaximum =
                        bomb_item_detail::subtractNativeInt32(reductionSeed, 1);
                    if (ownerMaximum <= sharedReduction) {
                        sharedReduction = ownerMaximum;
                    }
                }

                // Game +0xA808 is updated once per slot when the Bomb-owning
                // STATE_DATA row is the active state. It is an aggregate raw
                // counter, not a percent or per-slot soldier value.
                if (activeState == stateIndex) {
                    auto fields = stagedBomb.rawFields();
                    if (!fields.lossCounters.has_value()) {
                        result.status = BombItemUpdateStatus::unknown_loss_counters;
                        return result;
                    }
                    (*fields.lossCounters)[0] =
                        bomb_item_detail::saturatingCounterAdd(
                            (*fields.lossCounters)[0], sharedReduction);
                    stagedBomb.restoreRawFields(fields);
                }

                const auto oldSoldiersValue =
                    staged.baseRuntime_.soldierSlot(targetBaseIndex, slot);
                if (!oldSoldiersValue.has_value()) {
                    result.status = BombItemUpdateStatus::unknown_base_soldier_slot;
                    return result;
                }
                const auto oldDispatchValue =
                    staged.baseDispatchRuntime_.dispatchPool(
                        targetBaseIndex, slot);
                if (!oldDispatchValue.has_value()) {
                    result.status = BombItemUpdateStatus::unknown_dispatch_pool;
                    return result;
                }

                BombItemSlotUpdate update{};
                update.stateIndex = stateIndex;
                update.baseIndex = targetBaseIndex;
                update.soldierSlot = slot;
                update.reduction = sharedReduction;
                update.oldSoldiers = *oldSoldiersValue;
                update.oldDispatchPool = *oldDispatchValue;

                // Only the active state's physical slot reaches the second
                // counter and IsSallyBase branch. The other four ordinary
                // slots use direct native subtraction without a zero floor.
                if (activeState == slot) {
                    auto fields = stagedBomb.rawFields();
                    if (!fields.lossCounters.has_value()) {
                        result.status = BombItemUpdateStatus::unknown_loss_counters;
                        return result;
                    }
                    (*fields.lossCounters)[1] =
                        bomb_item_detail::saturatingCounterAdd(
                            (*fields.lossCounters)[1], sharedReduction);
                    stagedBomb.restoreRawFields(fields);

                    const auto sally = isSallyBase(
                        targetBaseIndex, currentBase->ownerStateIndex);
                    if (!sally.has_value()) {
                        result.status = BombItemUpdateStatus::unknown_sally_state;
                        return result;
                    }

                    if (*sally) {
                        const auto armyIndex = provisionalArmy();
                        if (!armyIndex.has_value()) {
                            result.status = BombItemUpdateStatus::invalid_sally_army;
                            return result;
                        }

                        ArmyRouteState& army = *staged.armyRoutes_[*armyIndex];
                        const std::int32_t garrisonAfter =
                            bomb_item_detail::subtractNativeInt32(
                                *oldSoldiersValue, sharedReduction);
                        // Native owner==active state keeps at least one; an
                        // allied owner follows the separate zero-floor branch.
                        const bool sameOwner =
                            currentBase->ownerStateIndex == activeState;
                        const std::int32_t nextGarrison = sameOwner
                            ? bomb_item_detail::clampLowerBound(garrisonAfter, 1)
                            : bomb_item_detail::clampLowerBound(garrisonAfter, 0);

                        const std::int32_t armyBefore = army.soldierCount;
                        const std::int32_t armyAfterRaw =
                            bomb_item_detail::subtractNativeInt32(
                                armyBefore, sharedReduction);
                        const std::int32_t nextArmy =
                            bomb_item_detail::clampLowerBound(armyAfterRaw, 0);

                        (void)staged.baseRuntime_.setSoldierSlot(
                            targetBaseIndex, slot, nextGarrison);
                        army.soldierCount = nextArmy;
                        const std::int32_t nextDispatch =
                            bomb_item_detail::addNativeInt32(nextGarrison, nextArmy);
                        (void)staged.baseDispatchRuntime_.setDispatchPool(
                            targetBaseIndex, activeState, nextDispatch);

                        update.sallyPath = true;
                        update.newSoldiers = nextGarrison;
                        update.newDispatchPool = nextDispatch;
                        update.oldSallyArmySoldiers = armyBefore;
                        update.newSallyArmySoldiers = nextArmy;

                        if (nextArmy == 0) {
                            auto gameFields = stagedBomb.rawFields();
                            if (!gameFields.matchArmyIndex.has_value()) {
                                result.status =
                                    BombItemUpdateStatus::unknown_match_army_index;
                                return result;
                            }
                            army.applyArmyInitPartialReset();
                            if (*gameFields.matchArmyIndex ==
                                static_cast<std::int32_t>(*armyIndex)) {
                                gameFields.matchArmyIndex = -1;
                                stagedBomb.restoreRawFields(gameFields);
                            }
                            stagedSally.setModeFlag(0);
                            update.sallyArmyInitialized = true;
                            result.armyInitIndices.push_back(
                                static_cast<std::int32_t>(*armyIndex));
                        }

                        result.slotUpdates.push_back(update);
                        continue;
                    }
                }

                // Native common path: subtract the shared amount directly
                // from the soldier and dispatch words. There is no max(0)
                // on these ordinary slots.
                const std::int32_t nextSoldiers =
                    bomb_item_detail::subtractNativeInt32(
                        *oldSoldiersValue, sharedReduction);
                const std::int32_t nextDispatch =
                    bomb_item_detail::subtractNativeInt32(
                        *oldDispatchValue, sharedReduction);
                (void)staged.baseRuntime_.setSoldierSlot(
                    targetBaseIndex, slot, nextSoldiers);
                (void)staged.baseDispatchRuntime_.setDispatchPool(
                    targetBaseIndex, slot, nextDispatch);
                update.newSoldiers = nextSoldiers;
                update.newDispatchPool = nextDispatch;
                result.slotUpdates.push_back(update);
            }

            // After all five slots, updateBombItem reads the active attacker
            // state from BASE_DATA +0x1C, then indexes this same BASE_DATA
            // soldier array (+0x08 + 4*attackerState). It does not inspect
            // ARMY_DATA here. A zero attacker slot clears only the marker.
            const BaseRuntimeRecord* afterSlots =
                staged.baseRuntime_.base(targetBaseIndex);
            if (afterSlots == nullptr ||
                !afterSlots->battleAttackerStateIndex.has_value()) {
                result.status = BombItemUpdateStatus::unknown_battle_attacker;
                return result;
            }
            const std::int32_t attackerState =
                *afterSlots->battleAttackerStateIndex;
            if (attackerState != -1) {
                if (attackerState < 0 ||
                    attackerState >= static_cast<std::int32_t>(kStateCount)) {
                    result.status =
                        BombItemUpdateStatus::invalid_battle_attacker_state;
                    return result;
                }
                const auto attackerSoldiers = staged.baseRuntime_.soldierSlot(
                    targetBaseIndex, attackerState);
                if (!attackerSoldiers.has_value()) {
                    result.status =
                        BombItemUpdateStatus::unknown_battle_attacker_slot;
                    return result;
                }
                if (*attackerSoldiers == 0) {
                    (void)staged.baseRuntime_.setBattleAttackerStateIndex(
                        targetBaseIndex, -1);
                }
            }

            if (!staged.stateDataRuntime_.setBombTargetBaseIndex(
                    stateIndex, -1) ||
                !staged.stateDataRuntime_.setBombDurationSlot7(
                    stateIndex, 0)) {
                result.status = BombItemUpdateStatus::unknown_state_data;
                return result;
            }
        }

        auto finalBombFields = stagedBomb.rawFields();
        finalBombFields.animationFlag = 0;
        stagedBomb.restoreRawFields(finalBombFields);

        *this = std::move(staged);
        sallyMode = std::move(stagedSally);
        bombState = std::move(stagedBomb);
        result.status = BombItemUpdateStatus::success;
        result.animationFlagCleared = true;
        return result;
    }

    [[nodiscard]] std::size_t armySlotCount() const noexcept {
        return armyRoutes_.size();
    }

    [[nodiscard]] bool hasNativeBaseDataSnapshot() const noexcept {
        return nativeBaseDataSnapshotAvailable_;
    }

    // BASE_DATA +0x2C is shared by ItemDrop's one-shot bit and the
    // ComputerInroad/GetImportantBase target-exclusion bit. Expose the raw
    // word without assigning a broader semantic name to its remaining bits.
    [[nodiscard]] std::optional<std::uint32_t> nativeBaseFlagsWord2C(
        std::int32_t baseIndex) const noexcept {
        if (!nativeBaseDataSnapshotAvailable_ ||
            baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return std::nullopt;
        }
        return base_data_native_snapshot_detail::readUInt32LE(
            nativeBaseDataSnapshot_[static_cast<std::size_t>(baseIndex)],
            base_data_native_snapshot_detail::kItemDropGuardOffset);
    }

    [[nodiscard]] std::optional<std::uint32_t> nativeItemDropGuardWord(
        std::int32_t baseIndex) const noexcept {
        return nativeBaseFlagsWord2C(baseIndex);
    }

    // Commits the native ItemDrop memory writes as one map-owned transaction.
    // slot 0..4 writes the five inventory words. slot 5 is only the native
    // full-inventory sentinel: ItemDrop skips the inventory store entirely
    // and lets Game::ItemGet report Game +0xA880=1. It does not write
    // STATE_DATA +0x3C.
    [[nodiscard]] bool commitNativeItemDrop(
        std::int32_t baseIndex,
        std::int32_t inventoryStateIndex,
        std::size_t inventorySlot,
        std::int32_t itemId) {
        if (!nativeBaseDataSnapshotAvailable_ ||
            !stateDataRuntime_.hasNativeRecordSnapshot() ||
            baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount) ||
            inventoryStateIndex < 0 ||
            inventoryStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            inventorySlot > kItemInventorySlotCount) {
            return false;
        }

        MapRouteRuntime staged = *this;
        const std::uint32_t guard =
            base_data_native_snapshot_detail::readUInt32LE(
                staged.nativeBaseDataSnapshot_[
                    static_cast<std::size_t>(baseIndex)],
                base_data_native_snapshot_detail::kItemDropGuardOffset);
        if ((guard & 1u) != 0u) return false;

        base_data_native_snapshot_detail::writeUInt32LE(
            staged.nativeBaseDataSnapshot_[
                static_cast<std::size_t>(baseIndex)],
            base_data_native_snapshot_detail::kItemDropGuardOffset,
            guard | 1u);

        if (inventorySlot < kItemInventorySlotCount &&
            !staged.stateDataRuntime_.setItemInventorySlot(
                inventoryStateIndex, inventorySlot, itemId)) {
            return false;
        }

        // Native ItemDrop branches around the array store when its slot scan
        // finds all five inventory entries occupied. The reward is represented
        // by the ItemGet/full-inventory request, not by an adjacent-word write.
        *this = std::move(staged);
        return true;
    }

    [[nodiscard]] bool hasNativeMapWorldSnapshot() const noexcept {
        return nativeBaseDataSnapshotAvailable_
            && stateDataRuntime_.hasNativeRecordSnapshot()
            && hasCompleteNativeArmyDataSnapshot();
    }

    // Full data projection of expressionScript outer selector 3 and its
    // conditional BetrayFunc call. BetrayFunc's temporary STATE_DATA +0x00
    // writes are restored before the selector's final persistent store.
    // The result exposes, but does not execute, AttackAnimationList and
    // SetArmyAnim presentation callbacks.
    [[nodiscard]] BetrayFuncResult applyExpressionSelector3(
        std::int32_t stateIndex,
        std::int32_t newTeamIndex,
        std::optional<std::uint32_t> enteredStateMaskA7EC,
        SallyModeRuntimeState& sallyMode,
        std::optional<std::int32_t> matchArmyIndexA800 = std::nullopt)
    {
        BetrayFuncResult result{};
        result.stateIndex = stateIndex;
        result.newTeamIndex = newTeamIndex;
        result.matchArmyIndexA800After = matchArmyIndexA800;

        if (stateIndex < 0 ||
            stateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = ExpressionAction3Status::invalid_state_index;
            return result;
        }
        if (newTeamIndex < 0 ||
            newTeamIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = ExpressionAction3Status::invalid_team_index;
            return result;
        }

        StateDataRuntime::TeamIndexArray initialTeams{};
        if (!stateDataRuntime_.copyTeamIndexByState(initialTeams)) {
            result.status =
                ExpressionAction3Status::state_team_index_unavailable;
            return result;
        }
        const std::int32_t oldTeamIndex =
            initialTeams[static_cast<std::size_t>(stateIndex)];
        result.oldTeamIndex = oldTeamIndex;

        // Native selector 3 always reaches its final +0x00 store. Only the
        // changed-value branch calls BetrayFunc and needs the complete world.
        if (oldTeamIndex == newTeamIndex) {
            MapRouteRuntime staged = *this;
            if (!staged.stateDataRuntime_.setTeamIndex(
                    stateIndex, newTeamIndex)) {
                result.status =
                    ExpressionAction3Status::state_team_index_unavailable;
                return result;
            }
            *this = std::move(staged);
            result.status = ExpressionAction3Status::success;
            return result;
        }

        if (!hasNativeMapWorldSnapshot()) {
            result.status =
                ExpressionAction3Status::native_map_world_snapshot_unavailable;
            return result;
        }

        const SallyModeRuntimeState::RawFields initialSally =
            sallyMode.rawFields();
        if (!initialSally.modeFlag.has_value() ||
            (*initialSally.modeFlag != 0u &&
             !initialSally.activeStateIndex.has_value())) {
            result.status = ExpressionAction3Status::sally_state_unavailable;
            return result;
        }
        if (initialSally.activeStateIndex.has_value() &&
            *initialSally.activeStateIndex >=
                static_cast<std::int32_t>(kStateCount)) {
            result.status = ExpressionAction3Status::invalid_sally_active_state;
            return result;
        }

        MapRouteRuntime staged = *this;
        SallyModeRuntimeState stagedSally = sallyMode;
        result.betrayFuncInvoked = true;

        const auto teamForState = [&staged](std::int32_t candidateState)
            -> std::optional<std::int32_t> {
            if (candidateState < 0 ||
                candidateState >= static_cast<std::int32_t>(kStateCount)) {
                return std::nullopt;
            }
            return staged.stateDataRuntime_.teamIndex(candidateState);
        };

        const auto findFreeArmy = [&staged]()
            -> std::optional<std::size_t> {
            for (std::size_t armySlot = 0;
                 armySlot < kNativeArmyDataRecordCount;
                 ++armySlot) {
                const ArmyRouteState* army = staged.armyRoute(armySlot);
                if (army == nullptr) return std::nullopt;
                if (army->ownerStateIndex == -1) return armySlot;
            }
            return std::nullopt;
        };

        const auto commitArmyInit = [&staged, &result](
            std::size_t armySlot,
            std::optional<std::int32_t>& eventArmyIndex) -> bool {
            if (!staged.applyArmyInitPartialReset(armySlot)) return false;
            result.armyInitIndices.push_back(armySlot);
            if (eventArmyIndex.has_value() &&
                *eventArmyIndex == static_cast<std::int32_t>(armySlot)) {
                eventArmyIndex = -1;
            }
            return true;
        };

        const auto createRouteArmy = [&staged, &result, &findFreeArmy](
            std::int32_t baseIndex,
            std::int32_t soldierState,
            std::int32_t soldierCount) -> bool {
            const auto freeSlot = findFreeArmy();
            // GetFreeArmy() returns -1 when every row is occupied. Native
            // BetrayFunc leaves this garrison untouched in that case.
            if (!freeSlot.has_value()) {
                for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
                    if (staged.armyRoute(slot) == nullptr) {
                        result.status =
                            ExpressionAction3Status::army_record_unavailable;
                        return false;
                    }
                }
                return true;
            }

            auto words = staged.armyRecordRawWords(*freeSlot);
            if (!words.has_value()) {
                result.status = ExpressionAction3Status::army_record_unavailable;
                return false;
            }
            (*words)[0] = soldierState;
            (*words)[1] = -1;
            (*words)[2] = soldierCount;
            if (!staged.restoreArmyRecordRawWords(*freeSlot, *words) ||
                !staged.baseRuntime_.setSoldierSlot(baseIndex, soldierState, 0) ||
                !staged.baseDispatchRuntime_.setDispatchPool(
                    baseIndex, soldierState, 0)) {
                result.status =
                    ExpressionAction3Status::base_record_write_failed;
                return false;
            }
            result.allocatedArmySlots.push_back(*freeSlot);

            // The first occupied neighbor of the current base is the source
            // of the new army. GetChain is then called in reverse order:
            // GetChain(neighbor,currentBase), not GetChain(current,neighbor).
            std::optional<std::int32_t> firstOccupiedNeighbor;
            for (std::int32_t direction = 0;
                 direction < static_cast<std::int32_t>(kDirectionReservationCount);
                 ++direction) {
                const std::int32_t neighbor =
                    staged.map_.bases[static_cast<std::size_t>(baseIndex)]
                        .neighborBaseIndices[static_cast<std::size_t>(direction)];
                if (neighbor == -1) continue;
                const BaseRuntimeRecord* neighborBase =
                    staged.baseRuntime_.base(neighbor);
                if (neighborBase != nullptr && neighborBase->occupied()) {
                    firstOccupiedNeighbor = neighbor;
                    break;
                }
            }

            // With no occupied neighbor, native code leaves the newly
            // allocated row at its first three writes. It does not write +0x0C
            // or call SetArmyMove.
            if (!firstOccupiedNeighbor.has_value()) return true;

            words = staged.armyRecordRawWords(*freeSlot);
            if (!words.has_value()) {
                result.status = ExpressionAction3Status::army_record_unavailable;
                return false;
            }
            (*words)[3] = *firstOccupiedNeighbor;
            if (!staged.restoreArmyRecordRawWords(*freeSlot, *words)) {
                result.status = ExpressionAction3Status::army_record_write_failed;
                return false;
            }

            const ChainDirectionResult chain =
                staged.findChainDirection(*firstOccupiedNeighbor, baseIndex);
            if (chain.status == ChainDirectionStatus::found &&
                chain.direction.has_value()) {
                const auto route = staged.startUnreservedRouteSegment(
                    *freeSlot, static_cast<std::int32_t>(*chain.direction));
                if (!route.has_value() ||
                    route->status != ArmyRouteOperationStatus::success ||
                    !staged.setArmyChainIndex(
                        *freeSlot, static_cast<std::int32_t>(*chain.direction))) {
                    result.status =
                        ExpressionAction3Status::unreserved_route_setup_failed;
                    return false;
                }

                const auto speedTimer =
                    staged.stateDataRuntime_.processPassEffectCounter(
                        soldierState, 0u);
                if (!speedTimer.has_value()) {
                    result.status =
                        ExpressionAction3Status::army_speed_timer_unavailable;
                    return false;
                }
                const ArmySpeedCalculationResult speed =
                    staged.updateArmySpeed(*freeSlot, *speedTimer, true);
                if (!speed) {
                    result.status =
                        ExpressionAction3Status::army_speed_calculation_failed;
                    return false;
                }

                result.routeAnimationRequests.push_back(
                    BetrayRouteAnimationRequest{
                        *freeSlot,
                        *firstOccupiedNeighbor,
                        baseIndex,
                        static_cast<std::int32_t>(*chain.direction)
                    });
            }

            // This store follows SetArmyMove even when GetChain returns -1.
            // In that case SetArmyMove has no route mutation, but the native
            // caller still overwrites +0x1C with the retained +0x20 minus one.
            words = staged.armyRecordRawWords(*freeSlot);
            if (!words.has_value()) {
                result.status = ExpressionAction3Status::army_record_unavailable;
                return false;
            }
            (*words)[7] = detail::subtractNativeInt32((*words)[8], 1);
            if (!staged.restoreArmyRecordRawWords(*freeSlot, *words)) {
                result.status = ExpressionAction3Status::army_record_write_failed;
                return false;
            }
            return true;
        };

        const auto createBattleArmy = [&staged, &result, &findFreeArmy,
                                       &commitArmyInit, newTeamIndex,
                                       oldTeamIndex, stateIndex](
            std::int32_t baseIndex,
            std::int32_t armyOwnerState,
            std::int32_t soldierCount,
            std::optional<std::int32_t>& eventArmyIndex) -> bool {
            const auto freeSlot = findFreeArmy();
            if (!freeSlot.has_value()) {
                for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
                    if (staged.armyRoute(slot) == nullptr) {
                        result.status =
                            ExpressionAction3Status::army_record_unavailable;
                        return false;
                    }
                }
                return true;
            }

            auto words = staged.armyRecordRawWords(*freeSlot);
            if (!words.has_value()) {
                result.status = ExpressionAction3Status::army_record_unavailable;
                return false;
            }
            (*words)[0] = armyOwnerState;
            (*words)[2] = soldierCount;
            (*words)[5] = baseIndex;
            // Native Branch B does not write ARMY_DATA +0x04 before SetBattle.
            // Preserve that raw word exactly instead of forcing the Branch-A -1.
            if (!staged.restoreArmyRecordRawWords(*freeSlot, *words) ||
                !staged.baseRuntime_.setSoldierSlot(
                    baseIndex, armyOwnerState, 0) ||
                !staged.baseDispatchRuntime_.setDispatchPool(
                    baseIndex, armyOwnerState, 0)) {
                result.status =
                    ExpressionAction3Status::base_record_write_failed;
                return false;
            }
            result.allocatedArmySlots.push_back(*freeSlot);

            if (!staged.stateDataRuntime_.setTeamIndex(
                    stateIndex, newTeamIndex)) {
                result.status =
                    ExpressionAction3Status::state_team_index_unavailable;
                return false;
            }
            const auto battle = staged.handoffArmyToBattle(*freeSlot);
            if (!staged.stateDataRuntime_.setTeamIndex(
                    stateIndex, oldTeamIndex)) {
                result.status =
                    ExpressionAction3Status::state_team_index_unavailable;
                return false;
            }
            if (!battle.has_value() ||
                *battle != ArmyBattleHandoffStatus::success) {
                result.status = ExpressionAction3Status::battle_handoff_failed;
                return false;
            }
            if (!commitArmyInit(*freeSlot, eventArmyIndex)) {
                result.status =
                    ExpressionAction3Status::army_record_write_failed;
                return false;
            }
            result.battleHandoffRequests.push_back(
                BetrayBattleHandoffRequest{
                    *freeSlot, baseIndex, armyOwnerState, soldierCount
                });
            return true;
        };

        std::optional<std::int32_t> eventArmyIndex = matchArmyIndexA800;

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const std::int32_t baseIndex32 =
                static_cast<std::int32_t>(baseIndex);
            const BaseRuntimeRecord* base =
                staged.baseRuntime_.base(baseIndex32);
            if (base == nullptr) {
                result.status =
                    ExpressionAction3Status::native_map_world_snapshot_unavailable;
                return result;
            }
            if (!base->occupied()) continue;

            const std::int32_t baseOwner =
                static_cast<std::int32_t>(base->ownerStateIndex);
            if (baseOwner < -1 ||
                baseOwner >= static_cast<std::int32_t>(kStateCount)) {
                result.status =
                    ExpressionAction3Status::invalid_base_owner_state;
                return result;
            }

            // IsSallyBase is evaluated before BetrayFunc's temporary team
            // write, using the pre-transition team indexes.
            const auto& sallyFields = stagedSally.rawFields();
            if (*sallyFields.modeFlag != 0u && baseOwner != -1) {
                const std::int32_t activeState = *sallyFields.activeStateIndex;
                if (activeState >= 0) {
                    if (activeState >= static_cast<std::int32_t>(kStateCount)) {
                        result.status =
                            ExpressionAction3Status::invalid_sally_active_state;
                        return result;
                    }
                    // Keep the native IsSallyBase read order: active team,
                    // then candidate BASE_DATA owner's team.
                    const auto activeTeamBefore = teamForState(activeState);
                    const auto baseTeamBefore = teamForState(baseOwner);
                    if (!activeTeamBefore.has_value() ||
                        !baseTeamBefore.has_value()) {
                        result.status =
                            ExpressionAction3Status::state_team_index_unavailable;
                        return result;
                    }
                    const auto isSally = stagedSally.evaluateIsSallyBase(
                        baseIndex32, baseOwner, baseTeamBefore, activeTeamBefore);
                    if (!isSally.has_value()) {
                        result.status = ExpressionAction3Status::sally_state_unavailable;
                        return result;
                    }
                    if (*isSally) {
                        if (!staged.stateDataRuntime_.setTeamIndex(
                                stateIndex, newTeamIndex)) {
                            result.status =
                                ExpressionAction3Status::state_team_index_unavailable;
                            return result;
                        }
                        const auto baseTeamAfter = teamForState(baseOwner);
                        const auto activeTeamAfter = teamForState(activeState);
                        if (!baseTeamAfter.has_value() ||
                            !activeTeamAfter.has_value()) {
                            result.status =
                                ExpressionAction3Status::state_team_index_unavailable;
                            return result;
                        }
                        if (*baseTeamAfter != *activeTeamAfter) {
                            const auto provisional =
                                stagedSally.rawFields().provisionalArmyIndex;
                            if (!provisional.has_value() || *provisional < 0 ||
                                *provisional >=
                                    static_cast<std::int32_t>(kNativeArmyDataRecordCount) ||
                                staged.armyRoute(
                                    static_cast<std::size_t>(*provisional)) == nullptr) {
                                result.status =
                                    ExpressionAction3Status::provisional_sally_army_unavailable;
                                return result;
                            }
                            const ArmyRouteState* provisionalArmy =
                                staged.armyRoute(
                                    static_cast<std::size_t>(*provisional));
                            const auto oldGarrison =
                                staged.baseRuntime_.soldierSlot(
                                    baseIndex32, activeState);
                            if (provisionalArmy == nullptr ||
                                !oldGarrison.has_value()) {
                                result.status =
                                    ExpressionAction3Status::unknown_base_soldier_slot;
                                return result;
                            }
                            const std::int32_t mergedGarrison =
                                detail::addNativeInt32(
                                    *oldGarrison, provisionalArmy->soldierCount);
                            if (!staged.baseRuntime_.setSoldierSlot(
                                    baseIndex32, activeState, mergedGarrison) ||
                                !commitArmyInit(
                                    static_cast<std::size_t>(*provisional),
                                    eventArmyIndex) ||
                                !stagedSally.clearModeFlagAfterManualSend()) {
                                result.status =
                                    ExpressionAction3Status::provisional_sally_army_unavailable;
                                return result;
                            }
                            result.sallyArmyTransferred = true;
                        }
                        if (!staged.stateDataRuntime_.setTeamIndex(
                                stateIndex, oldTeamIndex)) {
                            result.status =
                                ExpressionAction3Status::state_team_index_unavailable;
                            return result;
                        }
                    }
                }
            }

            const auto* currentBase =
                staged.baseRuntime_.base(baseIndex32);
            if (currentBase == nullptr ||
                !currentBase->battleAttackerStateIndex.has_value()) {
                result.status =
                    ExpressionAction3Status::unknown_battle_attacker;
                return result;
            }
            const std::int32_t attackerState =
                *currentBase->battleAttackerStateIndex;

            if (attackerState != -1) {
                if (attackerState < 0 ||
                    attackerState >= static_cast<std::int32_t>(kStateCount)) {
                    result.status =
                        ExpressionAction3Status::unknown_battle_attacker;
                    return result;
                }
                if (baseOwner != -1) {
                    const auto ownerTeam = teamForState(baseOwner);
                    if (!ownerTeam.has_value()) {
                        result.status =
                            ExpressionAction3Status::state_team_index_unavailable;
                        return result;
                    }
                    if ((baseOwner == stateIndex ||
                         attackerState == stateIndex) &&
                        *ownerTeam == newTeamIndex) {
                        if (!staged.baseRuntime_.setBattleAttackerStateIndex(
                                baseIndex32, -1)) {
                            result.status =
                                ExpressionAction3Status::base_record_write_failed;
                            return result;
                        }
                        result.attackAnimationEraseRequests.push_back(baseIndex32);
                    }
                }

                // Existing-attacker path: migrate every positive, non-union
                // garrison slot in STATE_DATA order 0..3.
                if (!staged.stateDataRuntime_.setTeamIndex(
                        stateIndex, newTeamIndex)) {
                    result.status =
                        ExpressionAction3Status::state_team_index_unavailable;
                    return result;
                }
                if (baseOwner == -1) {
                    // Native would index STATE_DATA[-1] for a positive slot;
                    // refuse to emulate that out-of-bounds read.
                    for (std::int32_t soldierState = 0;
                         soldierState < static_cast<std::int32_t>(kStateCount);
                         ++soldierState) {
                        const auto soldiers = staged.baseRuntime_.soldierSlot(
                            baseIndex32, soldierState);
                        if (!soldiers.has_value()) {
                            result.status =
                                ExpressionAction3Status::unknown_base_soldier_slot;
                            return result;
                        }
                        if (*soldiers > 0) {
                            result.status =
                                ExpressionAction3Status::invalid_base_owner_state;
                            return result;
                        }
                    }
                } else {
                    const auto baseOwnerTeam = teamForState(baseOwner);
                    if (!baseOwnerTeam.has_value()) {
                        result.status =
                            ExpressionAction3Status::state_team_index_unavailable;
                        return result;
                    }
                    for (std::int32_t soldierState = 0;
                         soldierState < static_cast<std::int32_t>(kStateCount);
                         ++soldierState) {
                        const auto soldiers = staged.baseRuntime_.soldierSlot(
                            baseIndex32, soldierState);
                        if (!soldiers.has_value()) {
                            result.status =
                                ExpressionAction3Status::unknown_base_soldier_slot;
                            return result;
                        }
                        if (*soldiers <= 0) continue;
                        const auto soldierTeam = teamForState(soldierState);
                        if (!soldierTeam.has_value()) {
                            result.status =
                                ExpressionAction3Status::state_team_index_unavailable;
                            return result;
                        }
                        if (*soldierTeam == *baseOwnerTeam) continue;
                        if (!createRouteArmy(
                                baseIndex32, soldierState, *soldiers)) {
                            return result;
                        }
                    }
                }
                if (!staged.stateDataRuntime_.setTeamIndex(
                        stateIndex, oldTeamIndex)) {
                    result.status =
                        ExpressionAction3Status::state_team_index_unavailable;
                    return result;
                }
                continue;
            }

            // No current attacker: SetBattle path. If the base owner is the
            // changed state, only entered foreign states are considered.
            if (baseOwner == stateIndex) {
                if (!enteredStateMaskA7EC.has_value()) {
                    result.status =
                        ExpressionAction3Status::entered_state_mask_unavailable;
                    return result;
                }
                for (std::int32_t candidateState = 0;
                     candidateState < static_cast<std::int32_t>(kStateCount);
                     ++candidateState) {
                    if (candidateState == stateIndex ||
                        ((*enteredStateMaskA7EC &
                          (std::uint32_t{1} <<
                           static_cast<std::uint32_t>(candidateState))) == 0u)) {
                        continue;
                    }
                    const auto candidateTeam = teamForState(candidateState);
                    const auto soldiers = staged.baseRuntime_.soldierSlot(
                        baseIndex32, candidateState);
                    if (!candidateTeam.has_value() || !soldiers.has_value()) {
                        result.status =
                            ExpressionAction3Status::unknown_base_soldier_slot;
                        return result;
                    }
                    if (*candidateTeam == newTeamIndex || *soldiers <= 0) continue;
                    if (!createBattleArmy(
                            baseIndex32, candidateState, *soldiers,
                            eventArmyIndex)) {
                        return result;
                    }
                }
            } else {
                const auto soldiers =
                    staged.baseRuntime_.soldierSlot(baseIndex32, stateIndex);
                if (!soldiers.has_value()) {
                    result.status =
                        ExpressionAction3Status::unknown_base_soldier_slot;
                    return result;
                }
                if (*soldiers > 0 &&
                    !createBattleArmy(
                        baseIndex32, stateIndex, *soldiers,
                        eventArmyIndex)) {
                    return result;
                }
            }
        }

        // This is the outer expressionScript selector's final store. The
        // helper above always restores the original +0x00 after temporary
        // BetrayFunc writes, and only this final assignment persists newTeam.
        if (!staged.stateDataRuntime_.setTeamIndex(
                stateIndex, newTeamIndex)) {
            result.status = ExpressionAction3Status::state_team_index_unavailable;
            return result;
        }

        *this = std::move(staged);
        sallyMode = stagedSally;
        result.matchArmyIndexA800After = eventArmyIndex;
        result.status = ExpressionAction3Status::success;
        return result;
    }

    [[nodiscard]] bool hasNativeStateDataSnapshot() const noexcept {
        return stateDataRuntime_.hasNativeRecordSnapshot();
    }

    // Restore the exact 160-word STATE_DATA suspend segment. The packed rows
    // are 40 words each, not raw 0xAC records. In particular, +0x64[8]
    // occupies packed words 22..29; keep the separate StateBaseTypeCounters
    // owner synchronized without fabricating the omitted +0x18..+0x20 words.
    [[nodiscard]] StateDataRuntimeStatus restoreSuspendStateDataBlock(
        const std::int32_t* words,
        std::size_t wordCount) noexcept {
        if (words == nullptr ||
            wordCount != kStateDataSuspendBlockWordCount) {
            return StateDataRuntimeStatus::invalid_suspend_record;
        }

        MapRouteRuntime staged = *this;
        const StateDataRuntimeStatus status =
            staged.stateDataRuntime_.restoreSuspendBlockFromWords(
                words, wordCount);
        if (status != StateDataRuntimeStatus::success) return status;

        for (std::size_t stateIndex = 0;
             stateIndex < kStateCount; ++stateIndex) {
            for (std::size_t counter = 0;
                 counter < kStateBaseTypeCounterCount; ++counter) {
                const auto value =
                    staged.stateDataRuntime_.suspendRecordValueAtNativeOffset(
                        static_cast<std::int32_t>(stateIndex),
                        state_data_native_snapshot_detail::kBaseTypeCountersOffset
                            + counter * sizeof(std::int32_t));
                if (!value.has_value() ||
                    !staged.stateBaseTypeCounters_.setValue(
                        static_cast<std::int32_t>(stateIndex),
                        static_cast<std::int32_t>(counter), *value)) {
                    return StateDataRuntimeStatus::invalid_suspend_record;
                }
            }
        }

        *this = std::move(staged);
        return StateDataRuntimeStatus::success;
    }

    // Import all four complete 0xAC STATE_DATA records. The eight base-type
    // counters at +0x64..+0x83 are owned by StateBaseTypeCounters and are
    // synchronized from the same raw image. This full in-memory format is
    // independent of the 40-word suspend-vector codec.
    [[nodiscard]] NativeStateDataSnapshotStatus restoreNativeStateDataSnapshot(
        const NativeStateDataSnapshot& snapshot) noexcept {
        MapRouteRuntime staged = *this;
        if (!staged.stateDataRuntime_.restoreNativeRecordSnapshot(snapshot)) {
            return NativeStateDataSnapshotStatus::state_data_projection_failed;
        }

        using namespace state_data_native_snapshot_detail;
        for (std::size_t state = 0; state < kStateCount; ++state) {
            for (std::size_t counter = 0;
                 counter < kStateBaseTypeCounterCount; ++counter) {
                const std::int32_t value = readInt32LE(
                    snapshot[state],
                    kBaseTypeCountersOffset + counter * sizeof(std::int32_t));
                if (!staged.stateBaseTypeCounters_.setValue(
                        static_cast<std::int32_t>(state),
                        static_cast<std::int32_t>(counter), value)) {
                    return NativeStateDataSnapshotStatus::state_data_projection_failed;
                }
            }
        }

        *this = std::move(staged);
        return NativeStateDataSnapshotStatus::success;
    }

    // Export starts from the original four raw records, overlays StateDataRuntime
    // scalar/effect projections and then overlays the eight state-owned base
    // type counters. All AI, inventory, unused effect, item-use and unknown
    // words remain byte-identical.
    [[nodiscard]] bool copyNativeStateDataSnapshot(
        NativeStateDataSnapshot& output) const noexcept {
        using namespace state_data_native_snapshot_detail;
        NativeStateDataSnapshot staged{};
        if (!stateDataRuntime_.copyNativeRecordSnapshot(staged)) return false;

        for (std::size_t state = 0; state < kStateCount; ++state) {
            for (std::size_t counter = 0;
                 counter < kStateBaseTypeCounterCount; ++counter) {
                const auto value = stateBaseTypeCounters_.value(
                    static_cast<std::int32_t>(state),
                    static_cast<std::int32_t>(counter));
                if (!value.has_value()) return false;
                writeInt32LE(staged[state],
                    kBaseTypeCountersOffset + counter * sizeof(std::int32_t),
                    *value);
            }
        }

        output = staged;
        return true;
    }

    // Import all 100 native BASE_DATA records. Only fields already represented
    // by the portable model are decoded; all other bytes remain in the backing
    // image. Static links/rules/item-drop projections are refreshed from this
    // image so the runtime uses the same data it will later export.
    [[nodiscard]] NativeBaseDataSnapshotStatus restoreNativeBaseDataSnapshot(
        const CompleteNativeBaseDataSnapshot& snapshot) noexcept
    {
        using namespace base_data_native_snapshot_detail;
        MapRouteRuntime staged = *this;

        // Validate every narrowed projection before mutating the staged copy.
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const NativeBaseDataRecord& raw = snapshot[baseIndex];
            for (std::size_t direction = 0;
                 direction < kDirectionReservationCount; ++direction) {
                const std::int32_t neighbor = readInt32LE(
                    raw, kNeighborLinksOffset + direction * sizeof(std::int32_t));
                if (neighbor < -1 ||
                    neighbor >= static_cast<std::int32_t>(kBaseCount)) {
                    return NativeBaseDataSnapshotStatus::invalid_neighbor_index;
                }
                const std::int32_t rule = readInt32LE(
                    raw, kPassabilityRulesOffset + direction * sizeof(std::int32_t));
                if (rule < 0 || rule > 3) {
                    return NativeBaseDataSnapshotStatus::invalid_passability_rule;
                }
            }
            for (std::size_t drop = 0; drop < 3; ++drop) {
                const std::int32_t code = readInt32LE(
                    raw, kItemDropCodesOffset + drop * sizeof(std::int32_t));
                if (code < -128 || code > 127) {
                    return NativeBaseDataSnapshotStatus::invalid_item_drop_code;
                }
                const std::int32_t threshold = readInt32LE(
                    raw, kItemDropThresholdsOffset + drop * sizeof(std::int32_t));
                if (threshold < 0 || threshold > 255) {
                    return NativeBaseDataSnapshotStatus::invalid_item_drop_threshold;
                }
            }
        }

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const NativeBaseDataRecord& raw = snapshot[baseIndex];
            BaseRuntimeRecord projection{};
            projection.baseTypeIndex = readSignedByte(raw, kTypeIndexOffset);
            projection.ownerStateIndex = readSignedByte(raw, kOwnerStateIndexOffset);
            for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
                projection.soldierCounts[slot] = readInt32LE(
                    raw, kSoldierCountsOffset + slot * sizeof(std::int32_t));
            }
            projection.battleAttackerStateIndex =
                readInt32LE(raw, kBattleAttackerStateOffset);
            projection.rawBattleWord20 =
                readInt32LE(raw, kRawBattleWordOffset);
            projection.turnEndCounter24 =
                readInt32LE(raw, kTurnEndCounterOffset);
            projection.cannonTargetIndex28 =
                readInt32LE(raw, kCannonTargetOffset);
            projection.shieldDuration30 =
                readInt32LE(raw, kShieldDurationOffset);
            projection.nativePosition84_88 = BaseNativePosition{
                readInt32LE(raw, kMatrixColumnOffset),
                readInt32LE(raw, kMatrixRowOffset),
                readFloat32LE(raw, kWorldXOffset),
                readFloat32LE(raw, kWorldYOffset)
            };
            if (!staged.baseRuntime_.restoreNativeRecord(
                    static_cast<std::int32_t>(baseIndex), projection)) {
                return NativeBaseDataSnapshotStatus::sorted_base_refresh_failed;
            }

            resources::BaseDataSeed& seed = staged.map_.bases[baseIndex];
            seed.baseTypeIndex = projection.baseTypeIndex;
            seed.ownerStateIndex = projection.ownerStateIndex;
            for (std::size_t direction = 0;
                 direction < kDirectionReservationCount; ++direction) {
                seed.neighborBaseIndices[direction] = static_cast<std::int8_t>(
                    readInt32LE(raw,
                        kNeighborLinksOffset + direction * sizeof(std::int32_t)));
                seed.passabilityRules[direction] = static_cast<std::uint8_t>(
                    readInt32LE(raw,
                        kPassabilityRulesOffset + direction * sizeof(std::int32_t)));
            }
            for (std::size_t drop = 0; drop < 3; ++drop) {
                seed.itemDrops[drop].rewardCode = static_cast<std::int8_t>(
                    readInt32LE(raw,
                        kItemDropCodesOffset + drop * sizeof(std::int32_t)));
                seed.itemDrops[drop].threshold = static_cast<std::uint8_t>(
                    readInt32LE(raw,
                        kItemDropThresholdsOffset + drop * sizeof(std::int32_t)));
            }

            for (std::size_t direction = 0;
                 direction < kDirectionReservationCount; ++direction) {
                const std::uint32_t mask = readUInt32LE(
                    raw, kDirectionReservationMasksOffset
                        + direction * sizeof(std::uint32_t));
                auto masks = staged.reservations_[baseIndex].rawMasks();
                masks[direction] = mask;
                staged.reservations_[baseIndex].restoreRawMasks(masks);
            }

            for (std::size_t slot = 0; slot < kBaseDispatchSlotCount; ++slot) {
                const std::int32_t dispatchPool = readInt32LE(
                    raw, kDispatchPoolOffset + slot * sizeof(std::int32_t));
                const std::int32_t pending = readInt32LE(
                    raw, kPendingSendOffset + slot * sizeof(std::int32_t));
                if (!staged.baseDispatchRuntime_.setDispatchPool(
                        static_cast<std::int32_t>(baseIndex),
                        static_cast<std::int32_t>(slot), dispatchPool)
                    || !staged.baseDispatchRuntime_.setPendingSendAmount(
                        static_cast<std::int32_t>(baseIndex),
                        static_cast<std::int32_t>(slot), pending)) {
                    return NativeBaseDataSnapshotStatus::sorted_base_refresh_failed;
                }
            }
        }

        // When no full STATE_DATA raw image has been imported, BASE_DATA
        // supplies the constructor/map-load type counts. If a complete live
        // STATE_DATA image already exists, preserve its own +0x64 words.
        if (!staged.stateDataRuntime_.hasNativeRecordSnapshot() &&
            !staged.stateDataRuntime_.hasCompleteSuspendRecordSet()) {
            staged.stateBaseTypeCounters_ = StateBaseTypeCounters(staged.map_);
        }
        if (staged.sortedBaseData_.update(staged.baseRuntime_) !=
            SortedBaseDataUpdateStatus::success) {
            return NativeBaseDataSnapshotStatus::sorted_base_refresh_failed;
        }

        staged.nativeBaseDataSnapshot_ = snapshot;
        staged.nativeBaseDataSnapshotAvailable_ = true;
        *this = std::move(staged);
        return NativeBaseDataSnapshotStatus::success;
    }

    // Export begins with the untouched raw image, then overlays every field
    // owned by BaseRuntimeState, MapState's decoded static BASE_DATA projection,
    // the four reservation masks, and BaseDispatchRuntime's ten amount words.
    // Unknown/padding bytes are never synthesized or cleared.
    [[nodiscard]] bool copyNativeBaseDataSnapshot(
        CompleteNativeBaseDataSnapshot& output) const noexcept
    {
        using namespace base_data_native_snapshot_detail;
        if (!nativeBaseDataSnapshotAvailable_) return false;
        CompleteNativeBaseDataSnapshot staged = nativeBaseDataSnapshot_;

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* projection =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (projection == nullptr ||
                !projection->turnEndCounter24.has_value() ||
                !projection->shieldDuration30.has_value() ||
                !projection->cannonTargetIndex28.has_value() ||
                !projection->battleAttackerStateIndex.has_value() ||
                !projection->rawBattleWord20.has_value() ||
                !projection->nativePosition84_88.has_value()) {
                return false;
            }

            NativeBaseDataRecord& raw = staged[baseIndex];
            writeSignedByte(raw, kTypeIndexOffset, projection->baseTypeIndex);
            writeSignedByte(raw, kOwnerStateIndexOffset, projection->ownerStateIndex);
            for (std::size_t slot = 0; slot < kBaseSoldierSlotCount; ++slot) {
                writeInt32LE(raw,
                    kSoldierCountsOffset + slot * sizeof(std::int32_t),
                    projection->soldierCounts[slot]);
            }
            writeInt32LE(raw, kBattleAttackerStateOffset,
                         *projection->battleAttackerStateIndex);
            writeInt32LE(raw, kRawBattleWordOffset, *projection->rawBattleWord20);
            writeInt32LE(raw, kTurnEndCounterOffset, *projection->turnEndCounter24);
            writeInt32LE(raw, kCannonTargetOffset, *projection->cannonTargetIndex28);
            writeInt32LE(raw, kShieldDurationOffset, *projection->shieldDuration30);

            const resources::BaseDataSeed& seed = map_.bases[baseIndex];
            for (std::size_t direction = 0;
                 direction < kDirectionReservationCount; ++direction) {
                writeInt32LE(raw,
                    kNeighborLinksOffset + direction * sizeof(std::int32_t),
                    seed.neighborBaseIndices[direction]);
                writeInt32LE(raw,
                    kPassabilityRulesOffset + direction * sizeof(std::int32_t),
                    seed.passabilityRules[direction]);
                writeUInt32LE(raw,
                    kDirectionReservationMasksOffset
                        + direction * sizeof(std::uint32_t),
                    reservations_[baseIndex].rawMasks()[direction]);
            }
            for (std::size_t drop = 0; drop < 3; ++drop) {
                writeInt32LE(raw,
                    kItemDropCodesOffset + drop * sizeof(std::int32_t),
                    seed.itemDrops[drop].rewardCode);
                writeInt32LE(raw,
                    kItemDropThresholdsOffset + drop * sizeof(std::int32_t),
                    seed.itemDrops[drop].threshold);
            }

            const auto* dispatch = baseDispatchRuntime_.base(
                static_cast<std::int32_t>(baseIndex));
            if (dispatch == nullptr) return false;
            for (std::size_t slot = 0; slot < kBaseDispatchSlotCount; ++slot) {
                writeInt32LE(raw,
                    kDispatchPoolOffset + slot * sizeof(std::int32_t),
                    dispatch->dispatchPool[slot]);
                writeInt32LE(raw,
                    kPendingSendOffset + slot * sizeof(std::int32_t),
                    dispatch->pendingSendAmount[slot]);
            }
        }

        output = staged;
        return true;
    }

    // Import the three caller-supplied native tables as one transaction.
    // STATE_DATA is restored before BASE_DATA so its +0x64 type counters remain
    // authoritative when the BASE_DATA import rebuilds other map projections.
    // No Game globals, Script bytes or presentation objects are implied here.
    [[nodiscard]] NativeMapWorldSnapshotResult restoreNativeMapWorldSnapshot(
        const NativeMapWorldSnapshot& snapshot) noexcept
    {
        NativeMapWorldSnapshotResult result{};
        if (armyRoutes_.size() != kNativeArmyDataRecordCount) {
            result.status = NativeMapWorldSnapshotStatus::army_table_size_mismatch;
            return result;
        }

        MapRouteRuntime staged = *this;
        result.stateDataStatus =
            staged.restoreNativeStateDataSnapshot(snapshot.stateData);
        if (result.stateDataStatus != NativeStateDataSnapshotStatus::success) {
            result.status = NativeMapWorldSnapshotStatus::state_data_restore_failed;
            return result;
        }

        result.baseDataStatus =
            staged.restoreNativeBaseDataSnapshot(snapshot.baseData);
        if (result.baseDataStatus != NativeBaseDataSnapshotStatus::success) {
            result.status = NativeMapWorldSnapshotStatus::base_data_restore_failed;
            return result;
        }

        if (!staged.restoreNativeArmyDataSnapshot(snapshot.armyData)) {
            result.status = NativeMapWorldSnapshotStatus::army_data_restore_failed;
            return result;
        }

        *this = std::move(staged);
        result.status = NativeMapWorldSnapshotStatus::success;
        return result;
    }

    // Copy commits the caller's output only when all three complete raw
    // tables are available. Each component copy itself preserves opaque words.
    [[nodiscard]] NativeMapWorldSnapshotResult copyNativeMapWorldSnapshot(
        NativeMapWorldSnapshot& output) const noexcept
    {
        NativeMapWorldSnapshotResult result{};
        NativeMapWorldSnapshot staged{};

        if (!copyNativeStateDataSnapshot(staged.stateData)) {
            result.status =
                NativeMapWorldSnapshotStatus::state_data_snapshot_unavailable;
            return result;
        }
        if (!copyNativeBaseDataSnapshot(staged.baseData)) {
            result.status =
                NativeMapWorldSnapshotStatus::base_data_snapshot_unavailable;
            return result;
        }
        if (!copyNativeArmyDataSnapshot(staged.armyData)) {
            result.status =
                NativeMapWorldSnapshotStatus::army_data_snapshot_unavailable;
            return result;
        }

        output = std::move(staged);
        result.status = NativeMapWorldSnapshotStatus::success;
        return result;
    }

    // Import/export the complete native ARMY_DATA[0..29] table. Unlike
    // configureArmySlot(), this lossless path accepts neutral/empty owner -1
    // records and preserves all fourteen raw words in each native row.
    [[nodiscard]] bool restoreNativeArmyDataSnapshot(
        const NativeArmyDataSnapshot& snapshot) noexcept
    {
        if (armyRoutes_.size() != kNativeArmyDataRecordCount) return false;

        std::array<ArmyRouteState, kNativeArmyDataRecordCount> staged{};
        for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
            staged[slot].restoreRawWords(snapshot[slot]);
        }
        for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
            armyRoutes_[slot] = staged[slot];
        }
        return true;
    }

    // Output remains untouched unless all thirty native rows are configured.
    [[nodiscard]] bool copyNativeArmyDataSnapshot(
        NativeArmyDataSnapshot& output) const noexcept
    {
        if (armyRoutes_.size() != kNativeArmyDataRecordCount) return false;

        NativeArmyDataSnapshot staged{};
        for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
            if (!armyRoutes_[slot].has_value()) return false;
            staged[slot] = armyRoutes_[slot]->rawWords();
        }
        output = staged;
        return true;
    }

    [[nodiscard]] bool hasCompleteNativeArmyDataSnapshot() const noexcept
    {
        if (armyRoutes_.size() != kNativeArmyDataRecordCount) return false;
        for (const auto& route : armyRoutes_) {
            if (!route.has_value()) return false;
        }
        return true;
    }

    
    // Derive the AddSoldier GetSoldier view from the same owned ARMY_DATA
    // rows used by movement/ArmyInit. Never accept a second caller-owned copy:
    // this keeps each +0x00 owner/+0x08 count pair coherent with the raw table.
    [[nodiscard]] bool copyAddSoldierArmySnapshot(
        std::array<AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount>& output,
        std::optional<std::size_t>* firstMissingSlot = nullptr) const noexcept
    {
        if (firstMissingSlot != nullptr) firstMissingSlot->reset();
        if (armyRoutes_.size() != kNativeArmyDataRecordCount) {
            if (firstMissingSlot != nullptr &&
                armyRoutes_.size() < kNativeArmyDataRecordCount) {
                *firstMissingSlot = armyRoutes_.size();
            }
            return false;
        }

        std::array<AddSoldierArmyRecordSnapshot,kAddSoldierArmyRecordCount> staged{};
        for (std::size_t slot = 0; slot < kNativeArmyDataRecordCount; ++slot) {
            if (!armyRoutes_[slot].has_value()) {
                if (firstMissingSlot != nullptr) *firstMissingSlot = slot;
                return false;
            }
            const ArmyRouteState& army = *armyRoutes_[slot];
            staged[slot].known = true;
            staged[slot].ownerStateIndex = army.ownerStateIndex;
            staged[slot].soldierCount = army.soldierCount;
        }
        output = staged;
        return true;
    }

    // Imports only the ARMY_DATA owner/source fields used by route reservation.
    // A slot can be configured once; callers must not overwrite an active route.
    [[nodiscard]] bool configureArmySlot(
        std::size_t armySlot,
        std::int32_t ownerStateIndex,
        std::int32_t sourceBaseIndex) noexcept
    {
        if (armySlot >= armyRoutes_.size() ||
            ownerStateIndex < 0 ||
            ownerStateIndex >= static_cast<std::int32_t>(kReservationOwnerCount) ||
            sourceBaseIndex < -1 ||
            sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount) ||
            armyRoutes_[armySlot].has_value()) {
            return false;
        }

        ArmyRouteState route{};
        route.ownerStateIndex = ownerStateIndex;
        route.sourceBaseIndex = sourceBaseIndex;
        armyRoutes_[armySlot] = route;
        return true;
    }

    [[nodiscard]] const ArmyRouteState* armyRoute(
        std::size_t armySlot) const noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return nullptr;
        }
        return &*armyRoutes_[armySlot];
    }

    // GetArmyPoint(row) using this runtime's native BASE_DATA positions and
    // ARMY_DATA route/progress words. The common Game +0x08/+0x0C translation
    // is omitted so points share the same map-local coordinate space as
    // baseNativePosition(), which is the coordinate space used by the SDL view.
    [[nodiscard]] NativeArmyPointResult nativeArmyPoint(
        std::size_t armySlot) const noexcept
    {
        const ArmyRouteState* army = armyRoute(armySlot);
        if (army == nullptr) {
            NativeArmyPointResult result{};
            result.status = NativeArmyPathStatus::invalid_source_base;
            return result;
        }

        const auto source = baseNativePosition(army->sourceBaseIndex);
        if (!source.has_value()) {
            NativeArmyPointResult result{};
            result.status = NativeArmyPathStatus::invalid_source_base;
            return result;
        }
        const ArmyPathBasePoint sourcePoint{
            source->worldX84, source->worldY88};

        // GetArmyPoint calls GetArmyPath before touching +0x14/+0x18 only
        // when progress has entered the road/target segments. A stationary
        // row (negative +0x1C) follows the source-exit path and returns its
        // source-base center even though destination +0x14 remains -1.
        if (army->movementProgress.rawValue() <
            army->movementProgress.segmentSpan()) {
            return calculateNativeArmyPoint(*army, sourcePoint, sourcePoint);
        }

        const auto target = baseNativePosition(army->nextBaseIndex);
        if (!target.has_value()) {
            NativeArmyPointResult result{};
            result.status = NativeArmyPathStatus::invalid_target_base;
            return result;
        }

        return calculateNativeArmyPoint(
            *army, sourcePoint,
            ArmyPathBasePoint{target->worldX84, target->worldY88});
    }

    [[nodiscard]] std::optional<ArmyRouteState::RawWords> armyRecordRawWords(
        std::size_t armySlot) const noexcept
    {
        const ArmyRouteState* route = armyRoute(armySlot);
        if (route == nullptr) return std::nullopt;
        return route->rawWords();
    }

    [[nodiscard]] bool restoreArmyRecordRawWords(
        std::size_t armySlot,
        const ArmyRouteState::RawWords& words) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->restoreRawWords(words);
        return true;
    }

    // Native ArmyInit is a partial reset: only +0x00/+0x04/+0x08 change.
    // Trailing route/progress/event/visual words are intentionally preserved.
    // The separate Game +0xA800 match-clear is not modeled by MapRouteRuntime.
    [[nodiscard]] bool applyArmyInitPartialReset(
        std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->applyArmyInitPartialReset();
        return true;
    }

    [[nodiscard]] bool setArmyChainIndex(
        std::size_t armySlot, std::int32_t chainIndex) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->setChainIndex(chainIndex);
        return true;
    }

    [[nodiscard]] bool setArmyEventValue(
        std::size_t armySlot, std::int32_t value) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->setArmyEvent(value);
        return true;
    }

    [[nodiscard]] std::optional<std::int32_t> armyEventValue(
        std::size_t armySlot) const noexcept
    {
        const ArmyRouteState* route = armyRoute(armySlot);
        if (route == nullptr) return std::nullopt;
        return route->getArmyEvent();
    }

    [[nodiscard]] bool setArmyMovementVisualState(
        std::size_t armySlot, std::int32_t value) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        return armyRoutes_[armySlot]->setMovementVisualState(value);
    }

    [[nodiscard]] const ArmyMovementProgress* armyMovementProgress(
        std::size_t armySlot) const noexcept
    {
        const ArmyRouteState* route = armyRoute(armySlot);
        return route == nullptr ? nullptr : &route->movementProgress;
    }

    [[nodiscard]] std::optional<ArmyProgressUpdateResult>
    applyArmyProgressCandidate(
        std::size_t armySlot,
        std::int32_t computedCandidate,
        std::int32_t holdTimer) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return armyRoutes_[armySlot]->movementProgress.applyBattleFuncCandidate(
            computedCandidate, holdTimer);
    }

    [[nodiscard]] bool setArmyRouteThresholds(
        std::size_t armySlot,
        std::int32_t progressLimit,
        std::int32_t segmentSpan) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->movementProgress.setRouteThresholds(
            progressLimit, segmentSpan);
        return true;
    }

    [[nodiscard]] bool restoreArmyMovementRawValues(
        std::size_t armySlot,
        std::int32_t rawProgress,
        std::int32_t rawProgressLimit,
        std::int32_t rawSegmentSpan) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return false;
        }
        armyRoutes_[armySlot]->movementProgress.restoreRawValues(
            rawProgress, rawProgressLimit, rawSegmentSpan);
        return true;
    }

    // Returns nullopt only when the army slot is out of range or unconfigured.
    // A present result carries the detailed route-validation status.
    [[nodiscard]] std::optional<ArmyRouteReservationResult> issueRouteSegment(
        std::size_t armySlot,
        std::int32_t direction) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return reserveArmyRouteSegment(
            map_, reservations_, *armyRoutes_[armySlot], direction);
    }

    // Explicit SetArmyMove(..., reserve=false) projection. It performs the
    // common army-record setup but leaves all reservation words untouched.
    [[nodiscard]] std::optional<ArmyRouteReservationResult>
    startUnreservedRouteSegment(
        std::size_t armySlot,
        std::int32_t direction) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return startArmyRouteSegmentWithoutReservation(
            map_, *armyRoutes_[armySlot], direction);
    }

    // Caller-selected hostile SetBattle handoff. The caller first releases
    // the source route with completeRouteSegment(), then chooses this path
    // instead of merge/relay. This stores target battle fields and dispatch
    // accounting only; animation and ArmyInit remain separate.
    [[nodiscard]] std::optional<ArmyBattleHandoffStatus>
    handoffArmyToBattle(std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        const ArmyRouteState& army = *armyRoutes_[armySlot];
        if (army.nextBaseIndex < 0 ||
            army.nextBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return ArmyBattleHandoffStatus::invalid_target_base;
        }
        if (army.ownerStateIndex < 0 ||
            army.ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return ArmyBattleHandoffStatus::invalid_owner_state;
        }

        const BaseRuntimeRecord* target = baseRuntime_.base(army.nextBaseIndex);
        if (target == nullptr) {
            return ArmyBattleHandoffStatus::invalid_target_base;
        }
        if (target->ownerStateIndex == army.ownerStateIndex) {
            return ArmyBattleHandoffStatus::same_owner_no_battle;
        }

        const auto oldDispatchPool = baseDispatchRuntime_.dispatchPool(
            army.nextBaseIndex, army.ownerStateIndex);
        if (!oldDispatchPool.has_value()) {
            return ArmyBattleHandoffStatus::invalid_target_base;
        }
        const std::int32_t newDispatchPool = detail::subtractNativeInt32(
            *oldDispatchPool, army.soldierCount);

        // All indices have been checked. These record writes are infallible
        // for the validated target and state.
        const bool markerWritten = baseRuntime_.setBattleHandoffFields(
            army.nextBaseIndex, army.ownerStateIndex);
        const bool soldierWritten = baseRuntime_.setSoldierSlot(
            army.nextBaseIndex, army.ownerStateIndex, army.soldierCount);
        const bool poolWritten = baseDispatchRuntime_.setDispatchPool(
            army.nextBaseIndex, army.ownerStateIndex, newDispatchPool);
        return markerWritten && soldierWritten && poolWritten
            ? ArmyBattleHandoffStatus::success
            : ArmyBattleHandoffStatus::invalid_target_base;
    }

    // Sally-only SetBaseUser branch, called after the common ownership write.
    // previousOwnerStateIndex is the pre-transition BASE_DATA owner; team inputs
    // describe the post-write base owner and the active state respectively.
    // Unlike ArmyArrival, the provisional Sally row has not reserved a route here.
    // The native order is: write ARMY_DATA +0x14, call SetBattle, clear +0xA698.
    [[nodiscard]] SallyBaseBattleHandoffStatus
    handoffSallySelectedBaseToBattle(
        std::int32_t changedBaseIndex,
        std::int32_t previousOwnerStateIndex,
        std::int32_t baseOwnerTeamIndex,
        std::int32_t activeStateTeamIndex,
        SallyModeRuntimeState& sallyMode) noexcept
    {
        if (previousOwnerStateIndex == -1) {
            return SallyBaseBattleHandoffStatus::no_previous_owner;
        }
        if (previousOwnerStateIndex < 0 ||
            previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return SallyBaseBattleHandoffStatus::invalid_previous_owner_state;
        }
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return SallyBaseBattleHandoffStatus::invalid_target_base;
        }

        const BaseRuntimeRecord* target = baseRuntime_.base(changedBaseIndex);
        if (target == nullptr || !target->occupied()) {
            return SallyBaseBattleHandoffStatus::invalid_target_base;
        }
        if (target->ownerStateIndex == -1) {
            return SallyBaseBattleHandoffStatus::not_sally_selected_base;
        }
        if (target->ownerStateIndex < 0 ||
            target->ownerStateIndex >= static_cast<std::int8_t>(kStateCount)) {
            return SallyBaseBattleHandoffStatus::invalid_base_owner_state;
        }

        const auto modeFlag = sallyMode.rawFields().modeFlag;
        if (!modeFlag.has_value()) {
            return SallyBaseBattleHandoffStatus::sally_mode_flag_unknown;
        }
        if (*modeFlag == 0) {
            return SallyBaseBattleHandoffStatus::sally_mode_inactive;
        }

        const auto activeStateIndex = sallyMode.rawFields().activeStateIndex;
        if (!activeStateIndex.has_value() ||
            *activeStateIndex < 0 ||
            *activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return SallyBaseBattleHandoffStatus::invalid_active_state;
        }
        const auto isSally = sallyMode.evaluateIsSallyBase(
            changedBaseIndex,
            target->ownerStateIndex,
            baseOwnerTeamIndex,
            activeStateTeamIndex);
        if (!isSally.has_value()) {
            return SallyBaseBattleHandoffStatus::sally_selected_base_unknown;
        }
        if (!*isSally) {
            return SallyBaseBattleHandoffStatus::not_sally_selected_base;
        }

        const auto provisionalIndex = sallyMode.rawFields().provisionalArmyIndex;
        if (!provisionalIndex.has_value()) {
            return SallyBaseBattleHandoffStatus::provisional_army_unknown;
        }
        if (*provisionalIndex < 0 ||
            static_cast<std::size_t>(*provisionalIndex) >= armyRoutes_.size()) {
            return SallyBaseBattleHandoffStatus::invalid_provisional_army;
        }
        const std::size_t armySlot = static_cast<std::size_t>(*provisionalIndex);
        if (!armyRoutes_[armySlot].has_value()) {
            return SallyBaseBattleHandoffStatus::invalid_provisional_army;
        }
        if (armyRoutes_[armySlot]->ownerStateIndex < 0 ||
            armyRoutes_[armySlot]->ownerStateIndex >=
                static_cast<std::int32_t>(kStateCount)) {
            return SallyBaseBattleHandoffStatus::invalid_army_owner_state;
        }

        // SetBaseUser writes this destination before calling SetBattle. Keep
        // that write even when SetBattle's own same-owner check declines battle.
        armyRoutes_[armySlot]->nextBaseIndex = changedBaseIndex;
        const auto battle = handoffArmyToBattle(armySlot);
        if (!battle.has_value()) {
            return SallyBaseBattleHandoffStatus::invalid_provisional_army;
        }
        if (*battle == ArmyBattleHandoffStatus::invalid_target_base) {
            return SallyBaseBattleHandoffStatus::invalid_target_base;
        }
        if (*battle == ArmyBattleHandoffStatus::invalid_owner_state) {
            return SallyBaseBattleHandoffStatus::invalid_army_owner_state;
        }

        // Native SetBaseUser clears the Sally byte after SetBattle, including
        // the SetBattle same-owner/no-battle return. +0xABB8 is not reset here.
        if (!sallyMode.clearModeFlagAfterManualSend()) {
            return SallyBaseBattleHandoffStatus::sally_mode_clear_failed;
        }
        return *battle == ArmyBattleHandoffStatus::success
            ? SallyBaseBattleHandoffStatus::success
            : SallyBaseBattleHandoffStatus::same_owner_no_battle;
    }

    // Complete ordered SetBaseUser ownership transfer including the Sally branch.
    // The native sequence is: per-base reset, new-owner counter increment,
    // BASE_DATA owner write, Sally handoff/clear, then old-owner counter decrement.
    [[nodiscard]] BaseOwnershipTransitionResult setBaseUserOwnerTransitionWithSally(
        std::int32_t baseIndex,
        std::int32_t newOwnerStateIndex,
        std::int32_t baseOwnerTeamIndex,
        std::int32_t activeStateTeamIndex,
        SallyModeRuntimeState& sallyMode) noexcept
    {
        BaseOwnershipTransitionResult result{};
        PreparedBaseOwnershipTransition prepared{};
        result.status = beginBaseUserOwnerTransition(
            baseIndex, newOwnerStateIndex, prepared);
        if (result.status != BaseOwnershipTransitionStatus::success) return result;

        if (prepared.previousOwnerStateIndex != -1) {
            result.sallyHandoffStatus = handoffSallySelectedBaseToBattle(
                prepared.baseIndex,
                prepared.previousOwnerStateIndex,
                baseOwnerTeamIndex,
                activeStateTeamIndex,
                sallyMode);
        }
        // Even a declined Sally guard is followed by the old-owner debit.
        finishBaseUserOwnerTransition(prepared);
        return result;
    }

    // Pre-owner-write Cannon cleanup from native SetBaseUser. teamIndexByState
    // supplies STATE_DATA[state] +0x00 for all four states; +0x28 is optional
    // because MapState does not initialize this runtime target word.
    //
    // Pass 1: when new owner is non-neutral, clear every type-4 Cannon target
    // that equals changedBase if that Cannon's owner is on the new owner's team.
    // Pass 2: when changedBase itself is type 4, clear its target if that
    // target base has a real owner on the new owner's team.
    //
    // Validate all relevant owners, teams and target indices before writing,
    // so malformed portable inputs cannot leave a partial cleanup.
    [[nodiscard]] SetBaseUserCannonCleanupResult
    applySetBaseUserCannonTargetCleanup(
        std::int32_t changedBaseIndex,
        std::int32_t newOwnerStateIndex,
        const std::array<std::int32_t,kStateCount>& teamIndexByState) noexcept
    {
        SetBaseUserCannonCleanupResult result{};
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status = SetBaseUserCannonCleanupStatus::invalid_changed_base;
            return result;
        }
        const BaseRuntimeRecord* changedBase = baseRuntime_.base(changedBaseIndex);
        if (changedBase == nullptr || !changedBase->occupied()) {
            result.status = SetBaseUserCannonCleanupStatus::unoccupied_changed_base;
            return result;
        }
        if (newOwnerStateIndex != -1 &&
            (newOwnerStateIndex < 0 ||
             newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount))) {
            result.status = SetBaseUserCannonCleanupStatus::invalid_new_owner_state;
            return result;
        }

        const auto validTeam = [&](std::int32_t stateIndex) noexcept {
            const std::int32_t team = teamIndexByState[
                static_cast<std::size_t>(stateIndex)];
            return team >= 0 && team < static_cast<std::int32_t>(kStateCount);
        };

        // Preflight pass 1: validate each type-4 Cannon which targets this base.
        if (newOwnerStateIndex != -1) {
            if (!validTeam(newOwnerStateIndex)) {
                result.status = SetBaseUserCannonCleanupStatus::invalid_team_index;
                return result;
            }
            for (std::size_t index = 0; index < kBaseCount; ++index) {
                const BaseRuntimeRecord* cannon =
                    baseRuntime_.base(static_cast<std::int32_t>(index));
                if (cannon == nullptr || !cannon->occupied() ||
                    cannon->baseTypeIndex != 4 ||
                    !cannon->cannonTargetIndex28.has_value() ||
                    *cannon->cannonTargetIndex28 != changedBaseIndex ||
                    cannon->ownerStateIndex == -1) {
                    continue;
                }
                if (cannon->ownerStateIndex < 0 ||
                    cannon->ownerStateIndex >= static_cast<std::int8_t>(kStateCount)) {
                    result.status =
                        SetBaseUserCannonCleanupStatus::invalid_cannon_owner_state;
                    return result;
                }
                if (!validTeam(cannon->ownerStateIndex)) {
                    result.status = SetBaseUserCannonCleanupStatus::invalid_team_index;
                    return result;
                }
            }

            // Preflight pass 2: validate the changed Cannon's current target.
            if (changedBase->baseTypeIndex == 4 &&
                changedBase->cannonTargetIndex28.has_value() &&
                *changedBase->cannonTargetIndex28 != -1) {
                const std::int32_t targetIndex =
                    *changedBase->cannonTargetIndex28;
                if (targetIndex < 0 ||
                    targetIndex >= static_cast<std::int32_t>(kBaseCount)) {
                    result.status = SetBaseUserCannonCleanupStatus::invalid_target_base;
                    return result;
                }
                const BaseRuntimeRecord* target = baseRuntime_.base(targetIndex);
                if (target == nullptr) {
                    result.status = SetBaseUserCannonCleanupStatus::invalid_target_base;
                    return result;
                }
                if (target->ownerStateIndex != -1) {
                    if (target->ownerStateIndex < 0 ||
                        target->ownerStateIndex >=
                            static_cast<std::int8_t>(kStateCount)) {
                        result.status =
                            SetBaseUserCannonCleanupStatus::invalid_target_owner_state;
                        return result;
                    }
                    if (!validTeam(target->ownerStateIndex)) {
                        result.status =
                            SetBaseUserCannonCleanupStatus::invalid_team_index;
                        return result;
                    }
                }
            }
        }

        // Mutation pass 1: clear existing Cannons made friendly by the capture.
        if (newOwnerStateIndex != -1) {
            const std::int32_t newOwnerTeam =
                teamIndexByState[static_cast<std::size_t>(newOwnerStateIndex)];
            for (std::size_t index = 0; index < kBaseCount; ++index) {
                const BaseRuntimeRecord* cannon =
                    baseRuntime_.base(static_cast<std::int32_t>(index));
                if (cannon == nullptr || !cannon->occupied() ||
                    cannon->baseTypeIndex != 4 ||
                    !cannon->cannonTargetIndex28.has_value() ||
                    *cannon->cannonTargetIndex28 != changedBaseIndex ||
                    cannon->ownerStateIndex == -1) {
                    continue;
                }
                const std::int32_t cannonTeam =
                    teamIndexByState[static_cast<std::size_t>(
                        cannon->ownerStateIndex)];
                if (cannonTeam == newOwnerTeam) {
                    (void)baseRuntime_.setCannonTargetIndex28(
                        static_cast<std::int32_t>(index), -1);
                    ++result.existingCannonTargetsCleared;
                }
            }

            // Mutation pass 2: clear the changed Cannon's own now-friendly target.
            if (changedBase->baseTypeIndex == 4 &&
                changedBase->cannonTargetIndex28.has_value() &&
                *changedBase->cannonTargetIndex28 != -1) {
                const std::int32_t targetIndex =
                    *changedBase->cannonTargetIndex28;
                const BaseRuntimeRecord* target = baseRuntime_.base(targetIndex);
                if (target != nullptr && target->ownerStateIndex != -1) {
                    const std::int32_t targetTeam =
                        teamIndexByState[static_cast<std::size_t>(
                            target->ownerStateIndex)];
                    if (targetTeam == newOwnerTeam) {
                        (void)baseRuntime_.setCannonTargetIndex28(
                            changedBaseIndex, -1);
                        result.changedCannonTargetCleared = true;
                    }
                }
            }
        }

        result.status = SetBaseUserCannonCleanupStatus::success;
        return result;
    }

    // Select the native SetBaseUser BGM request after owner/counter,
    // SetNewHead, Field HQ and raw-type-2 army-speed side effects.
    //
    // GetBaseNum(state) is the wrapping sum of STATE_DATA +0x64[0..7].
    // GetBaseTotal() counts every occupied BASE_DATA type word, including neutral.
    // IsUnion(a,b) returns false for identical indices or either -1; otherwise
    // it compares STATE_DATA[a/b] +0x00 team indices for equality.
    [[nodiscard]] SetBaseUserBgmRequestResult requestSetBaseUserBgm(
        std::int32_t previousOwnerStateIndex,
        std::int32_t newOwnerStateIndex,
        std::int32_t gameBgmModeFlagA7E4,
        std::int32_t activeStateIndexA7E8,
        std::uint32_t enteredStateMaskA7EC,
        const std::array<std::int32_t,kStateCount>& teamIndexByState) const noexcept
    {
        SetBaseUserBgmRequestResult result{};
        if (previousOwnerStateIndex < -1 ||
            previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status =
                SetBaseUserBgmRequestStatus::invalid_previous_owner_state;
            return result;
        }
        if (newOwnerStateIndex < -1 ||
            newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status =
                SetBaseUserBgmRequestStatus::invalid_new_owner_state;
            return result;
        }
        if (previousOwnerStateIndex == newOwnerStateIndex) {
            result.status = SetBaseUserBgmRequestStatus::skipped_same_owner;
            return result;
        }
        if (gameBgmModeFlagA7E4 == 2) {
            result.status = SetBaseUserBgmRequestStatus::skipped_mode_flag_two;
            return result;
        }
        if (activeStateIndexA7E8 < 0 ||
            activeStateIndexA7E8 >= static_cast<std::int32_t>(kStateCount)) {
            result.status = SetBaseUserBgmRequestStatus::invalid_active_state;
            return result;
        }

        // GetBaseTotal scans all BASE_DATA rows and counts nonempty raw type +0.
        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* base =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (base != nullptr && base->occupied()) {
                ++result.totalOccupiedBaseCount;
            }
        }

        // GetBaseNum sums the eight per-type counters of one STATE_DATA row.
        std::array<std::int32_t,kStateCount> baseCountByState{};
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            std::int32_t count = 0;
            for (std::size_t typeIndex = 0;
                 typeIndex < kStateBaseTypeCounterCount;
                 ++typeIndex) {
                const auto typeCount = stateBaseTypeCounters_.value(
                    static_cast<std::int32_t>(stateIndex),
                    static_cast<std::int32_t>(typeIndex));
                if (!typeCount.has_value()) {
                    result.status =
                        SetBaseUserBgmRequestStatus::invalid_state_counter;
                    return result;
                }
                count = detail::addNativeInt32(count, *typeCount);
            }
            baseCountByState[stateIndex] = count;
        }

        result.activeStateBaseCount =
            baseCountByState[static_cast<std::size_t>(activeStateIndexA7E8)];

        // The native entered-state loop includes any state whose bit is set and
        // which IsUnion(active,state) says is not a union partner.
        for (std::size_t stateIndex = 0; stateIndex < kStateCount; ++stateIndex) {
            const std::uint32_t enteredBit =
                std::uint32_t{1} << static_cast<std::uint32_t>(stateIndex);
            if ((enteredStateMaskA7EC & enteredBit) == 0) continue;

            const bool sameState = activeStateIndexA7E8 ==
                static_cast<std::int32_t>(stateIndex);
            const bool isUnion = !sameState &&
                teamIndexByState[static_cast<std::size_t>(activeStateIndexA7E8)] ==
                teamIndexByState[stateIndex];
            if (!isUnion) {
                result.enteredNonUnionBaseCount = detail::addNativeInt32(
                    result.enteredNonUnionBaseCount,
                    baseCountByState[stateIndex]);
            }
        }

        const std::int32_t total = result.totalOccupiedBaseCount;
        result.twoThirdsTotalBoundary = (2 * total) / 3;
        result.halfTotalBoundary = total / 2;

        // Native comparisons are strict on both branches:
        // active > 2/3 total => BGM 4
        // entered <= total/2 => BGM 3
        // otherwise entered > 3*active => BGM 5, else BGM 3.
        if (result.activeStateBaseCount > result.twoThirdsTotalBoundary) {
            result.bgmIndex = 4;
        } else if (result.enteredNonUnionBaseCount <=
                   result.halfTotalBoundary) {
            result.bgmIndex = 3;
        } else {
            const std::int32_t tripleActive =
                army_movement_speed_detail::multiplyNativeInt32(
                    result.activeStateBaseCount, 3);
            result.bgmIndex =
                result.enteredNonUnionBaseCount > tripleActive ? 5 : 3;
        }

        result.status = SetBaseUserBgmRequestStatus::request_bgm;
        return result;
    }

    // Pre-owner-write callback requests. The caller must execute EventCheck
    // first, then PopupSetIn when present, before Cannon cleanup and the common
    // owner/type-counter transition. This projection does not invoke engine UI.
    [[nodiscard]] SetBaseUserNotificationRequests
    prepareSetBaseUserNotificationRequests(
        std::int32_t baseIndex,
        std::int32_t newOwnerStateIndex) const noexcept
    {
        SetBaseUserNotificationRequests result{};
        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status = SetBaseUserNotificationStatus::invalid_base_index;
            return result;
        }
        if (newOwnerStateIndex < 0 ||
            newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = SetBaseUserNotificationStatus::invalid_new_owner_state;
            return result;
        }

        const BaseRuntimeRecord* changedBase = baseRuntime_.base(baseIndex);
        if (changedBase == nullptr) {
            result.status = SetBaseUserNotificationStatus::invalid_base_index;
            return result;
        }
        if (!changedBase->occupied()) {
            result.status = SetBaseUserNotificationStatus::unoccupied_base;
            return result;
        }
        const std::int32_t baseTypeIndex = changedBase->baseTypeIndex;
        if (baseTypeIndex < 0 ||
            baseTypeIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
            result.status = SetBaseUserNotificationStatus::invalid_base_type;
            return result;
        }
        const std::int32_t previousOwnerStateIndex =
            changedBase->ownerStateIndex;
        if (previousOwnerStateIndex != -1 &&
            (previousOwnerStateIndex < 0 ||
             previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount))) {
            result.status = SetBaseUserNotificationStatus::invalid_previous_owner_state;
            return result;
        }

        result.status = SetBaseUserNotificationStatus::success;
        result.ownershipChanged =
            previousOwnerStateIndex != newOwnerStateIndex;
        if (!result.ownershipChanged) return result;

        result.eventCheck = EventCheckCallRequest{
            4, 5, newOwnerStateIndex, 0
        };
        if (baseTypeIndex >= 1 && baseTypeIndex <= 6) {
            result.popupSetIn = PopupSetInCallRequest{
                baseIndex, baseTypeIndex, newOwnerStateIndex
            };
        }
        return result;
    }

    // Read-only request for the ordered SetBaseUser continuation. The caller
    // executes SetNewHead first, then applies these two Field HQ writes.
    [[nodiscard]] PreviousOwnerFieldHqCleanupRequestResult
    makePreviousOwnerFieldHqClearRequest(
        std::int32_t previousOwnerStateIndex,
        std::int32_t changedBaseIndex,
        std::int32_t fieldHqTargetBaseIndex) const noexcept
    {
        if (previousOwnerStateIndex == -1) {
            return {PreviousOwnerFieldHqCleanupStatus::no_previous_owner,
                    std::nullopt};
        }
        if (previousOwnerStateIndex < 0 ||
            previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return {PreviousOwnerFieldHqCleanupStatus::invalid_previous_owner_state,
                    std::nullopt};
        }
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return {PreviousOwnerFieldHqCleanupStatus::invalid_base_index,
                    std::nullopt};
        }
        const BaseRuntimeRecord* changedBase = baseRuntime_.base(changedBaseIndex);
        if (changedBase == nullptr || !changedBase->occupied()) {
            return {PreviousOwnerFieldHqCleanupStatus::invalid_base_index,
                    std::nullopt};
        }
        if (fieldHqTargetBaseIndex != changedBaseIndex) {
            return {PreviousOwnerFieldHqCleanupStatus::not_targeted_base,
                    std::nullopt};
        }
        return {PreviousOwnerFieldHqCleanupStatus::success,
                PreviousOwnerFieldHqClearCallRequest{
                    previousOwnerStateIndex, changedBaseIndex, -1, 0}};
    }

    // Phase 1: capture the raw base identity and the external notifications.
    [[nodiscard]] PreparedSetBaseUserTransition prepareSetBaseUserTransition(
        std::int32_t baseIndex,
        std::int32_t newOwnerStateIndex) const noexcept
    {
        PreparedSetBaseUserTransition result{};
        result.notifications =
            prepareSetBaseUserNotificationRequests(baseIndex,newOwnerStateIndex);
        result.status = result.notifications.status;
        if (!result.notifications) return result;

        const BaseRuntimeRecord* base = baseRuntime_.base(baseIndex);
        if (base == nullptr || !base->occupied()) {
            result.status = SetBaseUserNotificationStatus::unoccupied_base;
            return result;
        }
        result.baseIndex = baseIndex;
        result.baseTypeIndex = base->baseTypeIndex;
        result.previousOwnerStateIndex = base->ownerStateIndex;
        result.newOwnerStateIndex = newOwnerStateIndex;
        return result;
    }

    // The caller supplies aliases for the previous owner's STATE_DATA fields:
    // +0x10 (Field HQ target base) and +0x3C[8] (its duration slot).
    // Only the matching target and duration are changed; no other STATE_DATA
    // slot is read or written by this projection.
    [[nodiscard]] PreviousOwnerFieldHqCleanupStatus clearPreviousOwnerFieldHqIfTargeted(
        std::int32_t previousOwnerStateIndex,
        std::int32_t changedBaseIndex,
        std::int32_t& fieldHqTargetBaseIndex,
        std::int32_t& fieldHqDurationSlot8) const noexcept
    {
        if (previousOwnerStateIndex == -1) {
            return PreviousOwnerFieldHqCleanupStatus::no_previous_owner;
        }
        if (previousOwnerStateIndex < 0 ||
            previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return PreviousOwnerFieldHqCleanupStatus::invalid_previous_owner_state;
        }
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return PreviousOwnerFieldHqCleanupStatus::invalid_base_index;
        }
        if (fieldHqTargetBaseIndex != changedBaseIndex) {
            return PreviousOwnerFieldHqCleanupStatus::not_targeted_base;
        }

        fieldHqTargetBaseIndex = -1;
        fieldHqDurationSlot8 = 0;
        return PreviousOwnerFieldHqCleanupStatus::success;
    }

    // Phase 2: call only after the external layer has executed the EventCheck
    // and optional PopupSetIn requests from phase 1, in that exact order.
    // The result exposes the continuation after the core owner/Sally writes;
    // it does not call SetNewHead, mutate Field HQ state, play audio, or
    // perform the final sorted-base refresh on behalf of the engine layer.
    [[nodiscard]] SetBaseUserTransitionApplyResult
    applySetBaseUserTransitionAfterNotifications(
        const PreparedSetBaseUserTransition& prepared,
        bool preOwnerNotificationsDispatched,
        std::int32_t activeStateIndex,
        std::int32_t gameBgmModeFlagA7E4,
        std::uint32_t enteredStateMaskA7EC,
        const std::array<std::int32_t,kStateCount>& getSoldierTotalByState,
        const std::array<std::int32_t,kStateCount>& speedBonusTimer0ByState,
        SallyModeRuntimeState& sallyMode) noexcept
    {
        SetBaseUserTransitionApplyResult result{};
        if (!prepared) {
            result.status = SetBaseUserTransitionApplyStatus::invalid_preparation;
            return result;
        }
        if ((prepared.notifications.eventCheck.has_value() ||
             prepared.notifications.popupSetIn.has_value()) &&
            !preOwnerNotificationsDispatched) {
            result.status =
                SetBaseUserTransitionApplyStatus::notifications_not_dispatched;
            return result;
        }
        if (activeStateIndex < 0 ||
            activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = SetBaseUserTransitionApplyStatus::invalid_active_state;
            return result;
        }

        // A phase-one token is valid only while type and previous owner still match.
        const BaseRuntimeRecord* currentBase =
            baseRuntime_.base(prepared.baseIndex);
        if (currentBase == nullptr || !currentBase->occupied() ||
            currentBase->baseTypeIndex != prepared.baseTypeIndex ||
            currentBase->ownerStateIndex != prepared.previousOwnerStateIndex) {
            result.status = SetBaseUserTransitionApplyStatus::stale_preparation;
            return result;
        }

        // Resolve every STATE_DATA input before any Cannon/owner mutation. Unknown
        // seed/runtime fields remain errors; no team/head/Field-HQ defaults are inferred.
        StateDataRuntime::TeamIndexArray teamIndexByState{};
        if (!stateDataRuntime_.copyTeamIndexByState(teamIndexByState)) {
            result.status =
                SetBaseUserTransitionApplyStatus::unknown_state_team_index;
            return result;
        }

        std::int32_t previousOwnerHeadBaseIndex = -1;
        std::int32_t previousOwnerFieldHqTargetBaseIndex = -1;
        if (prepared.previousOwnerStateIndex != -1) {
            const auto previousHead = stateDataRuntime_.mainHeadBaseIndex(
                prepared.previousOwnerStateIndex);
            if (!previousHead.has_value()) {
                result.status =
                    SetBaseUserTransitionApplyStatus::unknown_previous_owner_head_base;
                return result;
            }
            const auto previousFieldHq = stateDataRuntime_.fieldHqBaseIndex(
                prepared.previousOwnerStateIndex);
            if (!previousFieldHq.has_value()) {
                result.status =
                    SetBaseUserTransitionApplyStatus::unknown_previous_owner_field_hq;
                return result;
            }
            previousOwnerHeadBaseIndex = *previousHead;
            previousOwnerFieldHqTargetBaseIndex = *previousFieldHq;
        }

        // Preflight owner counter indices before the pre-owner Cannon mutation.
        if (!stateBaseTypeCounters_.value(
                prepared.newOwnerStateIndex,prepared.baseTypeIndex).has_value() ||
            (prepared.previousOwnerStateIndex != -1 &&
             !stateBaseTypeCounters_.value(
                 prepared.previousOwnerStateIndex,prepared.baseTypeIndex).has_value())) {
            result.status = SetBaseUserTransitionApplyStatus::invalid_state_counter;
            return result;
        }

        // Native order: Cannon cleanup precedes the Fort/Shield resets and owner write.
        result.cannonCleanup = applySetBaseUserCannonTargetCleanup(
            prepared.baseIndex,prepared.newOwnerStateIndex,teamIndexByState);
        if (!result.cannonCleanup) {
            result.status = SetBaseUserTransitionApplyStatus::cannon_cleanup_failed;
            return result;
        }

        result.ownership = setBaseUserOwnerTransitionWithSally(
            prepared.baseIndex,
            prepared.newOwnerStateIndex,
            teamIndexByState[static_cast<std::size_t>(prepared.newOwnerStateIndex)],
            teamIndexByState[static_cast<std::size_t>(activeStateIndex)],
            sallyMode);
        if (!result.ownership) {
            result.status = SetBaseUserTransitionApplyStatus::ownership_transition_failed;
            return result;
        }

        // This is the single complete SetNewHead continuation result after
        // the core owner/Sally path. The caller applies its STATE_DATA writes,
        // special Field-HQ clear and EventCheck before the parent Field-HQ step.
        const std::int32_t previousOwnerGetSoldierTotal =
            prepared.previousOwnerStateIndex == -1
                ? 0
                : getSoldierTotalByState[
                    static_cast<std::size_t>(prepared.previousOwnerStateIndex)];
        result.setNewHeadSelection = selectPreviousOwnerSetNewHead(
            prepared.previousOwnerStateIndex,
            prepared.baseIndex,
            previousOwnerHeadBaseIndex,
            previousOwnerFieldHqTargetBaseIndex,
            previousOwnerGetSoldierTotal);
        result.fieldHq = makePreviousOwnerFieldHqClearRequest(
            prepared.previousOwnerStateIndex,
            prepared.baseIndex,
            previousOwnerFieldHqTargetBaseIndex);

        result.armySpeedRequests = collectSetBaseUserArmySpeedRefreshRequests(
            prepared.baseIndex,
            prepared.newOwnerStateIndex,
            prepared.previousOwnerStateIndex);
        if (result.armySpeedRequests.status !=
                ArmySpeedRefreshCollectionStatus::success &&
            result.armySpeedRequests.status !=
                ArmySpeedRefreshCollectionStatus::not_raw_type_two) {
            result.status =
                SetBaseUserTransitionApplyStatus::army_refresh_collection_failed;
            return result;
        }
        result.speedBonusTimer0ByState = speedBonusTimer0ByState;

        // BGM is returned as a request here; the caller dispatches it after
        // applying the ArmySpeed refreshes. The sorted list is refreshed last.
        result.pendingBgmRequest = requestSetBaseUserBgm(
            prepared.previousOwnerStateIndex,
            prepared.newOwnerStateIndex,
            gameBgmModeFlagA7E4,
            activeStateIndex,
            enteredStateMaskA7EC,
            teamIndexByState);
        if (result.pendingBgmRequest.status != SetBaseUserBgmRequestStatus::request_bgm &&
            result.pendingBgmRequest.status != SetBaseUserBgmRequestStatus::skipped_same_owner &&
            result.pendingBgmRequest.status != SetBaseUserBgmRequestStatus::skipped_mode_flag_two) {
            result.status = SetBaseUserTransitionApplyStatus::bgm_request_failed;
            return result;
        }

        result.changedBaseIndex = prepared.baseIndex;
        result.changedBaseTypeIndex = prepared.baseTypeIndex;
        result.previousOwnerStateIndex = prepared.previousOwnerStateIndex;
        result.newOwnerStateIndex = prepared.newOwnerStateIndex;
        result.previousOwnerHeadBaseIndex = previousOwnerHeadBaseIndex;
        result.previousOwnerFieldHqTargetBaseIndex =
            previousOwnerFieldHqTargetBaseIndex;
        result.activeStateIndex = activeStateIndex;
        result.gameBgmModeFlagA7E4 = gameBgmModeFlagA7E4;
        result.enteredStateMaskA7EC = enteredStateMaskA7EC;
        result.teamIndexByState = teamIndexByState;

        ++setBaseUserTransitionGeneration_;
        if (setBaseUserTransitionGeneration_ == 0) {
            ++setBaseUserTransitionGeneration_;
        }
        result.transitionGeneration = setBaseUserTransitionGeneration_;
        result.status = SetBaseUserTransitionApplyStatus::success;
        return result;
    }

    // Apply SetNewHead's optional +0x04 write and special +0x10/+0x3C[8]
    // clear to the owned projection. The external caller then dispatches the
    // returned EventCheck, if present, before releasing phase three.
    [[nodiscard]] SetNewHeadStateWritesApplyResult
    applySetNewHeadStateWrites(
        const SetBaseUserTransitionApplyResult& phaseTwo) noexcept
    {
        SetNewHeadStateWritesApplyResult result{};
        if (!phaseTwo || phaseTwo.transitionGeneration == 0) {
            result.status = SetNewHeadStateWritesApplyStatus::invalid_phase_two;
            return result;
        }
        if (phaseTwo.transitionGeneration != setBaseUserTransitionGeneration_ ||
            phaseTwo.transitionGeneration == completedSetBaseUserTransitionGeneration_ ||
            phaseTwo.transitionGeneration == setNewHeadStateAppliedGeneration_) {
            result.status = SetNewHeadStateWritesApplyStatus::stale_phase_two;
            return result;
        }

        if (phaseTwo.previousOwnerStateIndex == -1) {
            result.status = SetNewHeadStateWritesApplyStatus::success;
            result.stateDataStatus = StateDataRuntimeStatus::no_previous_owner;
            setNewHeadStateAppliedGeneration_ = phaseTwo.transitionGeneration;
            return result;
        }
        if (phaseTwo.previousOwnerStateIndex < 0 ||
            phaseTwo.previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status = SetNewHeadStateWritesApplyStatus::invalid_phase_two;
            return result;
        }

        const auto& selection = phaseTwo.setNewHeadSelection;
        std::optional<std::int32_t> fieldHqClearTarget;
        if (selection.fieldHqClear.has_value()) {
            const auto& clear = *selection.fieldHqClear;
            if (clear.previousOwnerStateIndex != phaseTwo.previousOwnerStateIndex ||
                clear.targetValue != -1 || clear.durationSlot8Value != 0) {
                result.status = SetNewHeadStateWritesApplyStatus::invalid_phase_two;
                return result;
            }
            fieldHqClearTarget = clear.fieldHqBaseIndex;
        }

        result.stateDataStatus = stateDataRuntime_.applySetNewHeadWrites(
            phaseTwo.previousOwnerStateIndex,
            phaseTwo.previousOwnerHeadBaseIndex,
            selection.stateDataMainHeadBaseWrite,
            phaseTwo.previousOwnerFieldHqTargetBaseIndex,
            fieldHqClearTarget);
        if (result.stateDataStatus != StateDataRuntimeStatus::success) {
            result.status = SetNewHeadStateWritesApplyStatus::state_data_write_failed;
            return result;
        }

        result.mainHeadWritten =
            selection.stateDataMainHeadBaseWrite.has_value();
        result.fieldHqCleared = fieldHqClearTarget.has_value();
        result.status = SetNewHeadStateWritesApplyStatus::success;
        setNewHeadStateAppliedGeneration_ = phaseTwo.transitionGeneration;
        return result;
    }

    // Phase 3 reads and mutates the owned StateDataRuntime. The only remaining
    // acknowledgement is EventCheck dispatch, which belongs to the engine layer.
    // ArmySpeed is precomputed for every candidate before any Field-HQ/army writes.
    [[nodiscard]] SetBaseUserPostHeadContinuationResult
    continueSetBaseUserTransitionAfterSetNewHead(
        const SetBaseUserTransitionApplyResult& phaseTwo,
        bool setNewHeadEventCheckDispatched) noexcept
    {
        SetBaseUserPostHeadContinuationResult result{};
        if (!phaseTwo || phaseTwo.transitionGeneration == 0 ||
            phaseTwo.transitionGeneration != setBaseUserTransitionGeneration_ ||
            phaseTwo.transitionGeneration == completedSetBaseUserTransitionGeneration_) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
            return result;
        }

        const BaseRuntimeRecord* changedBaseForGate =
            baseRuntime_.base(phaseTwo.changedBaseIndex);
        if (changedBaseForGate == nullptr || !changedBaseForGate->occupied() ||
            changedBaseForGate->baseTypeIndex != phaseTwo.changedBaseTypeIndex ||
            changedBaseForGate->ownerStateIndex != phaseTwo.newOwnerStateIndex) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
            return result;
        }

        if (setNewHeadStateAppliedGeneration_ != phaseTwo.transitionGeneration) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::set_new_head_state_not_applied;
            return result;
        }
        if (phaseTwo.setNewHeadSelection.eventCheck.has_value() &&
            !setNewHeadEventCheckDispatched) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::set_new_head_event_check_not_dispatched;
            return result;
        }

        if (phaseTwo.changedBaseIndex < 0 ||
            phaseTwo.changedBaseIndex >= static_cast<std::int32_t>(kBaseCount) ||
            phaseTwo.changedBaseTypeIndex < 0 ||
            phaseTwo.changedBaseTypeIndex >=
                static_cast<std::int32_t>(kStateBaseTypeCounterCount) ||
            phaseTwo.newOwnerStateIndex < 0 ||
            phaseTwo.newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount) ||
            phaseTwo.previousOwnerStateIndex < -1 ||
            phaseTwo.previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::invalid_phase_two_result;
            return result;
        }
        const BaseRuntimeRecord* changedBase =
            baseRuntime_.base(phaseTwo.changedBaseIndex);
        if (changedBase == nullptr || !changedBase->occupied() ||
            changedBase->baseTypeIndex != phaseTwo.changedBaseTypeIndex ||
            changedBase->ownerStateIndex != phaseTwo.newOwnerStateIndex) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
            return result;
        }

        const bool hasSetNewHeadFieldHqClear =
            phaseTwo.setNewHeadSelection.fieldHqClear.has_value();
        const bool hasParentFieldHqClear = phaseTwo.fieldHq.request.has_value();
        if (hasSetNewHeadFieldHqClear && hasParentFieldHqClear) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::invalid_phase_two_result;
            return result;
        }

        if (phaseTwo.previousOwnerStateIndex != -1) {
            const auto currentMainHead = stateDataRuntime_.mainHeadBaseIndex(
                phaseTwo.previousOwnerStateIndex);
            const auto currentFieldHq = stateDataRuntime_.fieldHqBaseIndex(
                phaseTwo.previousOwnerStateIndex);
            if (!currentMainHead.has_value() || !currentFieldHq.has_value()) {
                result.status =
                    SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                return result;
            }
            const std::int32_t expectedMainHead =
                phaseTwo.setNewHeadSelection.stateDataMainHeadBaseWrite.value_or(
                    phaseTwo.previousOwnerHeadBaseIndex);
            if (*currentMainHead != expectedMainHead) {
                result.status =
                    SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                return result;
            }

            if (hasSetNewHeadFieldHqClear) {
                const auto& clear = *phaseTwo.setNewHeadSelection.fieldHqClear;
                const auto currentDuration =
                    stateDataRuntime_.fieldHqDurationSlot8(
                        phaseTwo.previousOwnerStateIndex);
                if (clear.previousOwnerStateIndex != phaseTwo.previousOwnerStateIndex ||
                    clear.fieldHqBaseIndex !=
                        phaseTwo.previousOwnerFieldHqTargetBaseIndex ||
                    clear.targetValue != -1 || clear.durationSlot8Value != 0 ||
                    *currentFieldHq != -1 ||
                    !currentDuration.has_value() || *currentDuration != 0) {
                    result.status =
                        SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                    return result;
                }
            } else {
                if (*currentFieldHq !=
                    phaseTwo.previousOwnerFieldHqTargetBaseIndex) {
                    result.status =
                        SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                    return result;
                }
                if (hasParentFieldHqClear) {
                    const auto& clear = *phaseTwo.fieldHq.request;
                    if (clear.previousOwnerStateIndex != phaseTwo.previousOwnerStateIndex ||
                        clear.changedBaseIndex != phaseTwo.changedBaseIndex ||
                        clear.targetValue != -1 || clear.durationSlot8Value != 0 ||
                        *currentFieldHq != phaseTwo.changedBaseIndex) {
                        result.status =
                            SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                        return result;
                    }
                }
            }
        }

        const ArmySpeedRefreshRequestResult currentRequests =
            collectSetBaseUserArmySpeedRefreshRequests(
                phaseTwo.changedBaseIndex,
                phaseTwo.newOwnerStateIndex,
                phaseTwo.previousOwnerStateIndex);
        if (currentRequests.status != phaseTwo.armySpeedRequests.status ||
            currentRequests.requestCount != phaseTwo.armySpeedRequests.requestCount) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
            return result;
        }
        for (std::size_t index = 0; index < currentRequests.requestCount; ++index) {
            if (currentRequests.requests[index].armySlot !=
                    phaseTwo.armySpeedRequests.requests[index].armySlot ||
                currentRequests.requests[index].resetRoute !=
                    phaseTwo.armySpeedRequests.requests[index].resetRoute) {
                result.status =
                    SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
                return result;
            }
        }

        // Re-evaluate the pure BGM decision before any state writes. A changed
        // counter/team snapshot invalidates this continuation instead of
        // returning a stale track request.
        const SetBaseUserBgmRequestResult currentBgm = requestSetBaseUserBgm(
            phaseTwo.previousOwnerStateIndex,
            phaseTwo.newOwnerStateIndex,
            phaseTwo.gameBgmModeFlagA7E4,
            phaseTwo.activeStateIndex,
            phaseTwo.enteredStateMaskA7EC,
            phaseTwo.teamIndexByState);
        const auto sameBgmResult = [](const SetBaseUserBgmRequestResult& left,
                                      const SetBaseUserBgmRequestResult& right) noexcept {
            return left.status == right.status &&
                left.bgmIndex == right.bgmIndex &&
                left.totalOccupiedBaseCount == right.totalOccupiedBaseCount &&
                left.activeStateBaseCount == right.activeStateBaseCount &&
                left.enteredNonUnionBaseCount == right.enteredNonUnionBaseCount &&
                left.twoThirdsTotalBoundary == right.twoThirdsTotalBoundary &&
                left.halfTotalBoundary == right.halfTotalBoundary;
        };
        if ((currentBgm.status != SetBaseUserBgmRequestStatus::request_bgm &&
             currentBgm.status != SetBaseUserBgmRequestStatus::skipped_same_owner &&
             currentBgm.status != SetBaseUserBgmRequestStatus::skipped_mode_flag_two)) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::bgm_request_failed;
            return result;
        }
        if (!sameBgmResult(currentBgm, phaseTwo.pendingBgmRequest)) {
            result.status =
                SetBaseUserPostHeadContinuationStatus::stale_phase_two_continuation;
            return result;
        }

        // Precompute all SetArmySpeed(false) values in native slot order. No
        // Field-HQ or army word is changed until every candidate is valid.
        result.armySpeed.collectionStatus = currentRequests.status;
        result.armySpeed.requestCount = currentRequests.requestCount;
        std::array<ArmySpeedCalculationResult,kNativeArmyDataRecordCount>
            stagedArmySpeed{};
        if (currentRequests.status ==
            ArmySpeedRefreshCollectionStatus::not_raw_type_two) {
            result.armySpeed.status = ArmySpeedRefreshApplyStatus::success;
        } else if (!currentRequests) {
            result.armySpeed.status =
                ArmySpeedRefreshApplyStatus::candidate_collection_failed;
            result.status =
                SetBaseUserPostHeadContinuationStatus::army_speed_update_failed;
            return result;
        } else {
            for (std::size_t index = 0; index < currentRequests.requestCount; ++index) {
                const std::size_t armySlot = currentRequests.requests[index].armySlot;
                if (armySlot >= armyRoutes_.size() ||
                    !armyRoutes_[armySlot].has_value()) {
                    stagedArmySpeed[index].status =
                        ArmySpeedCalculationStatus::unconfigured_army_slot;
                    result.armySpeed.updates[index] = stagedArmySpeed[index];
                    result.armySpeed.status =
                        ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                    result.armySpeed.failedArmySlot = armySlot;
                    result.status =
                        SetBaseUserPostHeadContinuationStatus::army_speed_update_failed;
                    return result;
                }
                const ArmyRouteState& army = *armyRoutes_[armySlot];
                const std::int32_t ownerStateIndex = army.ownerStateIndex;
                if (ownerStateIndex < 0 ||
                    ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
                    stagedArmySpeed[index].status =
                        ArmySpeedCalculationStatus::invalid_owner_state;
                    result.armySpeed.updates[index] = stagedArmySpeed[index];
                    result.armySpeed.status =
                        ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                    result.armySpeed.failedArmySlot = armySlot;
                    result.status =
                        SetBaseUserPostHeadContinuationStatus::army_speed_update_failed;
                    return result;
                }

                std::int32_t getUpParam2 = 100;
                for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
                    const BaseRuntimeRecord* ownedBase =
                        baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
                    if (ownedBase == nullptr || !ownedBase->occupied() ||
                        ownedBase->ownerStateIndex != ownerStateIndex) {
                        continue;
                    }
                    if (ownedBase->baseTypeIndex < 0 ||
                        ownedBase->baseTypeIndex >=
                            static_cast<std::int8_t>(kStateBaseTypeCounterCount)) {
                        stagedArmySpeed[index].status =
                            ArmySpeedCalculationStatus::invalid_up_param_base_type;
                        result.armySpeed.updates[index] = stagedArmySpeed[index];
                        result.armySpeed.status =
                            ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                        result.armySpeed.failedArmySlot = armySlot;
                        result.status =
                            SetBaseUserPostHeadContinuationStatus::army_speed_update_failed;
                        return result;
                    }
                    if (ownedBase->baseTypeIndex == 2) getUpParam2 += 100;
                }

                stagedArmySpeed[index] = calculateSetArmySpeed(
                    army,
                    getUpParam2,
                    phaseTwo.speedBonusTimer0ByState[
                        static_cast<std::size_t>(ownerStateIndex)],
                    currentRequests.requests[index].resetRoute);
                result.armySpeed.updates[index] = stagedArmySpeed[index];
                if (!stagedArmySpeed[index]) {
                    result.armySpeed.status =
                        ArmySpeedRefreshApplyStatus::army_speed_update_failed;
                    result.armySpeed.failedArmySlot = armySlot;
                    result.status =
                        SetBaseUserPostHeadContinuationStatus::army_speed_update_failed;
                    return result;
                }
            }
            result.armySpeed.status = ArmySpeedRefreshApplyStatus::success;
        }

        // With all fallible work preflighted, apply the parent Field-HQ clear
        // next, then commit the staged army updates in the native slot order.
        result.fieldHqStatus = phaseTwo.previousOwnerStateIndex == -1
            ? StateDataRuntimeStatus::no_previous_owner
            : StateDataRuntimeStatus::not_applicable;
        if (hasParentFieldHqClear) {
            result.fieldHqStatus = stateDataRuntime_.clearFieldHqIfTargeted(
                phaseTwo.previousOwnerStateIndex,
                phaseTwo.changedBaseIndex);
            if (result.fieldHqStatus != StateDataRuntimeStatus::success) {
                result.status =
                    SetBaseUserPostHeadContinuationStatus::field_hq_apply_failed;
                return result;
            }
        }

        for (std::size_t index = 0; index < currentRequests.requestCount; ++index) {
            const std::size_t armySlot = currentRequests.requests[index].armySlot;
            const ArmySpeedCalculationResult& update = stagedArmySpeed[index];
            armyRoutes_[armySlot]->movementProgress.restoreRawValues(
                update.newProgress,update.newProgressLimit,update.newSegmentSpan);
            ++result.armySpeed.appliedCount;
        }

        result.bgm = currentBgm;
        result.sortedBaseRefreshPending = true;
        result.status = SetBaseUserPostHeadContinuationStatus::success;
        completedSetBaseUserTransitionGeneration_ = phaseTwo.transitionGeneration;
        return result;
    }

    // Validate only the native SetNewHead callsite condition. The full
    // candidate enumeration, scoring and output requests live in
    // selectPreviousOwnerSetNewHead(); this guard does not create a duplicate
    // legacy call-request object.
    [[nodiscard]] PreviousOwnerHeadBaseRequestStatus
    validatePreviousOwnerSetNewHeadCallsite(
        std::int32_t previousOwnerStateIndex,
        std::int32_t changedBaseIndex,
        std::int32_t previousOwnerHeadBaseIndex) const noexcept
    {
        if (previousOwnerStateIndex == -1) {
            return PreviousOwnerHeadBaseRequestStatus::no_previous_owner;
        }
        if (previousOwnerStateIndex < 0 ||
            previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return PreviousOwnerHeadBaseRequestStatus::invalid_previous_owner_state;
        }
        if (changedBaseIndex < 0 ||
            changedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return PreviousOwnerHeadBaseRequestStatus::invalid_changed_base;
        }
        const BaseRuntimeRecord* changedBase = baseRuntime_.base(changedBaseIndex);
        if (changedBase == nullptr || !changedBase->occupied()) {
            return PreviousOwnerHeadBaseRequestStatus::unoccupied_changed_base;
        }
        if (previousOwnerHeadBaseIndex != changedBaseIndex) {
            return PreviousOwnerHeadBaseRequestStatus::head_base_not_changed_base;
        }
        return PreviousOwnerHeadBaseRequestStatus::request_set_new_head;
    }

    // Portable SetNewHead(previousOwner,changedBase) selection projection.
    // The caller supplies GetSoldier(previousOwner) as observed from the native
    // 100 BASE_DATA + 30 ARMY_DATA records; unconfigured army rows are not
    // silently treated as empty by this helper.
    //
    // All candidate indices are rebuilt by MakeBaseList semantics: scan raw
    // BASE_DATA owner +0x04 in ascending flat-index order, with no +0x00
    // occupancy/type filter. The result contains only requests; no STATE_DATA
    // word or EventCheck callback is executed here.
    [[nodiscard]] PreviousOwnerSetNewHeadSelectionResult
    selectPreviousOwnerSetNewHead(
        std::int32_t previousOwnerStateIndex,
        std::int32_t changedBaseIndex,
        std::int32_t previousOwnerHeadBaseIndex,
        std::int32_t previousOwnerFieldHqTargetBaseIndex,
        std::int32_t getSoldierTotalForPreviousOwner) const noexcept
    {
        PreviousOwnerSetNewHeadSelectionResult result{};
        result.status = validatePreviousOwnerSetNewHeadCallsite(
            previousOwnerStateIndex,
            changedBaseIndex,
            previousOwnerHeadBaseIndex);
        if (result.status !=
            PreviousOwnerHeadBaseRequestStatus::request_set_new_head) {
            return result;
        }

        for (std::size_t baseIndex = 0; baseIndex < kBaseCount; ++baseIndex) {
            const BaseRuntimeRecord* candidate =
                baseRuntime_.base(static_cast<std::int32_t>(baseIndex));
            if (candidate == nullptr ||
                candidate->ownerStateIndex != previousOwnerStateIndex) {
                continue;
            }

            SetNewHeadCandidateScore& candidateScore =
                result.candidates[result.candidateCount++];
            candidateScore.baseIndex = static_cast<std::int32_t>(baseIndex);

            // Native Field-HQ target candidates are excluded from ordinary
            // scoring, but can be promoted by the one-candidate special case.
            if (candidateScore.baseIndex ==
                previousOwnerFieldHqTargetBaseIndex) {
                candidateScore.score = 0;
                continue;
            }

            std::int32_t score = candidate->soldierCounts[
                static_cast<std::size_t>(previousOwnerStateIndex)];
            const ChainDirectionResult chain = findRuntimeChainDirection(
                map_,baseRuntime_,candidateScore.baseIndex,changedBaseIndex);
            if (chain.status == ChainDirectionStatus::found &&
                chain.direction.has_value()) {
                candidateScore.chainDirection =
                    static_cast<std::int32_t>(*chain.direction);
                const std::int32_t chainBonus = detail::addNativeInt32(
                    getSoldierTotalForPreviousOwner / 10,4);
                score = detail::addNativeInt32(score,chainBonus);
            }
            candidateScore.score = score;
        }

        // Native empty-list path explicitly clears the previous owner's main
        // head base and returns before EventCheck.
        if (result.candidateCount == 0) {
            result.stateDataMainHeadBaseWrite = -1;
            return result;
        }

        // If the sole remaining base is the Field-HQ target, native code
        // promotes it directly and clears both Field-HQ fields.
        if (result.candidateCount == 1 &&
            result.candidates[0].baseIndex ==
                previousOwnerFieldHqTargetBaseIndex) {
            const std::int32_t selected = result.candidates[0].baseIndex;
            result.selectedBaseIndex = selected;
            result.stateDataMainHeadBaseWrite = selected;
            result.fieldHqClear = SetNewHeadFieldHqClearCallRequest{
                previousOwnerStateIndex,selected,-1,0
            };
            result.eventCheck = SetNewHeadEventCheckCallRequest{
                2,5,selected,previousOwnerStateIndex
            };
            return result;
        }

        // Native code starts at zero and replaces the winner only for a
        // strictly greater score. Since MakeBaseList is ascending, equal
        // scores retain the lowest flat base index encountered first.
        for (std::size_t candidateIndex = 0;
             candidateIndex < result.candidateCount;
             ++candidateIndex) {
            const SetNewHeadCandidateScore& candidate =
                result.candidates[candidateIndex];
            if (candidate.score > result.bestScore) {
                result.bestScore = candidate.score;
                result.selectedBaseIndex = candidate.baseIndex;
            }
        }

        if (result.selectedBaseIndex.has_value()) {
            result.stateDataMainHeadBaseWrite = result.selectedBaseIndex;
        }

        // Even when every score is <= 0 and STATE_DATA +0x04 remains unchanged,
        // native code still calls EventCheck with its current value.
        const std::int32_t eventHeadBase =
            result.stateDataMainHeadBaseWrite.value_or(
                previousOwnerHeadBaseIndex);
        result.eventCheck = SetNewHeadEventCheckCallRequest{
            2,5,eventHeadBase,previousOwnerStateIndex
        };
        return result;
    }

    // Explicit cancelArmy rollback. The caller supplies the selected base
    // and active faction because their Game/UI globals are not owned here.
    // The operation restores the garrison from +0x8C, clears +0xA0, then
    // applies partial ArmyInit to the supplied provisional army row.
    [[nodiscard]] ArmyPendingSendCancelStatus cancelPendingArmySend(
        std::int32_t selectedBaseIndex,
        std::int32_t activeStateIndex,
        std::size_t armySlot) noexcept
    {
        if (selectedBaseIndex < 0 ||
            selectedBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return ArmyPendingSendCancelStatus::invalid_source_base;
        }
        if (activeStateIndex < 0 ||
            activeStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return ArmyPendingSendCancelStatus::invalid_state_index;
        }
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return ArmyPendingSendCancelStatus::invalid_army_slot;
        }

        const auto dispatchPool = baseDispatchRuntime_.dispatchPool(
            selectedBaseIndex, activeStateIndex);
        if (!dispatchPool.has_value()) {
            return ArmyPendingSendCancelStatus::invalid_source_base;
        }

        const bool soldierRestored = baseRuntime_.setSoldierSlot(
            selectedBaseIndex, activeStateIndex, *dispatchPool);
        const bool pendingCleared = baseDispatchRuntime_.setPendingSendAmount(
            selectedBaseIndex, activeStateIndex, 0);
        if (!soldierRestored || !pendingCleared) {
            return ArmyPendingSendCancelStatus::invalid_source_base;
        }

        armyRoutes_[armySlot]->applyArmyInitPartialReset();
        return ArmyPendingSendCancelStatus::success;
    }

    // Sally-mode cancel wrapper. Require an active, known mode flag before
    // rollback; clear it only after the garrison/pending/ArmyInit operation
    // succeeds. The provisional +0xABB8 scalar is intentionally not reset.
    [[nodiscard]] ArmyPendingSendCancelStatus cancelPendingSallyArmySend(
        std::int32_t selectedBaseIndex,
        std::int32_t activeStateIndex,
        std::size_t armySlot,
        SallyModeRuntimeState& sallyMode) noexcept
    {
        const auto modeFlag = sallyMode.rawFields().modeFlag;
        if (!modeFlag.has_value()) {
            return ArmyPendingSendCancelStatus::sally_mode_flag_unknown;
        }
        if (*modeFlag == 0) {
            return ArmyPendingSendCancelStatus::sally_mode_inactive;
        }

        const ArmyPendingSendCancelStatus result = cancelPendingArmySend(
            selectedBaseIndex, activeStateIndex, armySlot);
        if (result != ArmyPendingSendCancelStatus::success) return result;
        if (!sallyMode.clearModeFlagAfterCancel()) {
            return ArmyPendingSendCancelStatus::sally_mode_clear_failed;
        }
        return result;
    }

    // Releases the original source/direction owner bit. The caller advances the
    // army's source base only after this call succeeds.
    // Caller-selected ArmyArrival merge/stop outcome. Invoke after the
    // release-only completeRouteSegment operation. This merges the army into
    // its stored target but does not choose battle/relay, release reservations,
    // or apply ArmyInit.
    [[nodiscard]] std::optional<ArmyArrivalMergeStatus>
    mergeArmyIntoTargetBase(std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        const ArmyRouteState& army = *armyRoutes_[armySlot];
        if (army.nextBaseIndex < 0 ||
            army.nextBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return ArmyArrivalMergeStatus::invalid_target_base;
        }
        if (army.ownerStateIndex < 0 ||
            army.ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return ArmyArrivalMergeStatus::invalid_owner_state;
        }

        const auto oldSoldierCount = baseRuntime_.soldierSlot(
            army.nextBaseIndex, army.ownerStateIndex);
        const auto oldDispatchPool = baseDispatchRuntime_.dispatchPool(
            army.nextBaseIndex, army.ownerStateIndex);
        if (!oldSoldierCount.has_value() || !oldDispatchPool.has_value()) {
            return ArmyArrivalMergeStatus::invalid_target_base;
        }

        const std::int32_t newSoldierCount = detail::addNativeInt32(
            *oldSoldierCount, army.soldierCount);
        const std::int32_t newDispatchPool = detail::addNativeInt32(
            *oldDispatchPool, army.soldierCount);

        const bool soldierUpdated = baseRuntime_.setSoldierSlot(
            army.nextBaseIndex, army.ownerStateIndex, newSoldierCount);
        const bool poolUpdated = baseDispatchRuntime_.setDispatchPool(
            army.nextBaseIndex, army.ownerStateIndex, newDispatchPool);
        return soldierUpdated && poolUpdated
            ? ArmyArrivalMergeStatus::success
            : ArmyArrivalMergeStatus::invalid_target_base;
    }

    [[nodiscard]] std::optional<ArmyRouteOperationStatus> completeRouteSegment(
        std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return releaseArmyRouteSegment(reservations_, *armyRoutes_[armySlot]);
    }

    // Explicit continue/relay outcome: release old reservation, then promote
    // the just-reached target to source. Other arrival outcomes use completion
    // without advancing the source.
    [[nodiscard]] std::optional<ArmyRouteOperationStatus>
    continueArmyRouteSegment(std::size_t armySlot) noexcept
    {
        if (armySlot >= armyRoutes_.size() || !armyRoutes_[armySlot].has_value()) {
            return std::nullopt;
        }
        return relayArmyRouteSegment(reservations_, *armyRoutes_[armySlot]);
    }

    [[nodiscard]] ArmyRouteOperationStatus clearCarryDirection(
        std::int32_t sourceBaseIndex,
        std::int32_t direction) noexcept
    {
        return game::clearArmyCarryDirection(
            reservations_, sourceBaseIndex, direction);
    }

    [[nodiscard]] std::optional<bool> isDirectionReserved(
        std::int32_t sourceBaseIndex,
        std::int32_t direction,
        std::int32_t ownerStateIndex) const noexcept
    {
        if (sourceBaseIndex < 0 ||
            sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return std::nullopt;
        }
        return reservations_[static_cast<std::size_t>(sourceBaseIndex)]
            .isReserved(direction, ownerStateIndex);
    }

private:
    [[nodiscard]] BaseOwnershipTransitionStatus beginBaseUserOwnerTransition(
        std::int32_t baseIndex,
        std::int32_t newOwnerStateIndex,
        PreparedBaseOwnershipTransition& prepared) noexcept
    {
        if (baseIndex < 0 ||
            baseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            return BaseOwnershipTransitionStatus::invalid_base_index;
        }
        if (newOwnerStateIndex < 0 ||
            newOwnerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
            return BaseOwnershipTransitionStatus::invalid_new_owner_state;
        }

        const BaseRuntimeRecord* record = baseRuntime_.base(baseIndex);
        if (record == nullptr) {
            return BaseOwnershipTransitionStatus::invalid_base_index;
        }
        if (!record->occupied()) {
            return BaseOwnershipTransitionStatus::unoccupied_base;
        }
        const std::int32_t baseTypeIndex = record->baseTypeIndex;
        if (baseTypeIndex < 0 ||
            baseTypeIndex >= static_cast<std::int32_t>(kStateBaseTypeCounterCount)) {
            return BaseOwnershipTransitionStatus::invalid_base_type;
        }

        const std::int32_t previousOwnerStateIndex = record->ownerStateIndex;
        if (previousOwnerStateIndex != -1 &&
            (previousOwnerStateIndex < 0 ||
             previousOwnerStateIndex >= static_cast<std::int32_t>(kStateCount))) {
            return BaseOwnershipTransitionStatus::invalid_previous_owner_state;
        }

        const auto newOwnerCount =
            stateBaseTypeCounters_.value(newOwnerStateIndex, baseTypeIndex);
        if (!newOwnerCount.has_value()) {
            return BaseOwnershipTransitionStatus::invalid_new_owner_state;
        }
        std::optional<std::int32_t> previousOwnerCount;
        if (previousOwnerStateIndex != -1) {
            previousOwnerCount =
                stateBaseTypeCounters_.value(previousOwnerStateIndex, baseTypeIndex);
            if (!previousOwnerCount.has_value()) {
                return BaseOwnershipTransitionStatus::invalid_previous_owner_state;
            }
        }

        const std::int32_t incrementedNewOwnerCount =
            detail::addNativeInt32(*newOwnerCount, 1);
        if (previousOwnerStateIndex != -1) {
            const std::int32_t countBeforeDecrement =
                previousOwnerStateIndex == newOwnerStateIndex
                    ? incrementedNewOwnerCount
                    : *previousOwnerCount;
            prepared.previousOwnerCountAfterDecrement =
                detail::subtractNativeInt32(countBeforeDecrement, 1);
        }

        if (!baseRuntime_.applySetBaseUserResetFields(baseIndex)) {
            return BaseOwnershipTransitionStatus::unoccupied_base;
        }
        // This is the first counter/owner portion of native SetBaseUser.
        (void)stateBaseTypeCounters_.setValue(
            newOwnerStateIndex, baseTypeIndex, incrementedNewOwnerCount);
        (void)baseRuntime_.setOwnerStateIndex(
            baseIndex, static_cast<std::int8_t>(newOwnerStateIndex));

        prepared.baseIndex = baseIndex;
        prepared.baseTypeIndex = baseTypeIndex;
        prepared.previousOwnerStateIndex = previousOwnerStateIndex;
        prepared.newOwnerStateIndex = newOwnerStateIndex;
        return BaseOwnershipTransitionStatus::success;
    }

    void finishBaseUserOwnerTransition(
        const PreparedBaseOwnershipTransition& prepared) noexcept
    {
        if (prepared.previousOwnerStateIndex != -1 &&
            prepared.previousOwnerCountAfterDecrement.has_value()) {
            (void)stateBaseTypeCounters_.setValue(
                prepared.previousOwnerStateIndex,
                prepared.baseTypeIndex,
                *prepared.previousOwnerCountAfterDecrement);
        }
    }

    MapState map_{};
    StateDataRuntime stateDataRuntime_{};
    std::uint64_t setBaseUserTransitionGeneration_{0};
    std::uint64_t completedSetBaseUserTransitionGeneration_{0};
    std::uint64_t setNewHeadStateAppliedGeneration_{0};
    BaseRuntimeState baseRuntime_{};
    SortedBaseData sortedBaseData_{};
    BaseDispatchRuntime baseDispatchRuntime_{};
    StateBaseTypeCounters stateBaseTypeCounters_{};
    BaseDirectionReservationTable reservations_{};
    std::vector<std::optional<ArmyRouteState>> armyRoutes_{};
    CompleteNativeBaseDataSnapshot nativeBaseDataSnapshot_{};
    bool nativeBaseDataSnapshotAvailable_{false};
};

} // namespace hills_and_rivers::game
