#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

#include "native_map_view_transform.hpp"

namespace hills_and_rivers::game {

struct NativeDeferredMapTapPoint {
    float x{0.0F};
    float y{0.0F};
};

enum class NativeDeferredMapTapCaptureStatus {
    rejected,
    queued,
    double_tap
};

struct NativeDeferredMapTapCaptureResult {
    NativeDeferredMapTapCaptureStatus status{
        NativeDeferredMapTapCaptureStatus::rejected};
    std::optional<NativeDeferredMapTapPoint> point{};

    [[nodiscard]] explicit operator bool() const noexcept {
        return status != NativeDeferredMapTapCaptureStatus::rejected;
    }
};

// A result is delivered on the first update for which the incremented
// GamePlay tick counter is strictly greater than Manager FPS * 8 / 30.
// A second release while the old counter is still strictly below that
// adaptive threshold takes the native doubleTapEnd route instead.
class NativeDeferredMapTap {
public:
    void begin() noexcept {
        awaitingPoint_ = true;
        elapsedTicks_ = 0u;
        point_.reset();
    }

    [[nodiscard]] NativeDeferredMapTapCaptureResult capture(
        float x,
        float y,
        float doubleTapThreshold) noexcept {
        if (!awaitingPoint_ || !std::isfinite(x) || !std::isfinite(y) ||
            !std::isfinite(doubleTapThreshold) || doubleTapThreshold < 0.0F) {
            return {};
        }

        const NativeDeferredMapTapPoint point{x, y};
        if (point_.has_value()) {
            if (static_cast<float>(elapsedTicks_) < doubleTapThreshold) {
                point_.reset();
                elapsedTicks_ = 0u;
                return {
                    NativeDeferredMapTapCaptureStatus::double_tap,
                    point
                };
            }

            // The previous counter has reached the native non-double-tap
            // side of the comparison. Replace it with a fresh first tap;
            // the next admitted process update will age this new point.
            elapsedTicks_ = 0u;
        }

        point_ = point;
        return {NativeDeferredMapTapCaptureStatus::queued, std::nullopt};
    }

    [[nodiscard]] std::optional<NativeDeferredMapTapPoint>
    updateOneNativeTick(float doubleTapThreshold) noexcept {
        if (!awaitingPoint_ || !point_.has_value() ||
            !std::isfinite(doubleTapThreshold) || doubleTapThreshold < 0.0F) {
            return std::nullopt;
        }

        ++elapsedTicks_;
        if (!(static_cast<float>(elapsedTicks_) > doubleTapThreshold)) {
            return std::nullopt;
        }

        const auto result = point_;
        point_.reset();
        awaitingPoint_ = false;
        elapsedTicks_ = 0u;
        return result;
    }

    [[nodiscard]] bool isAwaitingPoint() const noexcept {
        return awaitingPoint_;
    }

    [[nodiscard]] bool hasPendingPoint() const noexcept {
        return point_.has_value();
    }

    [[nodiscard]] unsigned int elapsedNativeTicks() const noexcept {
        return elapsedTicks_;
    }

    void cancel() noexcept {
        point_.reset();
        awaitingPoint_ = false;
        elapsedTicks_ = 0u;
    }

private:
    std::optional<NativeDeferredMapTapPoint> point_{};
    unsigned int elapsedTicks_{0u};
    bool awaitingPoint_{false};
};

struct NativeMapViewZoomStep {
    float scale{0.5F};
    NativeMapViewPosition scroll{};
    std::uint8_t endpointFlagA688{0u};
    bool active{false};
};

// Native startZoom/updateZoom math over the exact worldToViewPos transform.
// The owner still applies setScrollLimit()/limitScroll() after each step; those
// four dynamic bound fields are supplied by the Game-specific map owner.
class NativeMapViewZoomCursor {
public:
    [[nodiscard]] bool start(
        std::int32_t mapIndex,
        float currentScale,
        NativeMapViewPosition currentScroll,
        NativeMapWorldPosition focus) noexcept {
        if (active_ || !std::isfinite(currentScale) ||
            currentScale < 0.5F || currentScale > 1.0F ||
            !std::isfinite(currentScroll.x) ||
            !std::isfinite(currentScroll.y) ||
            !std::isfinite(focus.x) || !std::isfinite(focus.y)) {
            return false;
        }
        const auto focusView = nativeWorldToMapViewPosition(
            mapIndex, currentScale, focus.x, focus.y);
        if (!focusView.has_value()) return false;

        mapIndex_ = mapIndex;
        scale_ = currentScale;
        direction_ = currentScale > 0.75F ? -1 : 1;
        focus_ = focus;
        anchor_ = {
            currentScroll.x - focusView->x,
            currentScroll.y - focusView->y
        };
        scroll_ = currentScroll;
        endpointFlagA688_ = 0u;
        active_ = true;
        return true;
    }

