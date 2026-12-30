#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace hills_and_rivers::events {

// Portable state for the native Scene::EventText per-line modulation values
// (+0x1C8), page-icon visibility gate and +0x18C one-pixel vertical toggle.
// This does not own the original CommonWindow atlas or the Texture renderer.
class NativeEventTextAnimation {
public:
    using ColorChannels = std::array<float, 3>;

    static constexpr float kNativeFadeStep = 0.07F;
    static constexpr int kNativePageIndicatorBaseY = 139;

    // changeText() replaces the current line-text vector and its parallel
    // three-channel modulation vector. The native initial writer has not yet
    // been connected to this portable owner; 0.0 is the inferred fade-in seed
    // used by the SDL projection.
    void setLineCount(std::size_t lineCount) {
        lineChannels_.assign(lineCount, ColorChannels{{0.0F, 0.0F, 0.0F}});
    }

    // Native EventText::change(EventData&) copies raw word[0] to
    // EventText+0x30. EventText::update compares that 32-bit value against 1
    // using CMP + unsigned BLS; values above one (including the all-ones
    // sentinel) take the instant-visible branch.
    [[nodiscard]] static constexpr bool shouldBypassFade(
        std::int32_t eventDataWord0) noexcept {
        return static_cast<std::uint32_t>(eventDataWord0) > 1u;
    }

    // One call represents one Scene::EventText::update().
    // +0x30 > 1.0 bypasses the normal channel increment and fills all values.
    void update(bool bypassFade) noexcept {
        for (ColorChannels& channels : lineChannels_) {
            for (float& channel : channels) {
                channel = bypassFade
                    ? 1.0F
                    : std::min(channel + kNativeFadeStep, 1.0F);
            }
        }

        ++updatesSinceIndicatorToggle_;
        if (updatesSinceIndicatorToggle_ == 8u) {
            updatesSinceIndicatorToggle_ = 0u;
            indicatorOffset_ = indicatorOffset_ == 0 ? 1 : 0;
        }
    }

    [[nodiscard]] std::optional<ColorChannels> lineChannels(
        std::size_t lineIndex) const noexcept {
        if (lineIndex >= lineChannels_.size()) return std::nullopt;
        return lineChannels_[lineIndex];
    }

    [[nodiscard]] std::size_t lineCount() const noexcept {
        return lineChannels_.size();
    }

    // Native isVisiblePageIcon() is true only when every channel of every
    // current line texture has reached 1.0. No lines means no page icon.
    [[nodiscard]] bool pageIconVisible() const noexcept {
        if (lineChannels_.empty()) return false;
        return std::all_of(
            lineChannels_.begin(), lineChannels_.end(),
            [](const ColorChannels& channels) {
                return std::all_of(
                    channels.begin(), channels.end(),
                    [](float value) { return value >= 1.0F; });
            });
    }

    // drawRight() uses 139 + EventText[+0x18C], so the icon bobs between
    // exactly two adjacent native y coordinates.
    [[nodiscard]] int pageIndicatorY() const noexcept {
        return kNativePageIndicatorBaseY + indicatorOffset_;
    }

    [[nodiscard]] unsigned updatesUntilIndicatorToggle() const noexcept {
        return 8u - updatesSinceIndicatorToggle_;
    }

private:
    std::vector<ColorChannels> lineChannels_{};
    unsigned updatesSinceIndicatorToggle_{0};
    int indicatorOffset_{0};
};

} // namespace hills_and_rivers::events
