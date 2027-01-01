#pragma once

// Platform-neutral projection of Scene::Game::GetArmyPath() and
// GetArmyPoint(). The ARMv7 direction-table literal at 0x11018, the chain
// table literal at 0x1101C, and the target-segment table literal at 0x11020
// all resolve to the same effective base 0xFE3BC; their selector rows are
// therefore the same four signed (x,y) pairs used by SetArmySpeed.
// Coordinates omit the shared Game +0x08/+0x0C translation so the result
// remains in the same map-local coordinate space as BASE_DATA positions.

#include "army_movement_speed.hpp"

#include <cstdint>

namespace hills_and_rivers::game {

enum class NativeArmyPathSegment {
    source_exit,
    road_middle,
    target_entry
};

enum class NativeArmyPathStatus {
    success,
    invalid_source_base,
    invalid_target_base,
    invalid_direction_selector,
    invalid_chain_selector,
    invalid_segment_geometry
};

struct ArmyPathBasePoint {
    float x{0.0F};
    float y{0.0F};
};

struct NativeArmyPath {
    // GetArmyPath writes four floats in this order.
    float startX{0.0F};
    float startY{0.0F};
    float endX{0.0F};
    float endY{0.0F};
    NativeArmyPathSegment segment{NativeArmyPathSegment::source_exit};
};

struct NativeArmyPathResult {
    NativeArmyPathStatus status{NativeArmyPathStatus::invalid_source_base};
    NativeArmyPath path{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeArmyPathStatus::success;
    }
};

struct NativeArmyPoint {
    float x{0.0F};
    float y{0.0F};
};

struct NativeArmyPointResult {
    NativeArmyPathStatus status{NativeArmyPathStatus::invalid_source_base};
    NativeArmyPoint point{};
    NativeArmyPathSegment segment{NativeArmyPathSegment::source_exit};
    float progressFraction{0.0F};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status == NativeArmyPathStatus::success;
    }
};

namespace army_path_geometry_detail {

[[nodiscard]] inline ArmyPathBasePoint routeOffsetPoint(
    ArmyPathBasePoint base,
    std::int32_t selector) noexcept
{
    const auto& offset =
        kArmySpeedEndpointOffsets[static_cast<std::size_t>(selector)];
    return {
        base.x + static_cast<float>(offset[0]),
        base.y + static_cast<float>(offset[1])
    };
}

[[nodiscard]] inline ArmyPathBasePoint baseCenter(
    ArmyPathBasePoint base) noexcept
{
    // GetArmyPath uses GetBasePoint(index,false) + (32,32) for the
    // center endpoint of the source and destination bases.
    return {base.x + 32.0F, base.y + 32.0F};
}

} // namespace army_path_geometry_detail

