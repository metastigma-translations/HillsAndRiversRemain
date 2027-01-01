#pragma once

// BASE_DATA::contain(const CGPoint&) projection from ARMv7.
#include "base_runtime_state.hpp"

#include <cmath>

namespace hills_and_rivers::game {

inline constexpr float kNativeBaseHitExtent = 128.0F;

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
