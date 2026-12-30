#pragma once

#include "../../core/events/event_face_coordinates.hpp"

#include <optional>

namespace hills_and_rivers::events {

struct EventFacePixelRect {
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
};

// Convert the native normalized texture crop into an SDL source rectangle.
// Invalid/out-of-bounds native crops are omitted rather than clamped to a
// different portrait cell.
[[nodiscard]] inline std::optional<EventFacePixelRect>
resolveEventFacePixelRect(
    const EventFaceCoordinateRect& normalized,
    int textureWidth,
    int textureHeight) noexcept {
    if (textureWidth <= 0 || textureHeight <= 0 ||
        normalized.width <= 0.0F || normalized.height <= 0.0F) {
        return std::nullopt;
    }

    const float x = normalized.x * static_cast<float>(textureWidth);
    const float y = normalized.y * static_cast<float>(textureHeight);
    const float width = normalized.width * static_cast<float>(textureWidth);
    const float height = normalized.height * static_cast<float>(textureHeight);
    if (x < 0.0F || y < 0.0F ||
        x + width > static_cast<float>(textureWidth) ||
        y + height > static_cast<float>(textureHeight)) {
        return std::nullopt;
    }
    return EventFacePixelRect{x, y, width, height};
}

} // namespace hills_and_rivers::events
