#pragma once

// Native Script::CheckBaseEvent predicate over the owned runtime BASE_DATA.
// EventCheck still owns descriptor scanning/queue semantics; this helper only
// evaluates the type-2 rectangle and selector-specific predicate.

#include "script_event_runtime.hpp"
#include "../game/map_route_runtime.hpp"
#include "../game/map_event_geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace hills_and_rivers::script {

struct CheckBaseEventEvaluation {
    std::optional<bool> matched{};
    std::optional<std::int32_t> gridX{};
    std::optional<std::int32_t> gridY{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return matched.has_value();
    }
};

namespace check_base_event_detail {

[[nodiscard]] inline bool insideRectangle(
    std::int32_t x,
    std::int32_t y,
    std::int32_t left,
    std::int32_t top,
    std::int32_t width,
    std::int32_t height) noexcept
{
    const std::int64_t right =
        static_cast<std::int64_t>(left) + width;
    const std::int64_t bottom =
        static_cast<std::int64_t>(top) + height;
    return x >= left && static_cast<std::int64_t>(x) < right &&
           y >= top && static_cast<std::int64_t>(y) < bottom;
}

[[nodiscard]] inline std::int32_t gridX(
    std::int32_t baseIndex) noexcept {
    return 3 * (baseIndex % 10) + 1;
}

[[nodiscard]] inline std::int32_t gridY(
    std::int32_t baseIndex) noexcept {
    return 3 * (baseIndex / 10) + 1;
}

} // namespace check_base_event_detail

// Mirrors the paired ARMv6/ARMv7 CheckBaseEvent contract documented in
// MAP_EVENT_NOTES.md. +18 is already matched by ScriptEventRuntime before this
// helper is called. Selector 2 (SetArmyMove/ArmyArrival) uses only the
// rectangle predicate; selectors 3/4/5/6 add their documented filters.
[[nodiscard]] inline CheckBaseEventEvaluation evaluateCheckBaseEvent(
    const ScriptEventDescriptorState& descriptor,
    const ScriptEventCheckRequest& request,
    const game::MapRouteRuntime& mapRuntime) noexcept
{
    CheckBaseEventEvaluation result{};
    if (request.eventType != 2 ||
        !descriptor.rawDescriptorBytes.has_value()) {
        return result;
    }

    const ScriptEventDescriptorRaw& raw =
        *descriptor.rawDescriptorBytes;
    const std::int32_t baseIndex = request.predicateValue;
    if (baseIndex < 0 ||
        baseIndex >= static_cast<std::int32_t>(game::kBaseCount)) {
        result.matched = false;
        return result;
    }

    // Native integer division/remainder are signed and truncate toward zero.
    const std::int32_t x =
        check_base_event_detail::gridX(baseIndex);
    const std::int32_t y =
        check_base_event_detail::gridY(baseIndex);
    result.gridX = x;
    result.gridY = y;

    const std::int32_t left =
        script_event_expression_detail::readSignedByte(raw[2]);
    const std::int32_t top =
        script_event_expression_detail::readSignedByte(raw[3]);
    const std::int32_t width =
        script_event_expression_detail::readSignedByte(raw[4]);
    const std::int32_t height =
        script_event_expression_detail::readSignedByte(raw[5]);
    if (!check_base_event_detail::insideRectangle(
            x, y, left, top, width, height)) {
        result.matched = false;
        return result;
    }

    const std::int32_t selector =
        script_event_expression_detail::readSignedByte(raw[18]);
    switch (selector) {
    case 3: {
        const std::int32_t highNibble =
            (request.auxiliaryValue >> 4) & 0x0F;
        const std::int32_t lowNibble =
            request.auxiliaryValue & 0x0F;
        const std::int32_t expectedHigh =
            script_event_expression_detail::readSignedByte(raw[19]);
        const std::int32_t expectedLow =
            script_event_expression_detail::readSignedByte(raw[20]);
        result.matched =
            (expectedHigh == 5 || expectedHigh == highNibble) &&
            (expectedLow == 5 || expectedLow == lowNibble);
        return result;
    }
    case 4:
    case 5: {
        const std::int32_t expected =
            script_event_expression_detail::readSignedByte(raw[19]);
        result.matched = expected == 4 ||
            expected == request.auxiliaryValue;
        return result;
    }
    case 6: {
        const std::int32_t rawOwnerFilter =
            script_event_expression_detail::readSignedByte(raw[19]);
        const std::int32_t ownerFilter = rawOwnerFilter == 4
            ? request.auxiliaryValue
            : rawOwnerFilter;
        for (std::size_t index = 0; index < game::kBaseCount; ++index) {
            const game::BaseRuntimeRecord* base =
                mapRuntime.baseRuntime().base(static_cast<std::int32_t>(index));
            if (base == nullptr || !base->occupied()) continue;
            if (!check_base_event_detail::insideRectangle(
                    check_base_event_detail::gridX(
                        static_cast<std::int32_t>(index)),
                    check_base_event_detail::gridY(
                        static_cast<std::int32_t>(index)),
                    left, top, width, height)) {
                continue;
            }
            // Native Game::isBaseUser compares BASE_DATA +0x04 directly.
            if (base->ownerStateIndex != ownerFilter) {
                result.matched = false;
                return result;
            }
        }
        result.matched = true;
        return result;
    }
    default:
        // Native default switch branch returns true after the rectangle test.
        result.matched = true;
        return result;
    }
}


