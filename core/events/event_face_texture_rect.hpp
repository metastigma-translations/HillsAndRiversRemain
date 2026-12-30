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

struct EventTextSpeakerNamePosition {
    float x{0.0F};
    float y{0.0F};
};

inline constexpr int kNativeEventTextStageWidth = 480;
inline constexpr int kNativeEventTextStageHeight = 320;
inline constexpr float kNativeEventTextFaceX = 4.0F;
inline constexpr float kNativeEventTextFaceY = 160.0F;
inline constexpr float kNativeEventTextFaceWidth = 124.0F;
inline constexpr float kNativeEventTextFaceHeight = 148.0F;
inline constexpr float kNativeEventTextSpeakerNameCenterX = 385.0F;
inline constexpr float kNativeEventTextSpeakerNameY = 184.0F;

// Paired ARMv6/ARMv7 EventText::show() stores zero to +0x20, and
// EventText::update() has no writer for that member. The active dialog thus
// uses the zero-offset native drawLeft() position after show().
[[nodiscard]] inline std::optional<EventFacePixelRect>
resolveNativeEventFaceDestination(
    int outputWidth, int outputHeight) noexcept {
    if (outputWidth <= 0 || outputHeight <= 0) return std::nullopt;
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return EventFacePixelRect{
        kNativeEventTextFaceX * scaleX,
        kNativeEventTextFaceY * scaleY,
        kNativeEventTextFaceWidth * scaleX,
        kNativeEventTextFaceHeight * scaleY
    };
}

[[nodiscard]] inline std::optional<EventTextSpeakerNamePosition>
resolveNativeEventSpeakerNamePosition(
    float renderedTextWidth, int outputWidth, int outputHeight) noexcept {
    if (outputWidth <= 0 || outputHeight <= 0 ||
        renderedTextWidth < 0.0F) {
        return std::nullopt;
    }
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return EventTextSpeakerNamePosition{
        (kNativeEventTextSpeakerNameCenterX - renderedTextWidth * 0.5F) * scaleX,
        kNativeEventTextSpeakerNameY * scaleY
    };
}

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
