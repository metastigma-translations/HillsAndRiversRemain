#pragma once

// BASE_DATA::contain(const CGPoint&) projection from ARMv7.
#include "base_runtime_state.hpp"
#include "map_navigation.hpp"

#include <cmath>

namespace hills_and_rivers::game {

inline constexpr float kNativeBaseHitExtent = 128.0F;

inline constexpr float kNativeBaseArrowExtent = 64.0F;

enum class NativeBaseArrowDirection : std::int32_t {
    up = 0,
    down = 1,
    left = 2,
    right = 3
};

[[nodiscard]] inline std::optional<NativeBaseArrowDirection>
nativeBaseDataArrowAtWorldPoint(
    const BaseRuntimeRecord& base,
    float worldX,
    float worldY) noexcept {
    if (!base.occupied() || !base.nativePosition84_88.has_value() ||
        !std::isfinite(worldX) || !std::isfinite(worldY)) {
        return std::nullopt;
    }

    const float x = base.nativePosition84_88->worldX84;
    const float y = base.nativePosition84_88->worldY88;
    struct ArrowRect {
        NativeBaseArrowDirection direction;
        float offsetX;
        float offsetY;
    };
    // These are the four literal origin offsets and common 64x64 tap extents
    // used by Game::isTapUp/Down/Left/RightArrow on ARMv7. Native direction
    // slots are ordered Up, Down, Left, Right at the singleTapEnd call sites.
    constexpr ArrowRect arrows[] = {
        {NativeBaseArrowDirection::up, 32.0F, -64.0F},
        {NativeBaseArrowDirection::down, 32.0F, 80.0F},
        {NativeBaseArrowDirection::left, -32.0F, 32.0F},
        {NativeBaseArrowDirection::right, 88.0F, 32.0F}
    };
    for (const ArrowRect& arrow : arrows) {
        const float left = x + arrow.offsetX;
        const float top = y + arrow.offsetY;
        if (worldX >= left && worldX < left + kNativeBaseArrowExtent &&
            worldY >= top && worldY < top + kNativeBaseArrowExtent) {
            return arrow.direction;
        }
    }
    return std::nullopt;
}

[[nodiscard]] inline bool nativeBaseDataContainsWorldPoint(
    const BaseRuntimeRecord& base,
    float worldX,
    float worldY) noexcept {
    if (!base.occupied() || !base.nativePosition84_88.has_value() ||
        !std::isfinite(worldX) || !std::isfinite(worldY)) {
        return false;
    }

    const float left = base.nativePosition84_88->worldX84;
    const float top = base.nativePosition84_88->worldY88;
    // BASE_DATA::contain builds CGRect(origin=+0x84/+0x88,size=128x128)
    // and calls CGRectContainsPoint. Preserve the native half-open extent.
    return worldX >= left && worldX < left + kNativeBaseHitExtent &&
        worldY >= top && worldY < top + kNativeBaseHitExtent;
}

} // namespace hills_and_rivers::game
