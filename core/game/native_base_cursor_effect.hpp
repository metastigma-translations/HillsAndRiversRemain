#pragma once

#include <cstdint>
#include <optional>

namespace hills_and_rivers::game {

struct NativeBaseCursorEffectTile {
    std::int32_t sourceX{0};
    std::int32_t sourceY{0};
    std::int32_t width{128};
    std::int32_t height{128};
};

// Script::drawBaseCursorEffect maps subtype 1..6 into the 4x2
// base_flash.png atlas: column=(subtype & 3), row=(subtype >> 2).
// The 128x128 cell size and origin are passed directly to Texture::uv.
[[nodiscard]] constexpr std::optional<NativeBaseCursorEffectTile>
nativeBaseCursorEffectTileForSubtype(std::int32_t subtype) noexcept {
    if (subtype < 1 || subtype > 6) return std::nullopt;
    const std::int32_t column = subtype & 3;
    const std::int32_t row = subtype >> 2;
    return NativeBaseCursorEffectTile{
        column * 128,
        row * 128,
        128,
        128
    };
}

} // namespace hills_and_rivers::game
