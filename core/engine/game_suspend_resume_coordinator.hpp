#pragma once
#include "game_engine_runtime.hpp"
#include "game_suspend_game_prefix_adapter.hpp"
#include "../game/game_suspend_runtime_adapter.hpp"
#include "../game/game_suspend_result_projection.hpp"
#include "../script/game_suspend_script_adapter.hpp"
#include "../script/game_suspend_event_text_adapter.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
namespace hills_and_rivers::engine {
enum class GameSuspendResumePrepareStatus {
    ready,
    invalid_payload_bytes,
    resume_plan_already_pending,
    invalid_game_prefix,
    global_commit_failed
};
struct GameSuspendResumePlan {
    game::GameSuspendPayload payload;
    GameSuspendGamePrefixProjection gamePrefix;
};
struct GameSuspendResumePrepareResult {
    GameSuspendResumePrepareStatus status{
        GameSuspendResumePrepareStatus::invalid_game_prefix};
    game::GameSuspendPayloadError payloadError{game::GameSuspendPayloadError::none};
    std::optional<GameSuspendResumePlan> plan{};
    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GameSuspendResumePrepareStatus::ready && plan.has_value();
    }
};
enum class GameSuspendResumeRestoreStatus {
    success,
    resume_plan_unavailable,
    resume_selector_mismatch,
    map_baseline_unavailable,
    script_snapshot_unavailable,
    world_table_restore_failed,
    script_restore_failed,
    event_text_restore_failed,
    result_projection_failed,
    override_map_plan_failed,
    override_map_execution_failed,
    override_map_action_unavailable,
    sorted_base_refresh_failed,
    global_commit_failed
};
struct GameSuspendResumeRestoreResult {
    GameSuspendResumeRestoreStatus status{
        GameSuspendResumeRestoreStatus::world_table_restore_failed};
    game::GameSuspendRuntimeRestoreResult worldTables{};
    script::ScriptSubstitutionSuspendRestoreStatus scriptStatus{
        script::ScriptSubstitutionSuspendRestoreStatus::invalid_suspend_vector_size};
    std::optional<script::GameSuspendEventTextRestoreStatus> eventTextStatus{};
    std::optional<game::GameSuspendOverrideMapReplayRestoreResult> overrideMapReplay{};
    std::optional<game::GameSuspendResultProjection> resultProjection{};
    std::array<std::int32_t, game::kGameSuspendCameraAuxWordCount>
        cameraAuxiliaryRawWords{};
    bool cameraAuxiliaryCaptured{false};
    [[nodiscard]] explicit operator bool() const noexcept {
        return status == GameSuspendResumeRestoreStatus::success;
    }
};
[[nodiscard]] inline GameSuspendResumePrepareResult
prepareGameSuspendResumeBeforeGameStart(
    GameEngineRuntime& runtime,
    const game::GameSuspendPayload& payload)
{
    GameSuspendResumePrepareResult result{};
    GameSuspendGamePrefixStatus prefixStatus{};
    auto prefix = decodeGameSuspendGamePrefix(payload, &prefixStatus);
    if (!prefix.has_value()) {
        result.status = GameSuspendResumePrepareStatus::invalid_game_prefix;
        return result;
    }
    GameEngineGlobalsSnapshot globals = runtime.copyNativeGameGlobals();
    applyGameSuspendPrefixBeforeGameStart(globals, *prefix);
    if (!runtime.restoreNativeGameGlobals(globals)) {
        result.status = GameSuspendResumePrepareStatus::global_commit_failed;
        return result;
    }
    result.plan.emplace(GameSuspendResumePlan{payload, std::move(*prefix)});
    result.status = GameSuspendResumePrepareStatus::ready;
    return result;
}

[[nodiscard]] inline GameSuspendResumePrepareResult
prepareGameSuspendResumeBeforeGameStart(
    GameEngineRuntime& runtime,
    const std::uint8_t* littleEndianBytes,
    std::size_t byteCount)
{
    GameSuspendResumePrepareResult result{};
    game::GameSuspendPayloadError payloadError{};
    const auto payload = game::GameSuspendPayload::decodeLittleEndianBytes(
        littleEndianBytes, byteCount, &payloadError);
    if (!payload.has_value()) {
        result.status = GameSuspendResumePrepareStatus::invalid_payload_bytes;
        result.payloadError = payloadError;
        return result;
    }
    return prepareGameSuspendResumeBeforeGameStart(runtime, *payload);
}

