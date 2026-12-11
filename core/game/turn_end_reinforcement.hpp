#pragma once

// Native turnEnd() headquarters reinforcement arithmetic.
// Base ownership records and Gold Mine count are explicit inputs so this
// helper does not invent or own mutable BASE_DATA / STATE_DATA storage.

#include "../battle/battle_math.hpp"

#include <cstdint>
#include <limits>

namespace hills_and_rivers::game {

enum class TurnEndReinforcementStatus {
    success,
    invalid_state_or_slice_or_get_up_data,
    arithmetic_out_of_range
};

struct TurnEndReinforcementResult {
    TurnEndReinforcementStatus status{
        TurnEndReinforcementStatus::invalid_state_or_slice_or_get_up_data};
    std::int32_t stateIndex{-1};
    std::int32_t getUpParam0{0};
    std::int32_t goldMineCount{0};
    std::int32_t baseAmount{0};
    std::int32_t reinforcementAmount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TurnEndReinforcementStatus::success;
    }
};

// Native order, using signed integer division (truncation toward zero):
//   baseAmount = GetUpParam(state,0) / 100 + 3
//   reinforcement = baseAmount * (STATE_DATA +0x64[6] + 2) / 2
//
// The two original universal-binary slices have different selector-0 lookup
// tables. The requested slice is therefore mandatory and passed to the same
// safe GetUpParam aggregator used by the battle runtime.
[[nodiscard]] inline TurnEndReinforcementResult
calculateTurnEndReinforcementAmount(
    battle::NativeBattleSlice slice,
    std::int32_t stateIndex,
    const battle::BaseTypeOwnerRecords& bases,
    std::int32_t activeGoldMineCount) noexcept
{
    TurnEndReinforcementResult result{};
    result.stateIndex = stateIndex;
    result.goldMineCount = activeGoldMineCount;

    const auto getUpParam0 =
        battle::getUpParamForState(slice, stateIndex, 0, bases);
    if (!getUpParam0) {
        result.status =
            TurnEndReinforcementStatus::invalid_state_or_slice_or_get_up_data;
        return result;
    }

    result.getUpParam0 = *getUpParam0;
    const std::int64_t baseAmount =
        static_cast<std::int64_t>(*getUpParam0 / 100) + 3;
    const std::int64_t goldMineMultiplier =
        static_cast<std::int64_t>(activeGoldMineCount) + 2;
    const std::int64_t reinforcement =
        (baseAmount * goldMineMultiplier) / 2;

    if (baseAmount < std::numeric_limits<std::int32_t>::min() ||
        baseAmount > std::numeric_limits<std::int32_t>::max() ||
        reinforcement < std::numeric_limits<std::int32_t>::min() ||
        reinforcement > std::numeric_limits<std::int32_t>::max()) {
        result.status = TurnEndReinforcementStatus::arithmetic_out_of_range;
        return result;
    }

    result.baseAmount = static_cast<std::int32_t>(baseAmount);
    result.reinforcementAmount = static_cast<std::int32_t>(reinforcement);
    result.status = TurnEndReinforcementStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
