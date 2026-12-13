#include "../../core/game/game_suspend_override_map_replay_plan.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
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

game::GameSuspendPayload makeNon18Payload(
    const std::vector<game::OverrideMapCoordinate>& first,
    const std::vector<game::OverrideMapCoordinate>& second) {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = 9;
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
    const auto decoded = game::GameSuspendPayload::decode(words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

game::GameSuspendPayload makeProcess18Payload() {
    std::vector<std::int32_t> words(game::kGameSuspendFixedWordCount, 0);
    words[3] = game::kGameSuspendResultProcess;
    words.insert(words.end(), {0, 0, 0, 0});
    const auto decoded = game::GameSuspendPayload::decode(words.data(), words.size());
    if (!decoded.has_value()) return {};
    return *decoded;
}

bool testSelector23UsesSeparateFourArgumentModesAndStreamOrder() {
    const auto payload = makeNon18Payload(
        {{{10, 11}, {12, 13}}},
        {{{20, 21}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 23);
    if (!expect(plan.has_value(), "non-18 payload produces selector-23 replay plan")) {
        return false;
    }
    return expect(plan->clearFirstVector && plan->clearSecondVector
                    && plan->firstPairCount == 2u
                    && plan->secondPairCount == 1u
                    && plan->actions.size() == 3u
                    && plan->actions[0].stream ==
                        game::OverrideMapReplayStream::first
                    && plan->actions[0].operation ==
                        game::OverrideMapReplayOperation::map_rewrite_four_argument
                    && plan->actions[0].key ==
                        game::OverrideMapCoordinate{{10, 11}}
                    && plan->actions[0].thirdArgument == 3
                    && !plan->actions[0].fourthArgument
                    && plan->actions[1].key ==
                        game::OverrideMapCoordinate{{12, 13}}
                    && plan->actions[1].thirdArgument == 3
                    && plan->actions[2].stream ==
                        game::OverrideMapReplayStream::second
                    && plan->actions[2].key ==
                        game::OverrideMapCoordinate{{20, 21}}
                    && plan->actions[2].thirdArgument == 1
                    && !plan->actions[2].fourthArgument
                    && plan->updateSortedBaseDataAfterReplay,
                  "selector 23 preserves independent vector modes 3/1 and saved pair order");
}

bool testSelector29EmitsMapFillThenMapRewriteForEachPair() {
    const auto payload = makeNon18Payload(
        {{{1, 2}}},
        {{{3, 4}, {5, 6}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 29);
    if (!expect(plan.has_value(), "non-18 payload produces selector-29 replay plan")) {
        return false;
    }
    if (!expect(plan->actions.size() == 6u,
                "three saved pairs expand to six ordered native calls")) {
        return false;
    }
    for (std::size_t pair = 0; pair < 3; ++pair) {
        const auto& fill = plan->actions[pair * 2u];
        const auto& rewrite = plan->actions[pair * 2u + 1u];
        if (!expect(fill.operation == game::OverrideMapReplayOperation::map_fill
                        && rewrite.operation ==
                            game::OverrideMapReplayOperation::map_rewrite_two_argument
                        && fill.stream == rewrite.stream
                        && fill.key == rewrite.key,
                    "selector 29 emits mapFill then mapReWrite for each pair")) {
            return false;
        }
    }
    return expect(plan->actions[0].stream ==
                      game::OverrideMapReplayStream::first
                    && plan->actions[2].stream ==
                      game::OverrideMapReplayStream::second
                    && plan->actions[4].stream ==
                      game::OverrideMapReplayStream::second,
                  "selector 29 consumes first vector pairs before second vector pairs");
}

bool testOtherSelectorsReplayBothStreamsThroughTwoArgumentMapRewrite() {
    const auto payload = makeNon18Payload(
        {{{-1, 2}}},
        {{{3, -4}}});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 9);
    return expect(plan.has_value()
                    && plan->actions.size() == 2u
                    && plan->actions[0].operation ==
                        game::OverrideMapReplayOperation::map_rewrite_two_argument
                    && plan->actions[1].operation ==
                        game::OverrideMapReplayOperation::map_rewrite_two_argument
                    && plan->actions[0].stream ==
                        game::OverrideMapReplayStream::first
                    && plan->actions[1].stream ==
                        game::OverrideMapReplayStream::second
                    && plan->actions[0].key ==
                        game::OverrideMapCoordinate{{-1, 2}}
                    && plan->actions[1].key ==
                        game::OverrideMapCoordinate{{3, -4}},
                  "default selectors replay each signed pair through mapReWrite(x,y)");
}

bool testEmptyStreamsStillClearBothVectorsAndRefreshSortedData() {
    const auto payload = makeNon18Payload({}, {});
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(payload, 29);
    return expect(plan.has_value()
                    && plan->clearFirstVector
                    && plan->clearSecondVector
                    && plan->firstPairCount == 0u
                    && plan->secondPairCount == 0u
                    && plan->actions.empty()
                    && plan->updateSortedBaseDataAfterReplay,
                  "empty vectors clear both owners and retain post-restore updateSortedBaseData step");
}

bool testProcess18BranchHasNoOverrideMapReplayPlan() {
    game::GameSuspendOverrideMapReplayPlanStatus status{};
    const auto plan = game::buildGameSuspendOverrideMapReplayPlan(
        makeProcess18Payload(), 23, &status);
    return expect(!plan.has_value()
                    && status ==
                        game::GameSuspendOverrideMapReplayPlanStatus::result_branch_has_no_override_map,
                  "process-18 Result branch does not execute EventText/OverrideMap replay");
}

} // namespace

int main() {
    const bool success =
        testSelector23UsesSeparateFourArgumentModesAndStreamOrder()
        && testSelector29EmitsMapFillThenMapRewriteForEachPair()
        && testOtherSelectorsReplayBothStreamsThroughTwoArgumentMapRewrite()
        && testEmptyStreamsStillClearBothVectorsAndRefreshSortedData()
        && testProcess18BranchHasNoOverrideMapReplayPlan();
    if (success) {
        std::cout << "[PASS] 5 Game suspend OverrideMap replay plan test groups\n";
        return 0;
    }
    return 1;
}
