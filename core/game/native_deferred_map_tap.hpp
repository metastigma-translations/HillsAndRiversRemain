#pragma once

#include <cmath>
#include <optional>

namespace hills_and_rivers::game {

struct NativeDeferredMapTapPoint {
    float x{0.0F};
    float y{0.0F};
};

// Process 15 waits for the TextWindow to be dismissed, then captures a
// separate map point and forwards it once from the next process update through
// the ordinary singleTapEnd path. Process 16 uses its own destination handler.
class NativeDeferredMapTap {
public:
    void begin() noexcept {
        awaitingPoint_ = true;
        point_.reset();
    }

    [[nodiscard]] bool capture(float x, float y) noexcept {
        if (!awaitingPoint_ || !std::isfinite(x) || !std::isfinite(y)) {
            return false;
        }
        point_ = NativeDeferredMapTapPoint{x, y};
        return true;
    }

    [[nodiscard]] std::optional<NativeDeferredMapTapPoint>
    consumeOnNextNativeUpdate() noexcept {
        if (!awaitingPoint_ || !point_.has_value()) {
            return std::nullopt;
        }
        const auto result = point_;
        point_.reset();
        awaitingPoint_ = false;
        return result;
    }

    [[nodiscard]] bool isAwaitingPoint() const noexcept {
        return awaitingPoint_;
    }

    [[nodiscard]] bool hasPendingPoint() const noexcept {
        return point_.has_value();
    }

    void cancel() noexcept {
        point_.reset();
        awaitingPoint_ = false;
    }

private:
    std::optional<NativeDeferredMapTapPoint> point_{};
    bool awaitingPoint_{false};
};

} // namespace hills_and_rivers::game
