#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

namespace hills_and_rivers::game {

inline constexpr std::int32_t kBombLossCounterMaximum = 99999;

// Explicit Game fields consumed by Scene::Game::updateBombItem() / ArmyInit().
struct BombItemRuntimeRawFields {
    std::optional<std::uint8_t> animationFlag{}; // Game +0xA806
    std::optional<std::array<std::int32_t, 2>> lossCounters{}; // Game +0xA808/+0xA80C
    std::optional<std::int32_t> matchArmyIndex{}; // Game +0xA800, ArmyInit side effect
};

class BombItemRuntimeState {
public:
    using RawFields = BombItemRuntimeRawFields;

    [[nodiscard]] const RawFields& rawFields() const noexcept {
        return fields_;
    }

    void restoreRawFields(const RawFields& fields) noexcept {
        fields_ = fields;
    }

    [[nodiscard]] bool setAnimationFlag(std::uint8_t value) noexcept {
        fields_.animationFlag = value;
        return true;
    }

    [[nodiscard]] bool setLossCounters(
        const std::array<std::int32_t, 2>& values) noexcept {
        fields_.lossCounters = values;
        return true;
    }

    [[nodiscard]] bool setMatchArmyIndex(std::int32_t value) noexcept {
        fields_.matchArmyIndex = value;
        return true;
    }

private:
    RawFields fields_{};
};

enum class BombItemUpdateStatus {
    success,
    not_active,
    animation_not_ready,
    unknown_animation_flag,
    unknown_active_state,
    unknown_state_data,
    invalid_target_base,
    unknown_base_soldier_slot,
    unknown_dispatch_pool,
    unknown_battle_attacker,
    invalid_battle_attacker_state,
    unknown_battle_attacker_slot,
    unknown_loss_counters,
    unknown_sally_state,
    unknown_sally_team_index,
    invalid_sally_army,
    unknown_match_army_index
};

struct BombItemSlotUpdate {
    std::int32_t stateIndex{-1};
    std::int32_t baseIndex{-1};
    std::int32_t soldierSlot{-1};
    std::int32_t reduction{0};
    std::int32_t oldSoldiers{0};
    std::int32_t newSoldiers{0};
    std::int32_t oldDispatchPool{0};
    std::int32_t newDispatchPool{0};
    bool sallyPath{false};
    std::optional<std::int32_t> oldSallyArmySoldiers{};
    std::optional<std::int32_t> newSallyArmySoldiers{};
    bool sallyArmyInitialized{false};
};

struct BombItemUpdateResult {
    BombItemUpdateStatus status{BombItemUpdateStatus::not_active};
    std::array<std::int32_t, 4> targetBaseByState{{-1, -1, -1, -1}};
    std::vector<BombItemSlotUpdate> slotUpdates{};
    std::vector<std::int32_t> armyInitIndices{};
    std::size_t processedBombCount{0};
    bool animationFlagCleared{false};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == BombItemUpdateStatus::success;
    }
};

namespace bomb_item_detail {

[[nodiscard]] inline std::int32_t addNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t subtractNativeInt32(
    std::int32_t lhs, std::int32_t rhs) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(lhs) - static_cast<std::uint32_t>(rhs);
    std::int32_t result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t arithmeticShiftRight(
    std::int32_t value, unsigned shift) noexcept {
    if (shift == 0) return value;
    const std::uint32_t bits = static_cast<std::uint32_t>(value);
    std::uint32_t result = bits >> shift;
    if (value < 0) {
        result |= (~std::uint32_t{0}) << (32u - shift);
    }
    std::int32_t signedResult = 0;
    std::memcpy(&signedResult, &result, sizeof(signedResult));
    return signedResult;
}

// The original uses 32-bit ARM arithmetic, including wrap before ASR.
[[nodiscard]] inline std::int32_t initialReduction(
    std::int32_t firstSlotAndSallyArmy,
    std::int32_t variant) noexcept {
    switch (variant) {
    case 0: {
        const std::uint32_t signBit =
            static_cast<std::uint32_t>(firstSlotAndSallyArmy) >> 31;
        const std::int32_t rounded = addNativeInt32(
            firstSlotAndSallyArmy, static_cast<std::int32_t>(signBit));
        return arithmeticShiftRight(rounded, 1);
    }
    case 1: {
        const std::int32_t doubled = addNativeInt32(
            firstSlotAndSallyArmy, firstSlotAndSallyArmy);
        std::int32_t triple = addNativeInt32(
            doubled, firstSlotAndSallyArmy);
        if (triple < 0) triple = addNativeInt32(triple, 3);
        return arithmeticShiftRight(triple, 2);
    }
    case 2:
        return firstSlotAndSallyArmy;
    default:
        // Native code initializes the shared reduction to zero and leaves it
        // there for an unrecognized STATE_DATA +0x0C selector.
        return 0;
    }
}

[[nodiscard]] inline std::int32_t saturatingCounterAdd(
    std::int32_t current, std::int32_t amount) noexcept {
    const std::int32_t sum = addNativeInt32(current, amount);
    return sum > kBombLossCounterMaximum
        ? kBombLossCounterMaximum : sum;
}

[[nodiscard]] inline std::int32_t clampLowerBound(
    std::int32_t value, std::int32_t minimum) noexcept {
    return value < minimum ? minimum : value;
}

} // namespace bomb_item_detail

} // namespace hills_and_rivers::game
