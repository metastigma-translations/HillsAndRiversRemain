#pragma once

#include "../../core/events/event_face_coordinates.hpp"

#include <array>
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

struct EventTextFrameSlice {
    EventFacePixelRect source{};
    EventFacePixelRect destination{};
};

enum class NativeEventTextFrameMode {
    none,
    left,
    right
};

[[nodiscard]] inline NativeEventTextFrameMode
resolveNativeEventTextFrameMode(
    int eventTextMode, bool frameSuppressed = false) noexcept {
    if (frameSuppressed) return NativeEventTextFrameMode::none;
    if (eventTextMode == 0) return NativeEventTextFrameMode::left;
    if (eventTextMode == 1) return NativeEventTextFrameMode::right;
    return NativeEventTextFrameMode::none;
}

// Mirrors EventText+0x16. touchEnd() sets it only when advancing beyond the
// last queued EventData record; add()/show() clear it, while skip() sets it.
class NativeEventTextFrameVisibility final {
public:
    void show() noexcept { suppressed_ = false; }
    void add() noexcept { suppressed_ = false; }

    void touchEnd(bool hasNextEventDataRecord) noexcept {
        if (!hasNextEventDataRecord) {
            suppressed_ = true;
        }
    }

    void skip() noexcept { suppressed_ = true; }

    [[nodiscard]] bool suppressed() const noexcept {
        return suppressed_;
    }

private:
    bool suppressed_{false};
};

inline constexpr int kNativeEventTextStageWidth = 480;
inline constexpr int kNativeEventTextStageHeight = 320;
inline constexpr float kNativeEventTextFaceX = 4.0F;
inline constexpr float kNativeEventTextFaceY = 160.0F;
inline constexpr float kNativeEventTextFaceWidth = 124.0F;
inline constexpr float kNativeEventTextFaceHeight = 148.0F;
inline constexpr float kNativeEventTextSpeakerNameCenterX = 385.0F;
inline constexpr float kNativeEventTextSpeakerNameY = 184.0F;
inline constexpr float kNativeEventTextLeftFrameTopY = 172.0F;
inline constexpr float kNativeEventTextLeftFrameBodyY = 204.0F;
inline constexpr float kNativeEventTextRightFrameTopY = 21.0F;
inline constexpr float kNativeEventTextRightFrameBodyY = 53.0F;
inline constexpr float kNativeEventTextRightFaceX = 348.0F;
inline constexpr float kNativeEventTextRightFaceY = 9.0F;
inline constexpr float kNativeEventTextRightFaceWidth = 124.0F;
inline constexpr float kNativeEventTextRightFaceHeight = 148.0F;
inline constexpr float kNativeEventTextRightSpeakerNameCenterX = 95.0F;
inline constexpr float kNativeEventTextRightSpeakerNameY = 33.0F;

[[nodiscard]] inline std::optional<std::array<EventTextFrameSlice, 6>>
resolveNativeEventTextLeftFrameSlices(
    int outputWidth, int outputHeight, int eventTextOffset = 0) noexcept {
    if (outputWidth <= 0 || outputHeight <= 0) return std::nullopt;

    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    const float topY =
        (kNativeEventTextLeftFrameTopY - static_cast<float>(eventTextOffset)) *
        scaleY;
    const float bodyY =
        (kNativeEventTextLeftFrameBodyY - static_cast<float>(eventTextOffset)) *
        scaleY;

    // ARMv6 calls Texture::uv()/draw() directly with these rectangles.
    // ARMv7 sets up matching float operands but dispatches through different
    // helper targets; that call-target distinction remains explicit.
    return std::array<EventTextFrameSlice, 6>{{
        {{88.0F, 64.0F, 40.0F, 32.0F},
         {272.0F * scaleX, topY, 40.0F * scaleX, 32.0F * scaleY}},
        {{88.0F, 32.0F, 8.0F, 32.0F},
         {312.0F * scaleX, topY, 124.0F * scaleX, 32.0F * scaleY}},
        {{88.0F, 0.0F, 40.0F, 32.0F},
         {436.0F * scaleX, topY, 40.0F * scaleX, 32.0F * scaleY}},
        {{8.0F, 0.0F, 32.0F, 112.0F},
         {4.0F * scaleX, bodyY, 32.0F * scaleX, 112.0F * scaleY}},
        {{40.0F, 0.0F, 8.0F, 112.0F},
         {36.0F * scaleX, bodyY, 408.0F * scaleX, 112.0F * scaleY}},
        {{48.0F, 0.0F, 32.0F, 112.0F},
         {444.0F * scaleX, bodyY, 32.0F * scaleX, 112.0F * scaleY}}
    }};
}

