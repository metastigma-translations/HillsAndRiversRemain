#include "../../core/engine/game_engine_runtime.hpp"
#include "../../core/game/game_suspend_override_map_replay_executor.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool value, const std::string& message) {
    if (!value) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

game::GameSuspendPayload makePayload(
    const std::vector<game::OverrideMapCoordinate>& first,
    const std::vector<game::OverrideMapCoordinate>& second,
    std::int32_t savedMapIndexA7E0 = 0,
    std::int32_t processSelectorA844 = 9) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[2] = savedMapIndexA7E0;
    words[3] = processSelectorA844;
    if (processSelectorA844 == game::kGameSuspendResultProcess) {
        // Process 18 serializes the four-word Result tail only.
        words.insert(words.end(), {0x7FFFFFFF, 1, 0, 1});
    } else {
        words.push_back(0); // empty EventText record-word count
        words.push_back(static_cast<std::int32_t>(first.size() * 2u));
        for (const auto& pair : first) {
            words.push_back(pair[0]);
            words.push_back(pair[1]);
        }
        words.push_back(static_cast<std::int32_t>(second.size() * 2u));
        for (const auto& pair : second) {
            words.push_back(pair[0]);
            words.push_back(pair[1]);
        }
    }
    const auto decoded = game::GameSuspendPayload::decode(words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

game::OverrideMapChipRecord makeRecord(
    std::array<std::int32_t, 2> key,
    float x) {
    return {key, {x, x + 1.0F, 2.0F, 3.0F},
                 {x + 4.0F, x + 5.0F, 6.0F, 7.0F}};
}

struct RecordingReplayHost final : game::GameSuspendOverrideMapReplayHost {
    engine::GameEngineRuntime& runtime;
    bool called{false};
    bool sawExpectedPostReplayState{false};
    std::size_t callCount{0};

    explicit RecordingReplayHost(engine::GameEngineRuntime& owner)
        : runtime(owner) {}

    void updateSortedBaseData() override {
        called = true;
        ++callCount;
        const auto fill = runtime.overrideMapRuntime().chips();
        const auto rewrite = runtime.overrideMapRewriteRuntime().snapshot();
        sawExpectedPostReplayState =
            fill.size() == expectedFillCount
            && rewrite.firstVector.size() == expectedRewriteFirstCount
            && rewrite.secondVector.size() == expectedRewriteSecondCount;
    }

    std::size_t expectedFillCount{0};
    std::size_t expectedRewriteFirstCount{0};
    std::size_t expectedRewriteSecondCount{0};
};

bool testSelector23ReplayClearsBothOwnersThenReplaysHorizontalAndVerticalBeforeSortedUpdate() {
    engine::GameEngineRuntime runtime;
    runtime.overrideMapRuntime().restoreSnapshot({makeRecord({{9, 9}}, 10.0F)});
    runtime.overrideMapRewriteRuntime().restoreSnapshot({
        {makeRecord({{8, 8}}, 20.0F)},
        {makeRecord({{7, 7}}, 30.0F)}
    });

    const auto payload = makePayload({{{0, 0}}}, {{{0, 0}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 23);
    if (!expect(plan.has_value(), "selector-23 payload builds a replay plan")) return false;

    RecordingReplayHost host(runtime);
    host.expectedFillCount = 0u;
    host.expectedRewriteFirstCount = 1u;
    host.expectedRewriteSecondCount = 1u;
    const auto result = runtime.executeSuspendOverrideMapReplay(*plan, host);

    const auto rewrite = runtime.overrideMapRewriteRuntime().snapshot();
    return expect(
        result.status == game::GameSuspendOverrideMapReplayExecutionStatus::completed
            && result.mapFillFirstOwnerCleared
            && result.mapRewriteFirstVectorCleared
            && result.mapRewriteSecondVectorCleared
            && result.actions.size() == 2u
            && result.actions[0].dispatched
            && result.actions[0].action.operation ==
                game::OverrideMapReplayOperation::map_rewrite_four_argument
            && result.actions[0].mapRewriteResult.has_value()
            && result.actions[0].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::chip_added
            && result.actions[0].mapRewriteResult->destination ==
                game::OverrideMapLiveVectorOwner::first_at_a3e0
            && result.actions[1].action.operation ==
                game::OverrideMapReplayOperation::map_rewrite_four_argument
            && result.actions[1].mapRewriteResult.has_value()
            && result.actions[1].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::chip_added
            && result.actions[1].mapRewriteResult->destination ==
                game::OverrideMapLiveVectorOwner::second_at_a3ec
            && runtime.overrideMapRuntime().chips().empty()
            && rewrite.firstVector.size() == 1u
            && rewrite.secondVector.size() == 1u
            && rewrite.firstVector[0].key ==
                std::array<std::int32_t, 2>{{0, 0}}
            && rewrite.secondVector[0].key ==
                std::array<std::int32_t, 2>{{0, 0}}
            && result.updateSortedBaseDataCalled
            && host.called && host.callCount == 1u
            && host.sawExpectedPostReplayState,
        "selector 23 replay clears owners, applies horizontal before vertical, then refreshes sorted bases");
}

bool testSelector29ReplayRunsMapFillThenMapRewriteForEachSavedPair() {
    engine::GameEngineRuntime runtime;
    runtime.overrideMapRuntime().restoreSnapshot({makeRecord({{9, 9}}, 10.0F)});
    runtime.overrideMapRewriteRuntime().restoreSnapshot({
        {makeRecord({{8, 8}}, 20.0F)},
        {makeRecord({{7, 7}}, 30.0F)}
    });

    const auto payload = makePayload({{{3, 1}}}, {{{5, 4}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 29);
    if (!expect(plan.has_value(), "selector-29 payload builds a replay plan")) return false;

    RecordingReplayHost host(runtime);
    host.expectedFillCount = 2u;
    host.expectedRewriteFirstCount = 0u;
    host.expectedRewriteSecondCount = 0u;
    const auto result = runtime.executeSuspendOverrideMapReplay(*plan, host);
    const auto fill = runtime.overrideMapRuntime().chips();

    return expect(
        result.status == game::GameSuspendOverrideMapReplayExecutionStatus::completed
            && result.actions.size() == 4u
            && result.actions[0].action.operation == game::OverrideMapReplayOperation::map_fill
            && result.actions[0].mapFillResult.has_value()
            && result.actions[0].mapFillResult->status ==
                game::OverrideMapRuntimeStatus::added
            && result.actions[1].action.operation ==
                game::OverrideMapReplayOperation::map_rewrite_two_argument
            && result.actions[1].mapRewriteResult.has_value()
            && result.actions[1].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::selector_has_no_native_case
            && result.actions[2].action.stream == game::OverrideMapReplayStream::second
            && result.actions[2].action.operation == game::OverrideMapReplayOperation::map_fill
            && result.actions[2].mapFillResult.has_value()
            && result.actions[2].mapFillResult->status ==
                game::OverrideMapRuntimeStatus::added
            && result.actions[3].action.operation ==
                game::OverrideMapReplayOperation::map_rewrite_two_argument
            && result.actions[3].mapRewriteResult.has_value()
            && result.actions[3].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::selector_has_no_native_case
            && fill.size() == 2u
            && fill[0].key == std::array<std::int32_t, 2>{{3, 1}}
            && fill[1].key == std::array<std::int32_t, 2>{{5, 4}}
            && runtime.overrideMapRewriteRuntime().firstVector().empty()
            && runtime.overrideMapRewriteRuntime().secondVector().empty()
            && result.updateSortedBaseDataCalled
            && host.sawExpectedPostReplayState,
        "selector 29 replay preserves mapFill then mapReWrite for each pair and refreshes sorted bases last");
}

bool testOtherSelectorReplayDispatchesTwoArgumentRewriteForBothStreams() {
    engine::GameEngineRuntime runtime;
    const auto payload = makePayload({{{9, 4}}}, {{{0, 2}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 9);
    if (!expect(plan.has_value(), "selector-9 payload builds a replay plan")) return false;

    RecordingReplayHost host(runtime);
    host.expectedFillCount = 0u;
    host.expectedRewriteFirstCount = 0u;
    host.expectedRewriteSecondCount = 2u;
    const auto result = runtime.executeSuspendOverrideMapReplay(*plan, host);
    const auto rewrite = runtime.overrideMapRewriteRuntime().snapshot();

    return expect(
        result.actions.size() == 2u
            && result.actions[0].action.stream == game::OverrideMapReplayStream::first
            && result.actions[1].action.stream == game::OverrideMapReplayStream::second
            && result.actions[0].mapRewriteResult.has_value()
            && result.actions[1].mapRewriteResult.has_value()
            && result.actions[0].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::chip_added
            && result.actions[1].mapRewriteResult->status ==
                game::OverrideMapRewriteRuntimeStatus::chip_added
            && rewrite.firstVector.empty()
            && rewrite.secondVector.size() == 2u
            && rewrite.secondVector[0].key == std::array<std::int32_t, 2>{{9, 4}}
            && rewrite.secondVector[1].key == std::array<std::int32_t, 2>{{0, 2}}
            && result.updateSortedBaseDataCalled
            && host.called && host.sawExpectedPostReplayState,
        "default selector replay dispatches two-argument mapReWrite in serialized stream order");
}

bool testPayloadRestoreFacadeBuildsAndExecutesPlanInOneEngineCall() {
    engine::GameEngineRuntime runtime;
    const auto payload = makePayload({{{0, 0}}}, {{{0, 0}}}, 23, 9);
    RecordingReplayHost host(runtime);
    host.expectedFillCount = 0u;
    host.expectedRewriteFirstCount = 1u;
    host.expectedRewriteSecondCount = 1u;

    const auto restored = runtime.restoreSuspendOverrideMapFromPayload(
        payload, host);
    return expect(
        restored.planStatus == game::GameSuspendOverrideMapReplayPlanStatus::success
            && restored.execution.has_value()
            && restored.execution->status ==
                game::GameSuspendOverrideMapReplayExecutionStatus::completed
            && restored.execution->actions.size() == 2u
            && payload.savedMapIndexA7E0() == 23
            && payload.savedProcessSelector() == 9
            && restored.execution->actions[0].action.thirdArgument == 3
            && restored.execution->actions[1].action.thirdArgument == 1
            && runtime.overrideMapRewriteRuntime().firstVector().size() == 1u
            && runtime.overrideMapRewriteRuntime().secondVector().size() == 1u
            && host.called && host.sawExpectedPostReplayState,
        "GameEngineRuntime restores the selector-23 OverrideMap plan from a payload in one call");
}

bool testPayloadRestoreFacadeRejectsResultBranchWithoutMutatingOwners() {
    engine::GameEngineRuntime runtime;
    runtime.overrideMapRuntime().restoreSnapshot({makeRecord({{3, 1}}, 10.0F)});
    runtime.overrideMapRewriteRuntime().restoreSnapshot({
        {makeRecord({{9, 4}}, 20.0F)},
        {makeRecord({{0, 2}}, 30.0F)}
    });
    const auto payload = makePayload({}, {}, 23, 18);
    RecordingReplayHost host(runtime);
    host.expectedFillCount = 1u;
    host.expectedRewriteFirstCount = 1u;
    host.expectedRewriteSecondCount = 1u;

    const auto restored = runtime.restoreSuspendOverrideMapFromPayload(
        payload, host);
    return expect(
        restored.planStatus ==
            game::GameSuspendOverrideMapReplayPlanStatus::result_branch_has_no_override_map
            && payload.savedMapIndexA7E0() == 23
            && payload.savedProcessSelector() == 18
            && !restored.execution.has_value()
            && runtime.overrideMapRuntime().chips().size() == 1u
            && runtime.overrideMapRewriteRuntime().firstVector().size() == 1u
            && runtime.overrideMapRewriteRuntime().secondVector().size() == 1u
            && !host.called && host.callCount == 0u,
        "process-18 Result branch is rejected before clearing vectors or updating sorted bases");
}


bool testPayloadRestoreFacadeRejectsDefaultInvalidPayloadWithoutMutation() {
    engine::GameEngineRuntime runtime;
    runtime.overrideMapRuntime().restoreSnapshot({makeRecord({{3, 1}}, 10.0F)});
    runtime.overrideMapRewriteRuntime().restoreSnapshot({
        {makeRecord({{9, 4}}, 20.0F)},
        {makeRecord({{0, 2}}, 30.0F)}
    });
    const game::GameSuspendPayload payload{};
    RecordingReplayHost host(runtime);
    const auto restored = runtime.restoreSuspendOverrideMapFromPayload(
        payload, host);
    return expect(
        payload.wordCount() == 0u
            && payload.savedMapIndexA7E0() == -1
            && payload.savedProcessSelector() == -1
            && restored.planStatus ==
                game::GameSuspendOverrideMapReplayPlanStatus::invalid_override_map_component
            && !restored.execution.has_value()
            && runtime.overrideMapRuntime().chips().size() == 1u
            && runtime.overrideMapRewriteRuntime().firstVector().size() == 1u
            && runtime.overrideMapRewriteRuntime().secondVector().size() == 1u
            && !host.called && host.callCount == 0u,
        "default-invalid suspend payload is rejected before prefix reads, owner clears or callbacks");
}

bool testReplayHonorsDisabledClearAndSortedUpdateFlags() {
    engine::GameEngineRuntime runtime;
    runtime.overrideMapRuntime().restoreSnapshot({makeRecord({{1, 2}}, 10.0F)});
    runtime.overrideMapRewriteRuntime().restoreSnapshot({
        {makeRecord({{3, 4}}, 20.0F)},
        {makeRecord({{5, 6}}, 30.0F)}
    });

    game::GameSuspendOverrideMapReplayPlan plan{};
    plan.savedScenarioSelector = 23;
    plan.clearFirstVector = false;
    plan.clearSecondVector = false;
    plan.updateSortedBaseDataAfterReplay = false;

    RecordingReplayHost host(runtime);
    host.expectedFillCount = 1u;
    host.expectedRewriteFirstCount = 1u;
    host.expectedRewriteSecondCount = 1u;
    const auto result = runtime.executeSuspendOverrideMapReplay(plan, host);

    const auto rewrite = runtime.overrideMapRewriteRuntime().snapshot();
    return expect(
        !result.mapFillFirstOwnerCleared
            && !result.mapRewriteFirstVectorCleared
            && !result.mapRewriteSecondVectorCleared
            && runtime.overrideMapRuntime().chips().size() == 1u
            && rewrite.firstVector.size() == 1u
            && rewrite.secondVector.size() == 1u
            && !result.updateSortedBaseDataCalled
            && !host.called,
        "replay executor respects explicit vector-clear and sorted-base-update flags");
}


bool testPayloadFacadeRefreshesEngineOwnedSortedBaseAfterReplay() {
    game::MapState map{};
    for (std::size_t index = 0; index < game::kBaseCount; ++index) {
        map.bases[index].baseTypeIndex = 0;
        map.bases[index].ownerStateIndex = 0;
    }
    engine::GameEngineRuntime runtime(std::move(map), 0);
    const auto sortedBefore = runtime.mapRuntime().sortedBaseIndices();

    if (!expect(
            runtime.mapRuntime().setBaseUserOwnerTransition(0, 1) ==
                game::BaseOwnershipTransitionStatus::success,
            "fixture changes base zero owner before resume replay")) {
        return false;
    }
    if (!expect(
            runtime.mapRuntime().sortedBaseIndices() == sortedBefore,
            "owner write leaves sorted-base cache unchanged before native refresh")) {
        return false;
    }

    const auto payload = makePayload({}, {}, 23, 9);
    const auto restored = runtime.restoreSuspendOverrideMapFromPayload(payload);
    const auto& sortedAfter = runtime.mapRuntime().sortedBaseIndices();
    return expect(
        restored.planStatus == game::GameSuspendOverrideMapReplayPlanStatus::success
            && restored.execution.has_value()
            && restored.execution->status ==
                game::GameSuspendOverrideMapReplayExecutionStatus::completed
            && restored.execution->updateSortedBaseDataCalled
            && restored.sortedBaseUpdateStatus.has_value()
            && *restored.sortedBaseUpdateStatus ==
                game::SortedBaseDataUpdateStatus::success
            && sortedAfter.back() == 0,
        "payload facade replays OverrideMap then refreshes the engine-owned 100-base sorted index");
}

} // namespace

int main() {
    const bool success =
        testSelector23ReplayClearsBothOwnersThenReplaysHorizontalAndVerticalBeforeSortedUpdate()
        && testSelector29ReplayRunsMapFillThenMapRewriteForEachSavedPair()
        && testOtherSelectorReplayDispatchesTwoArgumentRewriteForBothStreams()
        && testReplayHonorsDisabledClearAndSortedUpdateFlags()
        && testPayloadRestoreFacadeBuildsAndExecutesPlanInOneEngineCall()
        && testPayloadRestoreFacadeRejectsResultBranchWithoutMutatingOwners()
        && testPayloadRestoreFacadeRejectsDefaultInvalidPayloadWithoutMutation()
        && testPayloadFacadeRefreshesEngineOwnedSortedBaseAfterReplay();
    if (success) {
        std::cout << "[PASS] 8 Game suspend OverrideMap replay executor test groups\n";
        return 0;
    }
    return 1;
}
