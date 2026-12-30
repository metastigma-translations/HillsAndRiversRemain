#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hills_and_rivers::events {

// Portable projection of the native EventText+0x1C8 boost::array<float,3>.
// It is three scalar fade values, one for each of the maximum three NSString
// lines; it is not an RGB triplet and not a per-line vector of RGB triplets.
class NativeEventTextAnimation {
public:
    using LineFadeValues = std::array<float, 3>;

    static constexpr float kNativeFadeStep = 0.07F;
    static constexpr int kNativePageIndicatorSourceX = 112;
    static constexpr int kNativePageIndicatorSourceY = 112;
    static constexpr int kNativePageIndicatorBaseX = 332;
    static constexpr int kNativePageIndicatorBaseY = 139;
    static constexpr int kNativePageIndicatorWidth = 16;
    static constexpr int kNativePageIndicatorHeight = 16;

    // EventText::changeText replaces the line Texture vector but the paired
    // ARM slices do not reset +0x1C8. Preserve all three EventText-owned
    // values across new messages and three-line page segments. This portable
    // object starts at zero as an Inferred initial-state seed; the native
    // constructor/allocator zero-initialization owner is not yet confirmed.
    void setLineCount(std::size_t lineCount) noexcept {
        lineCount_ = std::min<std::size_t>(lineCount, lineFades_.size());
    }

    // Native CMP/BLS compares EventText+0x30 as an unsigned raw word with 1.
    // EventText::change(EventData&) copies EventData[0] directly into +0x30.
    [[nodiscard]] static constexpr bool shouldBypassFade(
        std::int32_t eventDataWord0) noexcept {
        return static_cast<std::uint32_t>(eventDataWord0) > 1u;
    }

    // One call represents one Scene::EventText::update(). Native updates all
    // three slots even if the current message has fewer than three lines.
    void update(bool bypassFade) noexcept {
        for (float& fade : lineFades_) {
            fade = bypassFade
                ? 1.0F
                : std::min(fade + kNativeFadeStep, 1.0F);
        }

        ++updatesSinceIndicatorToggle_;
        if (updatesSinceIndicatorToggle_ == 8u) {
            updatesSinceIndicatorToggle_ = 0u;
            indicatorOffset_ = indicatorOffset_ == 0 ? 1 : 0;
        }
    }

    [[nodiscard]] std::optional<float> lineFade(
        std::size_t lineIndex) const noexcept {
        if (lineIndex >= lineCount_) return std::nullopt;
        return lineFades_[lineIndex];
    }

    [[nodiscard]] const LineFadeValues& allLineFadeValues() const noexcept {
        return lineFades_;
    }

    [[nodiscard]] std::size_t lineCount() const noexcept {
        return lineCount_;
    }

    // Native isVisiblePageIcon() loops only over the current Texture vector,
    // checking the corresponding scalar in +0x1C8 for each line. No lines
    // means there is no page icon to show.
    [[nodiscard]] bool pageIconVisible() const noexcept {
        if (lineCount_ == 0u) return false;
        for (std::size_t i = 0; i < lineCount_; ++i) {
            if (lineFades_[i] < 1.0F) return false;
        }
        return true;
    }

    [[nodiscard]] int pageIndicatorY() const noexcept {
        return kNativePageIndicatorBaseY + indicatorOffset_;
    }

    [[nodiscard]] unsigned updatesUntilIndicatorToggle() const noexcept {
        return 8u - updatesSinceIndicatorToggle_;
    }

private:
    LineFadeValues lineFades_{{0.0F, 0.0F, 0.0F}};
    std::size_t lineCount_{0u};
    unsigned updatesSinceIndicatorToggle_{0};
    int indicatorOffset_{0};
};

} // namespace hills_and_rivers::events
