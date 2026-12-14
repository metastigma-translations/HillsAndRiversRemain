#pragma once

// Ordered, renderer-independent description of the native outer suspend
// OverrideMap setter. This records the calls that must be replayed; it does
// not pretend to implement the scenario-specific mapReWrite/texture owners.

#include "game_suspend_override_map_adapter.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace hills_and_rivers::game {

enum class OverrideMapReplayStream {
    first,  // source pair stream for the Game +0xA3E0 vector
    second  // source pair stream for the Game +0xA3EC vector
};

enum class OverrideMapReplayOperation {
    map_fill,
    map_rewrite_two_argument,
    map_rewrite_four_argument
};

struct OverrideMapReplayAction {
    OverrideMapReplayStream stream{OverrideMapReplayStream::first};
    OverrideMapReplayOperation operation{
        OverrideMapReplayOperation::map_rewrite_two_argument};
    OverrideMapCoordinate key{{0, 0}};

    // Used only by the four-argument overload. Native selector 23 passes 3
    // for the first stream and 1 for the second stream, with bool=false.
    std::int32_t thirdArgument{0};
    bool fourthArgument{false};
};

struct GameSuspendOverrideMapReplayPlan {
    // setSuspendOverrideMapData() resets both vector end pointers before it
    // replays either serialized stream.
    bool clearFirstVector{true};
    bool clearSecondVector{true};

    std::int32_t savedScenarioSelector{-1};
    std::size_t firstPairCount{0};
    std::size_t secondPairCount{0};
    std::vector<OverrideMapReplayAction> actions{};

    // The non-18 resume caller invokes updateSortedBaseData() after the
    // OverrideMap setter returns.
    bool updateSortedBaseDataAfterReplay{true};
};

enum class GameSuspendOverrideMapReplayPlanStatus {
    success,
    result_branch_has_no_override_map,
    invalid_override_map_component
};

[[nodiscard]] inline std::optional<GameSuspendOverrideMapReplayPlan>
buildGameSuspendOverrideMapReplayPlan(
    const GameSuspendPayload& payload,
    std::int32_t savedScenarioSelector,
    GameSuspendOverrideMapReplayPlanStatus* status = nullptr)
{
    if (status != nullptr) {
        *status = GameSuspendOverrideMapReplayPlanStatus::success;
    }

    GameSuspendOverrideMapSnapshot saved{};
    const auto decoded =
        restoreOverrideMapSnapshotFromGameSuspendPayload(saved, payload);
    if (decoded ==
        GameSuspendOverrideMapRestoreStatus::result_branch_has_no_override_map) {
        if (status != nullptr) {
            *status =
                GameSuspendOverrideMapReplayPlanStatus::result_branch_has_no_override_map;
        }
        return std::nullopt;
    }
    if (decoded != GameSuspendOverrideMapRestoreStatus::restored) {
        if (status != nullptr) {
            *status =
                GameSuspendOverrideMapReplayPlanStatus::invalid_override_map_component;
        }
        return std::nullopt;
    }

    GameSuspendOverrideMapReplayPlan plan{};
    plan.savedScenarioSelector = savedScenarioSelector;
    plan.firstPairCount = saved.first.size();
    plan.secondPairCount = saved.second.size();
    plan.actions.reserve(
        (saved.first.size() + saved.second.size()) *
        (savedScenarioSelector == 29 ? 2u : 1u));

    const auto appendStream = [&](const std::vector<OverrideMapCoordinate>& pairs,
                                  OverrideMapReplayStream stream,
                                  std::int32_t selector) {
        for (const auto& pair : pairs) {
            if (selector == 23) {
                plan.actions.push_back(OverrideMapReplayAction{
                    stream,
                    OverrideMapReplayOperation::map_rewrite_four_argument,
                    pair,
                    stream == OverrideMapReplayStream::first ? 3 : 1,
                    false
                });
            } else if (selector == 29) {
                // mapFill() is a separate native operation and always acts on
                // the first live OverrideMapChip vector. Keep its stream
                // provenance, then emit the paired mapReWrite() call.
                plan.actions.push_back(OverrideMapReplayAction{
                    stream, OverrideMapReplayOperation::map_fill, pair, 0, false
                });
                plan.actions.push_back(OverrideMapReplayAction{
                    stream,
                    OverrideMapReplayOperation::map_rewrite_two_argument,
                    pair, 0, false
                });
            } else {
                plan.actions.push_back(OverrideMapReplayAction{
                    stream,
                    OverrideMapReplayOperation::map_rewrite_two_argument,
                    pair, 0, false
                });
            }
        }
    };

    // The native setter consumes the first count/vector and then the second
    // count/vector. Preserve this order even when one stream is empty.
    appendStream(saved.first, OverrideMapReplayStream::first,
                 savedScenarioSelector);
    appendStream(saved.second, OverrideMapReplayStream::second,
                 savedScenarioSelector);
    return plan;
}

} // namespace hills_and_rivers::game
