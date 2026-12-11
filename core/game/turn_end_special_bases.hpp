#pragma once

// Runtime result and machine-width arithmetic for the unconditional
// turnEndFort() then turnEndGoldMine() processors.

#include "map_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hills_and_rivers::game {

enum class TurnEndSpecialBaseTransitionStatus {
    success,
    invalid_owner_state,
    missing_turn_counter24,
    missing_state_type_counter
};

struct TurnEndSpecialBaseTransitionResult {
    TurnEndSpecialBaseTransitionStatus status{
        TurnEndSpecialBaseTransitionStatus::success};
    std::array<std::int32_t,kBaseCount> fortTransformedBaseIndices{};
    std::size_t fortTransformCount{0};
    std::array<std::int32_t,kBaseCount> goldMineTransformedBaseIndices{};
    std::size_t goldMineTransformCount{0};
    std::size_t fortPopupSetInRequestCount{0};
    std::size_t fortSoundEffect15RequestCount{0};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == TurnEndSpecialBaseTransitionStatus::success;
    }
};

namespace turn_end_special_base_detail {

// Native ADD stores the low 32 bits. Preserve the ARM signed bit pattern
// without invoking C++ signed-overflow undefined behavior.
[[nodiscard]] inline std::int32_t addOneNativeInt32(
    std::int32_t value) noexcept {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(value) + std::uint32_t{1};
    std::int32_t result = 0;
    static_assert(sizeof(result) == sizeof(bits),
                  "native 32-bit arithmetic requires 32-bit int storage");
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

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

} // namespace turn_end_special_base_detail

} // namespace hills_and_rivers::game
