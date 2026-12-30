#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::events {

// Portable projection of Scene::EventText's embedded Control::Slider state.
// Native fields: +0x1C visible, +0x20 vertical offset, +0x24 command,
// +0x28 alpha, +0x2C idle-frame count, +0x1A4 slider value.
class NativeEventTextSeekBar {
public:
    static constexpr int kClosedCommand = -1;
    static constexpr int kIdleCommand = 0;
    static constexpr int kOpenCommand = 1;
    static constexpr int kShownOffset = 42;
    static constexpr int kOffsetStep = 2;
    static constexpr int kAutoHideAfterIdleFrames = 90;

    void open() noexcept {
        if (visible_) return;
        visible_ = true;
        command_ = kOpenCommand;
        offset_ = 0;
        alpha_ = 0.0F;
        idleFrames_ = 0;
    }

    // Native updateSeekBar(): one update call per EventText::update frame.
    void update() noexcept {
        if (command_ == kOpenCommand) {
            offset_ += kOffsetStep;
            if (offset_ <= 41) return;
            offset_ = kShownOffset;
            alpha_ += 0.1F;
            if (alpha_ >= 1.0F) {
                alpha_ = 1.0F;
                command_ = kIdleCommand;
                idleFrames_ = 0;
            }
            return;
        }

        if (command_ == kClosedCommand) {
            alpha_ -= 0.1F;
            if (alpha_ > 0.0F) return;
            alpha_ = 0.0F;
            idleFrames_ = 0;
            offset_ -= kOffsetStep;
            if (offset_ <= 0) {
                offset_ = 0;
                command_ = kIdleCommand;
                visible_ = false;
            }
            return;
        }

        if (visible_) {
            ++idleFrames_;
            if (idleFrames_ > kAutoHideAfterIdleFrames) {
                idleFrames_ = 0;
                command_ = kClosedCommand;
            }
        }
    }

    // Native hideSeekBar(): begin alpha fade-out unless the slider is hidden.
    void hide() noexcept {
        if (!visible_) return;
        idleFrames_ = 0;
        command_ = kClosedCommand;
    }

    void reset() noexcept {
        visible_ = false;
        offset_ = 0;
        command_ = kIdleCommand;
        alpha_ = 0.0F;
        idleFrames_ = 0;
        sliderValue_ = 1.0F;
    }

    [[nodiscard]] bool visible() const noexcept { return visible_; }
    [[nodiscard]] bool fullyOpen() const noexcept {
        return visible_ && command_ == kIdleCommand && alpha_ >= 1.0F;
    }
    [[nodiscard]] bool transitioning() const noexcept {
        return command_ != kIdleCommand;
    }
    [[nodiscard]] int offset() const noexcept { return offset_; }
    [[nodiscard]] int command() const noexcept { return command_; }
    [[nodiscard]] float alpha() const noexcept { return alpha_; }
    [[nodiscard]] int idleFrames() const noexcept { return idleFrames_; }
    [[nodiscard]] float sliderValue() const noexcept { return sliderValue_; }

    // Native touchSeekBar resets +0x2C before it validates the mapped index.
    void noteInteraction() noexcept {
        idleFrames_ = 0;
    }

    // EventText::touchSeekBar computes int(normalizedX * vector.size()).
    // The right edge is exclusive because it maps to exactly vector.size().
    [[nodiscard]] std::optional<std::size_t> selectAt(
        float pointX,
        float hitRectX,
        float hitRectWidth,
        std::size_t recordCount) noexcept {
        // Native touchSeekBar resets +0x2C before it validates the mapped
        // EventData index, including the one-record and invalid-index cases.
        idleFrames_ = 0;
        if (recordCount <= 1u || hitRectWidth <= 0.0F) {
            return std::nullopt;
        }
        const float normalized = (pointX - hitRectX) / hitRectWidth;
        // The Slider hit rectangle is checked by touchBegin/touchMove before
        // EventText::touchSeekBar is called. Keep this portable projection
        // fail-closed when tested directly as well; in particular a value
        // just below zero would truncate to integer zero in C++.
        if (normalized < 0.0F || normalized >= 1.0F) {
            return std::nullopt;
        }
        const auto selected = static_cast<std::int32_t>(
            normalized * static_cast<float>(recordCount));
        if (selected < 0 ||
            selected >= static_cast<std::int32_t>(recordCount)) {
            return std::nullopt;
        }
        sliderValue_ = static_cast<float>(selected) /
            static_cast<float>(recordCount - 1u);
        return static_cast<std::size_t>(selected);
    }

private:
    bool visible_{false};
    int offset_{0};
    int command_{kIdleCommand};
    float alpha_{0.0F};
    int idleFrames_{0};
    float sliderValue_{1.0F};
};

} // namespace hills_and_rivers::events
