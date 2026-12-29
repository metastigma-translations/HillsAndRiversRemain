#pragma once

// Exact Free Map projection of Game::getChipWidth/getChipHeight and
// Script::getEventPos. These helpers use the same StageMatrix selector already
// owned by GameEngineRuntime (+0xA7E0), and BASE_DATA positions for the 3x3
// event grid. No screen/camera transform is applied here.

#include "map_route_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct NativeMapChipDimensions {
    std::int32_t width{0};
    std::int32_t height{0};
    std::int32_t widthTableIndex{-1};
    std::int32_t heightTableIndex{-1};

    [[nodiscard]] explicit operator bool() const noexcept {
        return width > 0 && height > 0;
    }
};

struct NativeMapEventPosition {
    float x{0.0F};
    float y{0.0F};
};

namespace native_map_event_geometry_detail {

inline constexpr std::array<std::array<std::int32_t, 2>, 40>
kStageMatrix{{
    {{5,5}}, {{7,7}}, {{5,5}}, {{7,7}}, {{7,7}},
    {{7,7}}, {{7,7}}, {{10,10}}, {{10,10}}, {{10,10}},
    {{7,7}}, {{10,10}}, {{10,10}}, {{7,7}}, {{7,7}},
    {{10,10}}, {{7,7}}, {{7,7}}, {{10,10}}, {{7,10}},
    {{5,5}}, {{10,10}}, {{10,10}}, {{6,6}}, {{10,7}},
    {{9,9}}, {{7,7}}, {{8,6}}, {{10,10}}, {{7,9}},
    {{5,9}}, {{10,10}}, {{7,7}}, {{9,7}}, {{7,10}},
    {{9,7}}, {{5,10}}, {{8,8}}, {{9,10}}, {{7,5}}
}};

inline constexpr std::array<std::int32_t, 11> kStageSizeX{{
    0, 0, 0, 0, 0, 1247, 1407, 1567, 1727, 1877, 2047
}};

inline constexpr std::array<std::int32_t, 11> kStageSizeY{{
    0, 0, 0, 0, 0, 1023, 1215, 1311, 1471, 1599, 1759
}};

[[nodiscard]] inline NativeMapEventPosition basePoint(
    const MapRouteRuntime& mapRuntime,
    std::int32_t column,
    std::int32_t row) noexcept
{
    if (column < 0 || column >= 10 || row < 0 || row >= 10) {
        // Script::getBasePos returns exactly (0,0) when no BASE_DATA record
        // matches the requested native +0x7C/+0x80 coordinates.
        return {};
    }
    const std::int32_t baseIndex = row * 10 + column;
    const auto position = mapRuntime.baseNativePosition(baseIndex);
    if (!position.has_value()) return {};
    return {position->worldX84, position->worldY88};
}

} // namespace native_map_event_geometry_detail

// Mirrors Game::getChipWidth()/getChipHeight():
// int((float(StageSize) / float(MatrixIndex * 192)) * 32.0f).
// The final ARM VCVT.S32.F32 truncates toward zero. Matrix indices 0..4
// contain zero stage-size values and therefore have no valid chip dimension.
[[nodiscard]] inline std::optional<NativeMapChipDimensions>
calculateNativeMapChipDimensions(std::int32_t mapStageIndex) noexcept
{
    if (mapStageIndex < 0 ||
        mapStageIndex >= static_cast<std::int32_t>(
            native_map_event_geometry_detail::kStageMatrix.size())) {
        return std::nullopt;
    }

    const auto indices =
        native_map_event_geometry_detail::kStageMatrix[
            static_cast<std::size_t>(mapStageIndex)];
    const std::int32_t widthIndex = indices[0];
    const std::int32_t heightIndex = indices[1];
    if (widthIndex < 0 || widthIndex >= 11 ||
        heightIndex < 0 || heightIndex >= 11) {
        return std::nullopt;
    }

    const std::int32_t mobileWidth = widthIndex * 192;
    const std::int32_t mobileHeight = heightIndex * 192;
    const std::int32_t stageWidth =
        native_map_event_geometry_detail::kStageSizeX[
            static_cast<std::size_t>(widthIndex)];
    const std::int32_t stageHeight =
        native_map_event_geometry_detail::kStageSizeY[
            static_cast<std::size_t>(heightIndex)];
    if (mobileWidth == 0 || mobileHeight == 0 ||
        stageWidth == 0 || stageHeight == 0) {
        return std::nullopt;
    }

    const float widthRatio =
        static_cast<float>(stageWidth) / static_cast<float>(mobileWidth);
    const float heightRatio =
        static_cast<float>(stageHeight) / static_cast<float>(mobileHeight);
    const auto chipWidth = static_cast<std::int32_t>(widthRatio * 32.0F);
    const auto chipHeight = static_cast<std::int32_t>(heightRatio * 32.0F);
    if (chipWidth <= 0 || chipHeight <= 0) return std::nullopt;

    return NativeMapChipDimensions{
        chipWidth, chipHeight, widthIndex, heightIndex
    };
}

// Mirrors Script::getEventPos(x,y):
// q = trunc_toward_zero(coord / 3), remainder = coord - 3*q;
// anchor = getBasePos(qX,qY);
// eventPos = anchor + ((getBasePos(1,1)-getBasePos(0,0))/3) * remainder.
// getBasePos scans BASE_DATA +0x7C/+0x80 and returns +0x84/+0x88 or (0,0).
[[nodiscard]] inline NativeMapEventPosition calculateNativeMapEventPosition(
    const MapRouteRuntime& mapRuntime,
    std::int32_t x,
    std::int32_t y) noexcept
{
    const std::int32_t baseColumn = x / 3;
    const std::int32_t baseRow = y / 3;
    const std::int32_t remainderX = x - baseColumn * 3;
    const std::int32_t remainderY = y - baseRow * 3;

    const NativeMapEventPosition anchor =
        native_map_event_geometry_detail::basePoint(
            mapRuntime, baseColumn, baseRow);
    const NativeMapEventPosition base00 =
        native_map_event_geometry_detail::basePoint(mapRuntime, 0, 0);
    const NativeMapEventPosition base11 =
        native_map_event_geometry_detail::basePoint(mapRuntime, 1, 1);

    const float chipStepX = (base11.x - base00.x) / 3.0F;
    const float chipStepY = (base11.y - base00.y) / 3.0F;
    return {
        anchor.x + chipStepX * static_cast<float>(remainderX),
        anchor.y + chipStepY * static_cast<float>(remainderY)
    };
}

} // namespace hills_and_rivers::game