    [[nodiscard]] std::optional<NativeMapViewZoomStep>
    updateOneNativeTick() noexcept {
        if (!active_) return std::nullopt;

        const float candidate =
            scale_ + static_cast<float>(direction_) * 0.1F;
        const float nextScale = std::clamp(candidate, 0.5F, 1.0F);
        const auto focusView = nativeWorldToMapViewPosition(
            mapIndex_, nextScale, focus_.x, focus_.y);
        if (!focusView.has_value()) {
            cancel();
            return std::nullopt;
        }

        scale_ = nextScale;
        const NativeMapViewPosition unboundedScroll{
            anchor_.x + focusView->x,
            anchor_.y + focusView->y
        };
        const auto clampedScroll = nativeClampMapViewScroll(
            mapIndex_, scale_, unboundedScroll);
        if (!clampedScroll.has_value()) {
            cancel();
            return std::nullopt;
        }
        scroll_ = *clampedScroll;
        if ((direction_ < 0 && scale_ <= 0.5F) ||
            (direction_ > 0 && scale_ >= 1.0F)) {
            endpointFlagA688_ = direction_ < 0 ? 1u : 0u;
            active_ = false;
            direction_ = 0;
        }

        return NativeMapViewZoomStep{
            scale_, scroll_, endpointFlagA688_, active_
        };
    }

    [[nodiscard]] bool isActive() const noexcept { return active_; }
    [[nodiscard]] std::int32_t direction() const noexcept { return direction_; }
    [[nodiscard]] float scale() const noexcept { return scale_; }
    [[nodiscard]] NativeMapViewPosition scroll() const noexcept { return scroll_; }
    [[nodiscard]] std::uint8_t endpointFlagA688() const noexcept {
        return endpointFlagA688_;
    }

    void cancel() noexcept {
        active_ = false;
        direction_ = 0;
        mapIndex_ = -1;
        scale_ = 0.5F;
        focus_ = {};
        anchor_ = {};
        scroll_ = {};
        endpointFlagA688_ = 0u;
    }

private:
    std::int32_t mapIndex_{-1};
    std::int32_t direction_{0};
    float scale_{0.5F};
    NativeMapWorldPosition focus_{};
    NativeMapViewPosition anchor_{};
    NativeMapViewPosition scroll_{};
    std::uint8_t endpointFlagA688_{0u};
    bool active_{false};
};

// Native startZoom/updateZoom cursor. It advances once per eligible process
// update, not by wall-clock time or SDL render-frame delta.
class NativeDoubleTapZoomCursor {
public:
    [[nodiscard]] bool start(float currentScale) noexcept {
        if (active_ || !std::isfinite(currentScale) ||
            currentScale < kMinimumScale || currentScale > kMaximumScale) {
            return false;
        }
        direction_ = currentScale > 0.75F ? -1 : 1;
        active_ = true;
        return true;
    }

    [[nodiscard]] std::optional<float> updateOneNativeTick(
        float currentScale) noexcept {
        if (!active_ || !std::isfinite(currentScale)) return std::nullopt;

        const float candidate =
            currentScale + static_cast<float>(direction_) * 0.1F;
        const float nextScale =
            std::clamp(candidate, kMinimumScale, kMaximumScale);
        if ((direction_ < 0 && nextScale <= kMinimumScale) ||
            (direction_ > 0 && nextScale >= kMaximumScale)) {
            active_ = false;
            direction_ = 0;
        }
        return nextScale;
    }

    [[nodiscard]] bool isActive() const noexcept {
        return active_;
    }

    [[nodiscard]] std::int32_t direction() const noexcept {
        return direction_;
    }

    void cancel() noexcept {
        active_ = false;
        direction_ = 0;
    }

private:
    static constexpr float kMinimumScale = 0.5F;
    static constexpr float kMaximumScale = 1.0F;

    std::int32_t direction_{0};
    bool active_{false};
};

} // namespace hills_and_rivers::game
