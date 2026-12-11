#pragma once

// Result contract for composing the already-separated native turnEnd()
// reinforcement formula, AddSoldier writes, and Bomb/Field-HQ timer pass.

#include "add_soldier_runtime.hpp"
#include "base_runtime_state.hpp"
#include "game_logical_turn_timed_effects.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

enum class TurnEndReinforcementPassStatus {
    success,
    unknown_state_data,
    reinforcement_calculation_failed,
    invalid_primary_head_base,
    incomplete_army_snapshot,
    primary_hq_add_soldier_failed,
    invalid_field_hq_target_base,
    invalid_bomb_target_base,
    field_hq_add_soldier_failed,
    state_data_write_failed
};

struct BombAnimationPositionRequest {
    std::int32_t stateIndex{-1};
    std::int32_t targetBaseIndex{-1};
    BaseNativePosition position{};
};

struct TurnEndReinforcementPassResult {
    TurnEndReinforcementPassStatus status{
        TurnEndReinforcementPassStatus::success};
    bool enteredStateLoop{false};
    std::array<std::int32_t,kStateCount> reinforcementAmountByState{};
    std::array<bool,kStateCount> primaryHqApplied{};
    std::array<bool,kStateCount> fieldHqApplied{};
    std::array<NativeAddSoldierResult,kStateCount> primaryHqAddResults{};
    std::array<NativeAddSoldierResult,kStateCount> fieldHqAddResults{};
    LogicalTurnTimedBaseEffectsResult timedEffects{};
    std::array<BombAnimationPositionRequest,kStateCount> bombAnimationPositions{};
    std::size_t bombAnimationPositionCount{0};
    std::int32_t failedState{-1};
    std::optional<std::size_t> failedArmySlot{};
    NativeAddSoldierResult failedAddSoldier{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TurnEndReinforcementPassStatus::success;
    }
};

} // namespace hills_and_rivers::game