[[nodiscard]] inline EventFacePixelRect nativeEventTextLeftFrameBounds(
    int outputWidth, int outputHeight, int eventTextOffset = 0) noexcept {
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return {
        4.0F * scaleX,
        (kNativeEventTextLeftFrameTopY - static_cast<float>(eventTextOffset)) * scaleY,
        472.0F * scaleX,
        144.0F * scaleY
    };
}

[[nodiscard]] inline EventFacePixelRect nativeEventTextLeftFrameBody(
    int outputWidth, int outputHeight, int eventTextOffset = 0) noexcept {
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return {
        36.0F * scaleX,
        (kNativeEventTextLeftFrameBodyY - static_cast<float>(eventTextOffset)) * scaleY,
        408.0F * scaleX,
        112.0F * scaleY
    };
}

[[nodiscard]] inline std::optional<std::array<EventTextFrameSlice, 6>>
resolveNativeEventTextRightFrameSlices(
    int outputWidth, int outputHeight) noexcept {
    if (outputWidth <= 0 || outputHeight <= 0) return std::nullopt;

    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    const float topY = kNativeEventTextRightFrameTopY * scaleY;
    const float bodyY = kNativeEventTextRightFrameBodyY * scaleY;

    // Paired ARMv6/ARMv7 CommonWindow::drawRightSentence() calls the same
    // Texture::uv()/draw() methods directly on both slices.
    return std::array<EventTextFrameSlice, 6>{{
        {{88.0F, 0.0F, 40.0F, 32.0F},
         {4.0F * scaleX, topY, 40.0F * scaleX, 32.0F * scaleY}},
        {{88.0F, 32.0F, 8.0F, 32.0F},
         {44.0F * scaleX, topY, 124.0F * scaleX, 32.0F * scaleY}},
        {{88.0F, 64.0F, 40.0F, 32.0F},
         {168.0F * scaleX, topY, 40.0F * scaleX, 32.0F * scaleY}},
        {{8.0F, 0.0F, 32.0F, 112.0F},
         {4.0F * scaleX, bodyY, 32.0F * scaleX, 112.0F * scaleY}},
        {{40.0F, 0.0F, 8.0F, 112.0F},
         {36.0F * scaleX, bodyY, 408.0F * scaleX, 112.0F * scaleY}},
        {{48.0F, 0.0F, 32.0F, 112.0F},
         {444.0F * scaleX, bodyY, 32.0F * scaleX, 112.0F * scaleY}}
    }};
}

[[nodiscard]] inline EventFacePixelRect nativeEventTextRightFrameBounds(
    int outputWidth, int outputHeight) noexcept {
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return {
        4.0F * scaleX,
        kNativeEventTextRightFrameTopY * scaleY,
        472.0F * scaleX,
        144.0F * scaleY
    };
}

[[nodiscard]] inline EventFacePixelRect nativeEventTextRightFrameBody(
    int outputWidth, int outputHeight) noexcept {
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return {
        36.0F * scaleX,
        kNativeEventTextRightFrameBodyY * scaleY,
        408.0F * scaleX,
        112.0F * scaleY
    };
}

[[nodiscard]] inline std::optional<EventFacePixelRect>
resolveNativeEventTextRightFaceDestination(
    int outputWidth, int outputHeight) noexcept {
    if (outputWidth <= 0 || outputHeight <= 0) return std::nullopt;
    const float scaleX = static_cast<float>(outputWidth) /
        static_cast<float>(kNativeEventTextStageWidth);
    const float scaleY = static_cast<float>(outputHeight) /
        static_cast<float>(kNativeEventTextStageHeight);
    return EventFacePixelRect{
        kNativeEventTextRightFaceX * scaleX,
        kNativeEventTextRightFaceY * scaleY,
        kNativeEventTextRightFaceWidth * scaleX,
        kNativeEventTextRightFaceHeight * scaleY
    };
}

[[nodiscard]] inline std::optional<EventTextSpeakerNamePosition>
resolveNativeEventRightSpeakerNamePosition(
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
        (kNativeEventTextRightSpeakerNameCenterX -
            renderedTextWidth * 0.5F) * scaleX,
        kNativeEventTextRightSpeakerNameY * scaleY
    };
}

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
