#pragma once

// Exact normalized MapView transform recovered from the original ARMv6/ARMv7
// Scene::Matrix table, six stage geometry tables and worldToViewPos VFP path.
// This is the native coordinate transform, not the SDL renderer's pixel scale.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace hills_and_rivers::game {

struct NativeMapViewPosition {
    float x{0.0F};
    float y{0.0F};
};

struct NativeMapWorldPosition {
    float x{0.0F};
    float y{0.0F};
};

struct NativeMapViewMatrixIndex {
    int x{0};
    int y{0};
};

struct NativeMapStageDimensions {
    int width{0};
    int height{0};
};

struct NativeMapTileRegion {
    int worldX{0};
    int worldY{0};
    int visibleWidth{0};
    int visibleHeight{0};
};

namespace native_map_view_detail {

inline constexpr std::array<NativeMapViewMatrixIndex, 40> kMatrix{{
    {5, 5}, {7, 7}, {5, 5}, {7, 7}, {7, 7}, {7, 7}, {7, 7}, {10, 10},
    {10, 10}, {10, 10}, {7, 7}, {10, 10}, {10, 10}, {7, 7}, {7, 7},
    {10, 10}, {7, 7}, {7, 7}, {10, 10}, {7, 10}, {5, 5}, {10, 10},
    {10, 10}, {6, 6}, {10, 7}, {9, 9}, {7, 7}, {8, 6}, {10, 10},
    {7, 9}, {5, 9}, {10, 10}, {7, 7}, {9, 7}, {7, 10}, {9, 7},
    {5, 10}, {8, 8}, {9, 10}, {7, 5}
}};

inline constexpr std::array<int, 11> kStageWidths{{
    0, 0, 0, 0, 0, 1247, 1407, 1567, 1727, 1877, 2047
}};

inline constexpr std::array<int, 11> kStageHeights{{
    0, 0, 0, 0, 0, 1023, 1215, 1311, 1471, 1599, 1759
}};

inline constexpr std::array<float, 11> kScrollMaxX{{
    0.0F, 0.0F, 0.0F, 0.0F, 0.0F, -3.2F, -3.85F, -4.5F, -5.2F, -5.86F, -6.53F
}};

inline constexpr std::array<float, 11> kScrollMaxY{{
    0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 4.48F, 5.6F, 6.2F, 7.2F, 7.94F, 9.0F
}};

inline constexpr std::array<float, 11> kScrollOffsetMaxX{{
    0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 4.2F, 4.84F, 5.5F, 6.21F, 7.0F, 7.53F
}};

inline constexpr std::array<float, 11> kScrollOffsetMaxY{{
    0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 5.6F, 6.6F, 7.2F, 8.2F, 9.0F, 10.0F
}};

struct Coefficients {
    float xIntercept{0.0F};
    float xCoefficient{0.0F};
    float yIntercept{0.0F};
    float yCoefficient{0.0F};
    float width{0.0F};
    float height{0.0F};
};

[[nodiscard]] inline std::optional<Coefficients> coefficients(
    int mapIndex, float scale) noexcept {
    if (mapIndex < 0 ||
        static_cast<std::size_t>(mapIndex) >= kMatrix.size() ||
        !std::isfinite(scale) || scale <= 0.0F) {
        return std::nullopt;
    }

    const NativeMapViewMatrixIndex matrix =
        kMatrix[static_cast<std::size_t>(mapIndex)];
    const auto validIndex = [](int index) noexcept {
        return index >= 0 &&
            static_cast<std::size_t>(index) < kStageWidths.size();
    };
    if (!validIndex(matrix.x) || !validIndex(matrix.y)) {
        return std::nullopt;
    }

    const int width = kStageWidths[static_cast<std::size_t>(matrix.x)];
    const int height = kStageHeights[static_cast<std::size_t>(matrix.y)];
    if (width <= 0 || height <= 0) return std::nullopt;

    // Preserve the instruction-order arithmetic from both ARM slices:
    // oneMinusScale, intercepts, maxima/offset terms, then normalized inputs.
    const float oneMinusScale = 1.0F - scale;
    const float xIntercept = -1.2F * oneMinusScale;
    const float xCoefficient =
        kScrollMaxX[static_cast<std::size_t>(matrix.x)] +
        kScrollOffsetMaxX[static_cast<std::size_t>(matrix.x)] *
            oneMinusScale - xIntercept;
    const float yIntercept = oneMinusScale;
    const float yCoefficient =
        (kScrollMaxY[static_cast<std::size_t>(matrix.y)] -
         kScrollOffsetMaxY[static_cast<std::size_t>(matrix.y)] *
             oneMinusScale) - oneMinusScale;

    if (!std::isfinite(xCoefficient) || !std::isfinite(yCoefficient) ||
        xCoefficient == 0.0F || yCoefficient == 0.0F) {
        return std::nullopt;
    }

    return Coefficients{
        xIntercept, xCoefficient, yIntercept, yCoefficient,
        static_cast<float>(width), static_cast<float>(height)
    };
}

} // namespace native_map_view_detail

