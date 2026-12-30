#pragma once

namespace hills_and_rivers::events {

// UIKit Button.down / cancel / up projection used by the SDL EventText controls.
// A press can only begin inside the native button rectangle. Once the pointer
// leaves, the gesture is cancelled and cannot become valid by moving back in.
class EventTextPointerGesture {
public:
    [[nodiscard]] bool begin(bool inside) noexcept {
        reset();
        if (!inside) return false;
        active_ = true;
        return true;
    }

    void move(bool inside) noexcept {
        if (active_ && !inside) cancelled_ = true;
    }

    [[nodiscard]] bool end(bool inside) noexcept {
        const bool activated = active_ && !cancelled_ && inside;
        reset();
        return activated;
    }

    void cancel() noexcept { reset(); }

    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] bool cancelled() const noexcept { return cancelled_; }

private:
    void reset() noexcept {
        active_ = false;
        cancelled_ = false;
    }

    bool active_{false};
    bool cancelled_{false};
};

} // namespace hills_and_rivers::events