struct CheckAreaEventEvaluation {
    std::optional<bool> matched{};
    std::optional<std::int32_t> armySlot{};
    // These writes occur on the geometry/owner-qualified path even when
    // +0x20 duplicate suppression makes the CheckAreaEvent result false.
    std::optional<std::int32_t> armyEventValueWrite{};
    std::optional<std::int32_t> eventArmyIndexWrite{};
    std::optional<game::NativeArmyPoint> armyPoint{};
    std::optional<game::NativeMapEventPosition> eventPosition{};
    std::optional<game::NativeMapChipDimensions> chipDimensions{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return matched.has_value();
    }
};

namespace check_area_event_detail {

[[nodiscard]] inline bool insideRelativeRectangle(
    float x,
    float y,
    std::int32_t width,
    std::int32_t height,
    std::int32_t chipWidth,
    std::int32_t chipHeight) noexcept
{
    const float maxX = static_cast<float>(
        static_cast<std::int64_t>(width) * chipWidth);
    const float maxY = static_cast<float>(
        static_cast<std::int64_t>(height) * chipHeight);
    return x >= 0.0F && x < maxX && y >= 0.0F && y < maxY;
}

} // namespace check_area_event_detail

// Mirrors Script::CheckAreaEvent(eventIndex,armyIndex): GetEventPos from the
// descriptor's -1-adjusted grid anchor, GetArmyPoint from the owned route row,
// native chip-sized half-open extents, owner filter, +0x28 duplicate marker,
// and Game +0xA800 event-army attribution.
[[nodiscard]] inline CheckAreaEventEvaluation evaluateCheckAreaEvent(
    std::size_t eventIndex,
    const ScriptEventDescriptorState& descriptor,
    const ScriptEventCheckRequest& request,
    const game::MapRouteRuntime& mapRuntime,
    std::optional<std::int32_t> mapStageIndexA7E0) noexcept
{
    CheckAreaEventEvaluation result{};
    if (request.eventType != 3 ||
        !descriptor.rawDescriptorBytes.has_value()) {
        return result;
    }
    if (eventIndex > static_cast<std::size_t>(
            std::numeric_limits<std::int32_t>::max())) {
        return result;
    }

    const std::int32_t armySlot = request.predicateValue;
    if (armySlot < 0 ||
        armySlot >= static_cast<std::int32_t>(game::kNativeArmyDataRecordCount)) {
        result.matched = false;
        return result;
    }
    const game::ArmyRouteState* army =
        mapRuntime.armyRoute(static_cast<std::size_t>(armySlot));
    if (army == nullptr) return result;
    result.armySlot = armySlot;

    if (!mapStageIndexA7E0.has_value()) return result;
    const auto dimensions =
        game::calculateNativeMapChipDimensions(*mapStageIndexA7E0);
    if (!dimensions.has_value()) return result;
    result.chipDimensions = *dimensions;

    const ScriptEventDescriptorRaw& raw =
        *descriptor.rawDescriptorBytes;
    const std::int32_t gridX =
        script_event_expression_detail::readSignedByte(raw[2]) - 1;
    const std::int32_t gridY =
        script_event_expression_detail::readSignedByte(raw[3]) - 1;
    const std::int32_t width =
        script_event_expression_detail::readSignedByte(raw[4]);
    const std::int32_t height =
        script_event_expression_detail::readSignedByte(raw[5]);

    const game::NativeMapEventPosition eventPosition =
        game::calculateNativeMapEventPosition(
            mapRuntime, gridX, gridY);
    result.eventPosition = eventPosition;

    const game::NativeArmyPointResult armyPoint =
        mapRuntime.nativeArmyPoint(static_cast<std::size_t>(armySlot));
    if (!armyPoint) return result;
    result.armyPoint = armyPoint.point;

    const float relativeX = armyPoint.point.x - eventPosition.x;
    const float relativeY = armyPoint.point.y - eventPosition.y;
    const bool inside =
        check_area_event_detail::insideRelativeRectangle(
            relativeX, relativeY, width, height,
            dimensions->width, dimensions->height);

    const std::int32_t ownerFilter =
        script_event_expression_detail::readSignedByte(raw[19]);
    const bool ownerMatches =
        ownerFilter == 4 || ownerFilter == army->ownerStateIndex;

    if (!inside || !ownerMatches) {
        result.matched = false;
        result.armyEventValueWrite = -1;
        return result;
    }

    const std::int32_t eventValue =
        static_cast<std::int32_t>(eventIndex);
    result.armyEventValueWrite = eventValue;
    result.eventArmyIndexWrite = armySlot;

    const std::int32_t duplicateFlag =
        script_event_expression_detail::readSignedByte(raw[20]);
    const bool duplicate = duplicateFlag == 1 &&
        mapRuntime.armyEventValue(static_cast<std::size_t>(armySlot)) ==
            std::optional<std::int32_t>{eventValue};
    result.matched = !duplicate;
    return result;
}

} // namespace hills_and_rivers::script