[[nodiscard]] inline std::optional<NativeMapStageDimensions>
nativeMapStageDimensions(int mapIndex) noexcept {
    if (mapIndex < 0 ||
        static_cast<std::size_t>(mapIndex) >= native_map_view_detail::kMatrix.size()) {
        return std::nullopt;
    }
    const NativeMapViewMatrixIndex matrix =
        native_map_view_detail::kMatrix[static_cast<std::size_t>(mapIndex)];
    if (matrix.x < 0 || matrix.y < 0 ||
        static_cast<std::size_t>(matrix.x) >= native_map_view_detail::kStageWidths.size() ||
        static_cast<std::size_t>(matrix.y) >= native_map_view_detail::kStageHeights.size()) {
        return std::nullopt;
    }
    const int width =
        native_map_view_detail::kStageWidths[static_cast<std::size_t>(matrix.x)];
    const int height =
        native_map_view_detail::kStageHeights[static_cast<std::size_t>(matrix.y)];
    if (width <= 0 || height <= 0) return std::nullopt;
    return NativeMapStageDimensions{width, height};
}

[[nodiscard]] inline std::optional<NativeMapTileRegion>
nativeMapTileRegion(int mapIndex, int tileX, int tileY) noexcept {
    constexpr int tileSize = 512;
    constexpr int tileGridSize = 4;
    if (tileX < 0 || tileY < 0 ||
        tileX >= tileGridSize || tileY >= tileGridSize) {
        return std::nullopt;
    }
    const auto stage = nativeMapStageDimensions(mapIndex);
    if (!stage.has_value()) return std::nullopt;

    const int worldX = tileX * tileSize;
    const int worldY = tileY * tileSize;
    if (worldX >= stage->width || worldY >= stage->height) {
        return std::nullopt;
    }
    return NativeMapTileRegion{
        worldX,
        worldY,
        std::min(tileSize, stage->width - worldX),
        std::min(tileSize, stage->height - worldY)
    };
}

struct NativeMapScrollLimits {
    float lowerX{0.0F};
    float upperX{0.0F};
    float lowerY{0.0F};
    float upperY{0.0F};
};


// Exact Scene::Game::setScrollLimit(scale) writes to A668/A66C/A670/A674.
// A670 is getStageScrollMaxX() + getStageScrollOffsetMaxX()*(1-scale);
// A668 is -1.2*(1-scale); A66C is (1-scale);
// A674 is getStageScrollMaxY() - getStageScrollOffsetMaxY()*(1-scale).
[[nodiscard]] inline std::optional<NativeMapScrollLimits>
nativeMapViewScrollLimits(int mapIndex, float scale) noexcept {
    if (!std::isfinite(scale) || scale < 0.5F || scale > 1.0F) {
        return std::nullopt;
    }
    const auto c = native_map_view_detail::coefficients(mapIndex, scale);
    if (!c.has_value()) return std::nullopt;

    const NativeMapViewMatrixIndex matrix =
        native_map_view_detail::kMatrix[static_cast<std::size_t>(mapIndex)];
    const float oneMinusScale = 1.0F - scale;
    const auto xIndex = static_cast<std::size_t>(matrix.x);
    const auto yIndex = static_cast<std::size_t>(matrix.y);

    NativeMapScrollLimits limits{
        native_map_view_detail::kScrollMaxX[xIndex] +
            native_map_view_detail::kScrollOffsetMaxX[xIndex] *
                oneMinusScale,
        -1.2F * oneMinusScale,
        oneMinusScale,
        native_map_view_detail::kScrollMaxY[yIndex] -
            native_map_view_detail::kScrollOffsetMaxY[yIndex] *
                oneMinusScale
    };
    if (!std::isfinite(limits.lowerX) ||
        !std::isfinite(limits.upperX) ||
        !std::isfinite(limits.lowerY) ||
        !std::isfinite(limits.upperY) ||
        limits.lowerX > limits.upperX ||
        limits.lowerY > limits.upperY) {
        return std::nullopt;
    }
    return limits;
}