namespace game_suspend_resume_detail {
class StagedSortedBaseRefresh final
    : public game::GameSuspendOverrideMapReplayHost {
public:
    explicit StagedSortedBaseRefresh(game::MapRouteRuntime& map) noexcept
        : map_(map) {}
    void updateSortedBaseData() override {
        status_ = map_.updateSortedBaseData();
    }
    [[nodiscard]] std::optional<game::SortedBaseDataUpdateStatus>
    status() const noexcept {
        return status_;
    }
private:
    game::MapRouteRuntime& map_;
    std::optional<game::SortedBaseDataUpdateStatus> status_{};
};
} // namespace game_suspend_resume_detail
[[nodiscard]] inline GameSuspendResumeRestoreResult
restoreGameSuspendAfterGameStart(
    GameEngineRuntime& runtime,
    const GameSuspendResumePlan& plan)
{
    GameSuspendResumeRestoreResult result{};
    if (runtime.state().mapIndexA7E0 !=
            std::optional<std::int32_t>{plan.gamePrefix.mapIndexA7E0} ||
        runtime.state().processSelector != plan.gamePrefix.processSelectorA844) {
        result.status = GameSuspendResumeRestoreStatus::resume_selector_mismatch;
        return result;
    }
    const auto currentScript = runtime.copyNativeScriptEventSnapshot();
    if (!currentScript.has_value()) {
        result.status = GameSuspendResumeRestoreStatus::script_snapshot_unavailable;
        return result;
    }
    game::CompleteNativeBaseDataSnapshot initializedBaseDataAfterMapLoad{};
    if (!runtime.mapRuntime().hasNativeBaseDataSnapshot() ||
        !runtime.mapRuntime().copyNativeBaseDataSnapshot(
            initializedBaseDataAfterMapLoad)) {
        result.status = GameSuspendResumeRestoreStatus::map_baseline_unavailable;
        return result;
    }
    game::MapRouteRuntime stagedMap = runtime.mapRuntime();
    GameEngineGlobalsSnapshot stagedGlobals = runtime.copyNativeGameGlobals();
    result.worldTables = game::restoreGameSuspendWorldTables(
        plan.payload, stagedMap, initializedBaseDataAfterMapLoad);
    if (!result.worldTables) {
        result.status = GameSuspendResumeRestoreStatus::world_table_restore_failed;
        return result;
    }
    applyGameSuspendPrefixAfterGameStart(stagedGlobals, plan.gamePrefix);
    if (!stagedGlobals.scriptEvents.has_value()) {
        result.status = GameSuspendResumeRestoreStatus::script_snapshot_unavailable;
        return result;
    }
    result.scriptStatus = script::restoreKnownScriptSuspendFieldsFromGameSuspendPayload(
        *stagedGlobals.scriptEvents, stagedGlobals.game, plan.payload);
    if (result.scriptStatus !=
        script::ScriptSubstitutionSuspendRestoreStatus::restored) {
        result.status = GameSuspendResumeRestoreStatus::script_restore_failed;
        return result;
    }
    const auto cameraRange = plan.payload.cameraAuxRange();
    if (cameraRange.count != result.cameraAuxiliaryRawWords.size() ||
        cameraRange.endOffset() > plan.payload.words().size()) {
        result.status = GameSuspendResumeRestoreStatus::world_table_restore_failed;
        return result;
    }
    for (std::size_t index = 0;
         index < result.cameraAuxiliaryRawWords.size(); ++index) {
        result.cameraAuxiliaryRawWords[index] =
            plan.payload.words()[cameraRange.offset + index];
    }
    result.cameraAuxiliaryCaptured = true;

    // suspendLoad() restores the first three Game-owned camera auxiliary words
    // as signed hundredths before setScrollLimit(): A644 scale, A648 scroll X,
    // A64C scroll Y. Retain the raw block above as well, but publish only these
    // three independently confirmed float owners into the staged Game state.
    stagedGlobals.game.cameraScaleA644 =
        static_cast<float>(result.cameraAuxiliaryRawWords[0]) / 100.0F;
    stagedGlobals.game.mapViewPositionA648 =
        static_cast<float>(result.cameraAuxiliaryRawWords[1]) / 100.0F;
    stagedGlobals.game.mapViewPositionA64C =
        static_cast<float>(result.cameraAuxiliaryRawWords[2]) / 100.0F;

    if (plan.payload.tailKind() ==
        game::GameSuspendPayloadTailKind::result) {
        game::GameSuspendResultProjectionStatus resultStatus{};
        result.resultProjection = game::decodeGameSuspendResultProjection(
            plan.payload, &resultStatus);
        if (!result.resultProjection.has_value() ||
            resultStatus != game::GameSuspendResultProjectionStatus::success) {
            result.status = GameSuspendResumeRestoreStatus::result_projection_failed;
            return result;
        }
    } else {
        result.eventTextStatus = script::restoreEventTextRecordsFromGameSuspendPayload(
            stagedGlobals.eventText, plan.payload);
        if (*result.eventTextStatus !=
            script::GameSuspendEventTextRestoreStatus::restored) {
            result.status = GameSuspendResumeRestoreStatus::event_text_restore_failed;
            return result;
        }
        game::OverrideMapRuntime stagedMapFill{};
        stagedMapFill.restoreSnapshot(stagedGlobals.mapFillOverrides);
        game::OverrideMapRewriteRuntime stagedMapRewrite{};
        stagedMapRewrite.restoreSnapshot(stagedGlobals.mapRewriteOverrides);
        game_suspend_resume_detail::StagedSortedBaseRefresh sortedBaseRefresh(
            stagedMap);
        result.overrideMapReplay = game::executeGameSuspendOverrideMapReplayFromPayload(
            plan.payload, stagedMapFill, stagedMapRewrite, sortedBaseRefresh);
        if (result.overrideMapReplay->planStatus !=
                game::GameSuspendOverrideMapReplayPlanStatus::success ||
            !result.overrideMapReplay->execution.has_value()) {
            result.status = GameSuspendResumeRestoreStatus::override_map_plan_failed;
            return result;
        }
        if (result.overrideMapReplay->execution->status !=
            game::GameSuspendOverrideMapReplayExecutionStatus::completed) {
            result.status = GameSuspendResumeRestoreStatus::override_map_execution_failed;
            return result;
        }
        for (const auto& action : result.overrideMapReplay->execution->actions) {
            if (action.mapFillResult.has_value() &&
                action.mapFillResult->status ==
                    game::OverrideMapRuntimeStatus::unsupported_scenario) {
                result.status = GameSuspendResumeRestoreStatus::override_map_action_unavailable;
                return result;
            }
            if (!action.mapRewriteResult.has_value()) continue;
            const auto operationStatus = action.mapRewriteResult->status;
            if (operationStatus != game::OverrideMapRewriteRuntimeStatus::chip_added &&
                operationStatus != game::OverrideMapRewriteRuntimeStatus::chip_removed &&
                operationStatus != game::OverrideMapRewriteRuntimeStatus::key_not_found &&
                operationStatus != game::OverrideMapRewriteRuntimeStatus::key_already_present) {
                result.status = GameSuspendResumeRestoreStatus::override_map_action_unavailable;
                return result;
            }
        }
        if (!result.overrideMapReplay->execution->updateSortedBaseDataCalled ||
            sortedBaseRefresh.status() !=
                std::optional<game::SortedBaseDataUpdateStatus>{
                    game::SortedBaseDataUpdateStatus::success}) {
            result.status = GameSuspendResumeRestoreStatus::sorted_base_refresh_failed;
            return result;
        }
        result.overrideMapReplay->sortedBaseUpdateStatus = sortedBaseRefresh.status();
        stagedGlobals.mapFillOverrides = stagedMapFill.snapshot();
        stagedGlobals.mapRewriteOverrides = stagedMapRewrite.snapshot();
    }
    if (!runtime.restoreNativeGameGlobals(stagedGlobals)) {
        result.status = GameSuspendResumeRestoreStatus::global_commit_failed;
        return result;
    }
    runtime.mapRuntime() = std::move(stagedMap);
    result.status = GameSuspendResumeRestoreStatus::success;
    return result;
}
} // namespace hills_and_rivers::engine
