#pragma once

// Ordered executor for the portable outer-suspend OverrideMap replay plan.
// mapFill and mapReWrite deliberately retain their separate state owners;
// this coordinates their already-implemented operation projections without
// pretending that a platform suspendLoad or native sorted-base owner exists.

#include "game_suspend_override_map_replay_plan.hpp"
#include "override_map_runtime.hpp"
#include "override_map_rewrite_runtime.hpp"
#include "sorted_base_data.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace hills_and_rivers::game {

class GameSuspendOverrideMapReplayHost {
public:
    virtual ~GameSuspendOverrideMapReplayHost() = default;

    // Native invokes updateSortedBaseData after setSuspendOverrideMapData
    // returns. GameEngineRuntime's payload overload binds this seam to its
    // engine-owned MapRouteRuntime; standalone executor callers may inject it.
    virtual void updateSortedBaseData() = 0;
};

enum class GameSuspendOverrideMapReplayExecutionStatus {
    completed,
    invalid_operation
};

struct OverrideMapReplayActionExecution {
    OverrideMapReplayAction action{};
    std::optional<OverrideMapRuntimeResult> mapFillResult{};
    std::optional<OverrideMapRewriteRuntimeResult> mapRewriteResult{};
    bool dispatched{false};
};

struct GameSuspendOverrideMapReplayExecutionResult {
    GameSuspendOverrideMapReplayExecutionStatus status{
        GameSuspendOverrideMapReplayExecutionStatus::completed};
    bool mapFillFirstOwnerCleared{false};
    bool mapRewriteFirstVectorCleared{false};
    bool mapRewriteSecondVectorCleared{false};
    std::vector<OverrideMapReplayActionExecution> actions{};
    bool updateSortedBaseDataCalled{false};
};

// Executes the setter's two clear operations first, then its already-ordered
// action list, then the native post-setter sorted-base callback. The mapFill
// and mapReWrite runtime owners are intentionally not merged: each operation
// is dispatched to the runtime that models that native entry point.
[[nodiscard]] inline GameSuspendOverrideMapReplayExecutionResult
executeGameSuspendOverrideMapReplayPlan(
    const GameSuspendOverrideMapReplayPlan& plan,
    OverrideMapRuntime& mapFillRuntime,
    OverrideMapRewriteRuntime& mapRewriteRuntime,
    GameSuspendOverrideMapReplayHost& host)
{
    GameSuspendOverrideMapReplayExecutionResult result{};
    result.actions.reserve(plan.actions.size());

    // The portable GameEngine snapshot keeps mapFill and mapReWrite as
    // separate projections. Reset both representations of the first-owner
    // state, but preserve their independent containers and operation APIs.
    if (plan.clearFirstVector) {
        mapFillRuntime.restoreSnapshot({});
        auto rewriteState = mapRewriteRuntime.snapshot();
        rewriteState.firstVector.clear();
        mapRewriteRuntime.restoreSnapshot(std::move(rewriteState));
        result.mapFillFirstOwnerCleared = true;
        result.mapRewriteFirstVectorCleared = true;
    }
    if (plan.clearSecondVector) {
        auto rewriteState = mapRewriteRuntime.snapshot();
        rewriteState.secondVector.clear();
        mapRewriteRuntime.restoreSnapshot(std::move(rewriteState));
        result.mapRewriteSecondVectorCleared = true;
    }

    for (const auto& action : plan.actions) {
        OverrideMapReplayActionExecution execution{};
        execution.action = action;

        switch (action.operation) {
        case OverrideMapReplayOperation::map_fill:
            execution.mapFillResult = mapFillRuntime.applyMapFill(
                plan.savedScenarioSelector,
                static_cast<std::uint8_t>(action.key[0]),
                static_cast<std::uint8_t>(action.key[1]));
            execution.dispatched = true;
            break;

        case OverrideMapReplayOperation::map_rewrite_two_argument:
            execution.mapRewriteResult = mapRewriteRuntime.applyTwoArgument(
                plan.savedScenarioSelector,
                action.key[0],
                action.key[1]);
            execution.dispatched = true;
            break;

        case OverrideMapReplayOperation::map_rewrite_four_argument:
            execution.mapRewriteResult = mapRewriteRuntime.applyFourArgument(
                action.key[0],
                action.key[1],
                action.thirdArgument,
                action.fourthArgument);
            execution.dispatched = true;
            break;

        default:
            result.status =
                GameSuspendOverrideMapReplayExecutionStatus::invalid_operation;
            break;
        }

        result.actions.push_back(std::move(execution));
    }

    if (plan.updateSortedBaseDataAfterReplay) {
        host.updateSortedBaseData();
        result.updateSortedBaseDataCalled = true;
    }
    return result;
}

struct GameSuspendOverrideMapReplayRestoreResult {
    GameSuspendOverrideMapReplayPlanStatus planStatus{
        GameSuspendOverrideMapReplayPlanStatus::success};
    std::optional<GameSuspendOverrideMapReplayExecutionResult> execution{};
    // Populated by the GameEngine-owned MapRouteRuntime bridge. Injected
    // standalone hosts leave this unset because their callback is opaque.
    std::optional<SortedBaseDataUpdateStatus> sortedBaseUpdateStatus{};
};

// One-call payload -> plan -> execute facade. A result-branch payload (process
// 18) or an invalid OverrideMap component returns its plan status without
// clearing either runtime owner or invoking the sorted-base callback.
[[nodiscard]] inline GameSuspendOverrideMapReplayRestoreResult
executeGameSuspendOverrideMapReplayFromPayload(
    const GameSuspendPayload& payload,
    OverrideMapRuntime& mapFillRuntime,
    OverrideMapRewriteRuntime& mapRewriteRuntime,
    GameSuspendOverrideMapReplayHost& host)
{
    GameSuspendOverrideMapReplayPlanStatus planStatus{
        GameSuspendOverrideMapReplayPlanStatus::success};
    if (payload.wordCount() < kGameSuspendFixedWordCount) {
        return {
            GameSuspendOverrideMapReplayPlanStatus::invalid_override_map_component,
            std::nullopt
        };
    }
    // The scenario selector is serialized directly in the Game prefix at
    // +0xA7E0 (word 2). Process selector +0xA844 (word 3) is a separate
    // branch discriminator used by the Result-vs-EventText/OverrideMap tail.
    const std::int32_t savedScenarioSelector = payload.savedMapIndexA7E0();
    const auto plan = buildGameSuspendOverrideMapReplayPlan(
        payload, savedScenarioSelector, &planStatus);
    if (!plan.has_value()) {
        return {planStatus, std::nullopt};
    }

    return {
        planStatus,
        executeGameSuspendOverrideMapReplayPlan(
            *plan, mapFillRuntime, mapRewriteRuntime, host)
    };
}

} // namespace hills_and_rivers::game
