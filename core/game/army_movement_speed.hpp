#pragma once

#include "army_route_reservations.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace hills_and_rivers::game {

inline constexpr std::size_t kArmySpeedRouteSelectorCount = 4;

// ARMv6 and ARMv7 SetArmySpeed use the same four 16-byte rows. The two
// endpoint offsets are the signed words at row +8 and row +12.
inline constexpr std::array<std::array<std::int32_t, 2>,
    kArmySpeedRouteSelectorCount> kArmySpeedEndpointOffsets{{
        {{32, -9}},
        {{32, 72}},
        {{-9, 32}},
        {{72, 32}}
    }};

enum class ArmySpeedCalculationStatus {
    success,
    unconfigured_army_slot,
    invalid_source_base,
    invalid_target_base,
    invalid_direction_selector,
    invalid_chain_selector,
    invalid_owner_state,
    invalid_up_param_base_type,
    zero_effective_speed_parameter,
    zero_previous_progress_limit,
    signed_division_overflow
};

struct ArmySpeedCalculationResult {
    ArmySpeedCalculationStatus status{
        ArmySpeedCalculationStatus::invalid_source_base};
    std::int32_t distance{0};
    std::int32_t effectiveSpeedParameter{0};
    std::int32_t newProgress{0};
    std::int32_t newProgressLimit{0};
    std::int32_t newSegmentSpan{1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == ArmySpeedCalculationStatus::success;
    }
};