[[nodiscard]] inline std::optional<NativeMapViewPosition>
nativeClampMapViewScroll(
    int mapIndex,
    float scale,
    NativeMapViewPosition scroll) noexcept {
    if (!std::isfinite(scroll.x) || !std::isfinite(scroll.y)) {
        return std::nullopt;
    }
    const auto limits = nativeMapViewScrollLimits(mapIndex, scale);
    if (!limits.has_value()) return std::nullopt;
    return NativeMapViewPosition{
        std::clamp(scroll.x, limits->lowerX, limits->upperX),
        std::clamp(scroll.y, limits->lowerY, limits->upperY)
    };
}

struct NativeMapScrollResult {
    NativeMapViewPosition scroll{};
    bool changed{false};
};

// Game::scroll(current,previous): add screen-point delta / 200 to A648/A64C,
// then execute limitScroll(). The host supplies coordinates in native view
// points, not SDL output pixels.
[[nodiscard]] inline std::optional<NativeMapScrollResult>
nativeApplyMapScrollDelta(
    int mapIndex,
    float scale,
    NativeMapViewPosition currentScroll,
    float deltaScreenX,
    float deltaScreenY) noexcept {
    if (!std::isfinite(currentScroll.x) ||
        !std::isfinite(currentScroll.y) ||
        !std::isfinite(deltaScreenX) ||
        !std::isfinite(deltaScreenY)) {
        return std::nullopt;
    }
    const NativeMapViewPosition requested{
        currentScroll.x + deltaScreenX / 200.0F,
        currentScroll.y + deltaScreenY / 200.0F
    };
    const auto clamped = nativeClampMapViewScroll(
        mapIndex, scale, requested);
    if (!clamped.has_value()) return std::nullopt;
    return NativeMapScrollResult{
        *clamped,
        clamped->x != currentScroll.x || clamped->y != currentScroll.y
    };
}

// Native worldToViewPos: maps a BASE_DATA world point to normalized MapView
// scroll coordinates. Used by the original Script::mapScrollScript caller.
[[nodiscard]] inline std::optional<NativeMapViewPosition>
nativeWorldToMapViewPosition(
    int mapIndex, float scale, float worldX, float worldY) noexcept {
    if (!std::isfinite(worldX) || !std::isfinite(worldY)) {
        return std::nullopt;
    }
    const auto c = native_map_view_detail::coefficients(mapIndex, scale);
    if (!c.has_value()) return std::nullopt;

    const float normalizedX = worldX / c->width;
    const float normalizedY = worldY / c->height;
    const float viewX = c->xIntercept + c->xCoefficient * normalizedX;
    const float viewY = c->yIntercept + c->yCoefficient * normalizedY;
    if (!std::isfinite(viewX) || !std::isfinite(viewY)) return std::nullopt;
    return NativeMapViewPosition{viewX, viewY};
}

// Inverse of nativeWorldToMapViewPosition. Script::skip restores the saved
// normalized Game+A648/A64C position; this recovers the corresponding world
// point for the SDL host's world-space map camera.
[[nodiscard]] inline std::optional<NativeMapWorldPosition>
nativeMapViewToWorldPosition(
    int mapIndex, float scale, float viewX, float viewY) noexcept {
    if (!std::isfinite(viewX) || !std::isfinite(viewY)) {
        return std::nullopt;
    }
    const auto c = native_map_view_detail::coefficients(mapIndex, scale);
    if (!c.has_value()) return std::nullopt;

    const float worldX =
        (viewX - c->xIntercept) * c->width / c->xCoefficient;
    const float worldY =
        (viewY - c->yIntercept) * c->height / c->yCoefficient;
    if (!std::isfinite(worldX) || !std::isfinite(worldY)) return std::nullopt;
    return NativeMapWorldPosition{worldX, worldY};
}

} // namespace hills_and_rivers::game