// Mirrors the three branches in GetArmyPath(ARMY_DATA const&):
// progress < +0x24: source center -> source exit;
// progress < +0x20 - +0x24: source exit -> target entry;
// otherwise: target entry -> target center.
[[nodiscard]] inline NativeArmyPathResult calculateNativeArmyPath(
    const ArmyRouteState& army,
    ArmyPathBasePoint sourceBase,
    ArmyPathBasePoint targetBase) noexcept
{
    NativeArmyPathResult result{};

    if (army.sourceBaseIndex < 0 ||
        army.sourceBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
        result.status = NativeArmyPathStatus::invalid_source_base;
        return result;
    }

    const std::int64_t progress = army.movementProgress.rawValue();
    const std::int64_t segmentSpan = army.movementProgress.segmentSpan();
    const std::int64_t progressLimit = army.movementProgress.progressLimit();
    const auto sourceCenter =
        army_path_geometry_detail::baseCenter(sourceBase);

    if (progress < segmentSpan) {
        // Native GetArmyPath's source-exit branch reads only ARMY_DATA
        // source +0x0C and direction +0x10. It does not touch destination
        // +0x14 or chain +0x18 until the later route segments.
        if (army.direction < 0 ||
            army.direction >= static_cast<std::int32_t>(
                kArmySpeedRouteSelectorCount)) {
            result.status = NativeArmyPathStatus::invalid_direction_selector;
            return result;
        }
        const auto sourceExit =
            army_path_geometry_detail::routeOffsetPoint(sourceBase, army.direction);
        result.path = {
            sourceCenter.x, sourceCenter.y,
            sourceExit.x, sourceExit.y,
            NativeArmyPathSegment::source_exit
        };
    } else {
        if (army.nextBaseIndex < 0 ||
            army.nextBaseIndex >= static_cast<std::int32_t>(kBaseCount)) {
            result.status = NativeArmyPathStatus::invalid_target_base;
            return result;
        }
        if (army.chainIndex < 0 ||
            army.chainIndex >= static_cast<std::int32_t>(
                kArmySpeedRouteSelectorCount)) {
            result.status = NativeArmyPathStatus::invalid_chain_selector;
            return result;
        }

        const auto targetCenter =
            army_path_geometry_detail::baseCenter(targetBase);
        const auto targetEntry =
            army_path_geometry_detail::routeOffsetPoint(targetBase, army.chainIndex);

        if (progress < progressLimit - segmentSpan) {
            // The middle road segment uses both source direction and the
            // destination chain selector.
            if (army.direction < 0 ||
                army.direction >= static_cast<std::int32_t>(
                    kArmySpeedRouteSelectorCount)) {
                result.status = NativeArmyPathStatus::invalid_direction_selector;
                return result;
            }
            const auto sourceExit =
                army_path_geometry_detail::routeOffsetPoint(
                    sourceBase, army.direction);
            result.path = {
                sourceExit.x, sourceExit.y,
                targetEntry.x, targetEntry.y,
                NativeArmyPathSegment::road_middle
            };
        } else {
            // The target-entry segment uses only destination chain +0x18.
            result.path = {
                targetEntry.x, targetEntry.y,
                targetCenter.x, targetCenter.y,
                NativeArmyPathSegment::target_entry
            };
        }
    }

    result.status = NativeArmyPathStatus::success;
    return result;
}

// Mirrors GetArmyPoint(ARMY_DATA const&): negative progress returns the first
// GetArmyPath endpoint; otherwise interpolate along the currently active
// source/road/target segment with the native per-segment progress fraction.
// The ratio is not clamped, matching the native float divide/add sequence.
[[nodiscard]] inline NativeArmyPointResult calculateNativeArmyPoint(
    const ArmyRouteState& army,
    ArmyPathBasePoint sourceBase,
    ArmyPathBasePoint targetBase) noexcept
{
    NativeArmyPointResult result{};
    const NativeArmyPathResult path = calculateNativeArmyPath(
        army, sourceBase, targetBase);
    if (!path) {
        result.status = path.status;
        return result;
    }

    result.segment = path.path.segment;
    const std::int64_t progress = army.movementProgress.rawValue();
    if (progress < 0) {
        result.point = {path.path.startX, path.path.startY};
        result.progressFraction = 0.0F;
        result.status = NativeArmyPathStatus::success;
        return result;
    }

    const std::int64_t segmentSpan = army.movementProgress.segmentSpan();
    const std::int64_t progressLimit = army.movementProgress.progressLimit();
    std::int64_t numerator = 0;
    std::int64_t denominator = 0;

    if (progress < segmentSpan) {
        numerator = progress;
        denominator = segmentSpan;
    } else if (progress < progressLimit - segmentSpan) {
        numerator = progress - segmentSpan;
        denominator = progressLimit - 2 * segmentSpan;
    } else {
        numerator = progress - (progressLimit - segmentSpan);
        denominator = segmentSpan;
    }

    if (denominator == 0) {
        result.status = NativeArmyPathStatus::invalid_segment_geometry;
        return result;
    }

    const float fraction =
        static_cast<float>(numerator) / static_cast<float>(denominator);
    result.progressFraction = fraction;
    result.point = {
        path.path.startX +
            (path.path.endX - path.path.startX) * fraction,
        path.path.startY +
            (path.path.endY - path.path.startY) * fraction
    };
    result.status = NativeArmyPathStatus::success;
    return result;
}

} // namespace hills_and_rivers::game