namespace army_movement_speed_detail {

[[nodiscard]] constexpr std::int32_t basePointX(
    std::int32_t baseIndex) noexcept {
    return 160 * (baseIndex % 10) + 240;
}

[[nodiscard]] constexpr std::int32_t basePointY(
    std::int32_t baseIndex) noexcept {
    return 144 * (baseIndex / 10) + 160;
}

[[nodiscard]] constexpr std::int32_t integerSquareRoot(
    std::uint32_t value) noexcept {
    std::uint32_t low = 0;
    std::uint32_t high = 4096;
    while (low + 1 < high) {
        const std::uint32_t mid = low + (high - low) / 2;
        if (static_cast<std::uint64_t>(mid) * mid <= value) {
            low = mid;
        } else {
            high = mid;
        }
    }
    return static_cast<std::int32_t>(low);
}

// ARM MUL keeps the low 32 bits. memcpy reinterprets those bits as signed
// without relying on an out-of-range unsigned-to-signed conversion.
[[nodiscard]] inline std::int32_t multiplyNativeInt32(
    std::int32_t left, std::int32_t right) noexcept {
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(left) *
        static_cast<std::uint32_t>(right);
    std::int32_t result = 0;
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

[[nodiscard]] inline std::int32_t addNativeInt32(
    std::int32_t value, std::int32_t amount) noexcept {
    const std::uint32_t resultBits =
        static_cast<std::uint32_t>(value) +
        static_cast<std::uint32_t>(amount);
    std::int32_t result = 0;
    std::memcpy(&result, &resultBits, sizeof(result));
    return result;
}

} // namespace army_movement_speed_detail

// getUpParam2 is the decoded GetUpParam(armyOwner,2) value. The owner's
// STATE_DATA +0x3C[0] timer is supplied separately until StateData ownership
// is part of MapRouteRuntime.
[[nodiscard]] inline ArmySpeedCalculationResult calculateSetArmySpeed(
    const ArmyRouteState& army,
    std::int32_t getUpParam2,
    std::int32_t speedBonusTimer0,
    bool resetRoute) noexcept
{
    ArmySpeedCalculationResult result{};

    if (army.sourceBaseIndex < 0 ||
        army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = ArmySpeedCalculationStatus::invalid_source_base;
        return result;
    }
    if (army.nextBaseIndex < 0 ||
        army.nextBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = ArmySpeedCalculationStatus::invalid_target_base;
        return result;
    }
    if (army.direction < 0 ||
        army.direction >= static_cast<std::int32_t>(kArmySpeedRouteSelectorCount)) {
        result.status = ArmySpeedCalculationStatus::invalid_direction_selector;
        return result;
    }
    if (army.chainIndex < 0 ||
        army.chainIndex >= static_cast<std::int32_t>(kArmySpeedRouteSelectorCount)) {
        result.status = ArmySpeedCalculationStatus::invalid_chain_selector;
        return result;
    }
    if (army.ownerStateIndex < 0 ||
        army.ownerStateIndex >= static_cast<std::int32_t>(kStateCount)) {
        result.status = ArmySpeedCalculationStatus::invalid_owner_state;
        return result;
    }

    const auto& sourceOffset =
        kArmySpeedEndpointOffsets[static_cast<std::size_t>(army.direction)];
    const auto& targetOffset =
        kArmySpeedEndpointOffsets[static_cast<std::size_t>(army.chainIndex)];

    // GetBasePoint(index,false) returns base coordinates plus Game+0x08/+0x0C.
    // These common Game offsets cancel when the two endpoints are subtracted.
    const std::int32_t sourceX =
        army_movement_speed_detail::basePointX(army.sourceBaseIndex) +
        sourceOffset[0];
    const std::int32_t sourceY =
        army_movement_speed_detail::basePointY(army.sourceBaseIndex) +
        sourceOffset[1];
    const std::int32_t targetX =
        army_movement_speed_detail::basePointX(army.nextBaseIndex) +
        targetOffset[0];
    const std::int32_t targetY =
        army_movement_speed_detail::basePointY(army.nextBaseIndex) +
        targetOffset[1];

    const std::int32_t dx = sourceX - targetX;
    const std::int32_t dy = sourceY - targetY;
    const std::int32_t absDx = dx < 0 ? -dx : dx;
    const std::int32_t absDy = dy < 0 ? -dy : dy;
    const std::uint64_t squaredDistance =
        static_cast<std::uint64_t>(absDx) * absDx +
        static_cast<std::uint64_t>(absDy) * absDy;

    // Across all 100 matrix indices and all four endpoint offsets,
    // dx^2+dy^2 <= 4,209,570 < 2^24. The VFP single-precision sum is exact;
    // VCVT.S32.F32 preserves it, and VSQRT/VCVT.S32.F64 gives floor(sqrt(sum)).
    constexpr std::uint64_t kMaxNativeSquaredDistance = 4209570;
    static_assert(kMaxNativeSquaredDistance < (1u << 24),
                  "native VFP integer distance must stay exactly representable");
    result.distance = army_movement_speed_detail::integerSquareRoot(
        static_cast<std::uint32_t>(squaredDistance));

    const std::int32_t bonus = speedBonusTimer0 > 0 ? 200 : 0;
    const std::int32_t effectiveSpeed =
        army_movement_speed_detail::addNativeInt32(getUpParam2, bonus);
    result.effectiveSpeedParameter = effectiveSpeed;
    if (effectiveSpeed == 0) {
        result.status =
            ArmySpeedCalculationStatus::zero_effective_speed_parameter;
        return result;
    }

    // R=trunc((31200+400*D)/192), L=max(3,trunc((100*R)/V)).
    const std::int32_t distanceNumerator =
        31200 + 400 * result.distance;
    const std::int32_t routeScale = distanceNumerator / 192;
    const std::int32_t candidateLimit =
        (100 * routeScale) / effectiveSpeed;
    const std::int32_t newLimit = candidateLimit > 2 ? candidateLimit : 3;
    result.newProgressLimit = newLimit;

    if (resetRoute) {
        result.newProgress = 0;
    } else {
        const std::int32_t oldLimit = army.movementProgress.progressLimit();
        if (oldLimit == 0) {
            result.status =
                ArmySpeedCalculationStatus::zero_previous_progress_limit;
            return result;
        }
        const std::int32_t wrappedProduct =
            army_movement_speed_detail::multiplyNativeInt32(
                army.movementProgress.rawValue(), newLimit);
        if (wrappedProduct == std::numeric_limits<std::int32_t>::min() &&
            oldLimit == -1) {
            result.status =
                ArmySpeedCalculationStatus::signed_division_overflow;
            return result;
        }
        result.newProgress = wrappedProduct / oldLimit;
    }

    // D is nonnegative, so native +0x24 denominator D+78 cannot be zero.
    const std::int32_t segmentCandidate =
        (39 * newLimit) / (result.distance + 78);
    result.newSegmentSpan = segmentCandidate > 0 ? segmentCandidate : 1;
    result.status = ArmySpeedCalculationStatus::success;
    return result;
}

// Commit only +0x1C/+0x20/+0x24, and only after the complete calculation works.
[[nodiscard]] inline ArmySpeedCalculationResult applySetArmySpeed(
    ArmyRouteState& army,
    std::int32_t getUpParam2,
    std::int32_t speedBonusTimer0,
    bool resetRoute) noexcept
{
    const ArmySpeedCalculationResult result = calculateSetArmySpeed(
        army, getUpParam2, speedBonusTimer0, resetRoute);
    if (!result) return result;

    army.movementProgress.restoreRawValues(
        result.newProgress,
        result.newProgressLimit,
        result.newSegmentSpan);
    return result;
}

} // namespace hills_and_rivers::game
