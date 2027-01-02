#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <vector>

namespace hills_and_rivers::platform::sdl3 {

// The original SaveData::Mode bytes are not yet bridged into the Windows
// executable. These defaults reproduce the public original title-screen
// state (Story, Free and Options enabled); Tutorial is always inserted.
struct TitleModeFlags {
    bool story{true};
    bool free{true};
    bool epilogue{false};
    bool network{false};
    bool description{false};
    bool options{true};
};

struct TitleMenuRow {
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
    float scale{1.0F};
};

struct TitleCopyrightRect {
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
};

struct TitleBootLogoRect {
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
};

[[nodiscard]] inline TitleBootLogoRect titleBootLogoGeometry(
    float textureWidth,
    float textureHeight) noexcept {
    if (!(textureWidth > 0.0F) || !(textureHeight > 0.0F)) return {};

    constexpr float kCanvasWidth = 480.0F;
    constexpr float kCanvasHeight = 320.0F;
    constexpr float kMaximumLogoWidth = 340.0F;
    constexpr float kMaximumLogoHeight = 170.0F;
    const float scale = std::min({
        1.0F,
        kMaximumLogoWidth / textureWidth,
        kMaximumLogoHeight / textureHeight
    });
    const float width = textureWidth * scale;
    const float height = textureHeight * scale;
    return {
        (kCanvasWidth - width) * 0.5F,
        (kCanvasHeight - height) * 0.5F,
        width,
        height
    };
}

[[nodiscard]] inline TitleCopyrightRect titleCopyrightGeometry(
    float textureWidth,
    float textureHeight) noexcept {
    // Scene::Title::drawCopyright() at ARMv7 0x55578 calls Texture::drawEff
    // with an X origin of 0 and the exact Y literal 0x43970000 (302.875).
    // drawEff uses the texture's intrinsic logical width and height.
    return {0.0F, 302.875F, textureWidth, textureHeight};
}

[[nodiscard]] inline std::vector<std::int32_t> buildTitleMenuModeList(
    const TitleModeFlags& flags) {
    std::vector<std::int32_t> ids;
    ids.reserve(7u);
    if (flags.story) ids.push_back(0);
    if (flags.free) ids.push_back(1);
    ids.push_back(5); // Tutorial is unconditional in TitlePicker::createList.
    if (flags.epilogue) ids.push_back(2);
    if (flags.network) ids.push_back(4);
    if (flags.description) ids.push_back(6);
    if (flags.options) ids.push_back(7);
    return ids;
}

[[nodiscard]] inline std::array<std::int32_t, 5> titleMenuSequence(
    const std::vector<std::int32_t>& modeIds,
    std::size_t selected) {
    std::array<std::int32_t, 5> sequence{};
    if (modeIds.empty()) return sequence;
    const std::size_t count = modeIds.size();
    selected %= count;
    for (std::size_t row = 0; row < sequence.size(); ++row) {
        const std::size_t wrapped =
            (selected + row + count * 2u - 2u) % count;
        sequence[row] = modeIds[wrapped];
    }
    return sequence;
}

[[nodiscard]] inline TitleMenuRow titleMenuRowGeometry(
    std::size_t row) noexcept {
    // Recovered from the original TitlePicker::drawMenu position table and
    // scale constants. Rows use the original 225x40 atlas crops.
    constexpr std::array<float, 5> kNativeRowY{{
        117.0F, 141.0F, 165.0F, 205.0F, 245.0F
    }};
    constexpr std::array<float, 5> kNativeScales{{
        0.6F, 0.8F, 1.0F, 0.8F, 0.6F
    }};
    if (row >= kNativeRowY.size()) return {};

    constexpr float kNativeMenuX = 226.0F;
    constexpr float kAtlasWidth = 225.0F;
    constexpr float kAtlasHeight = 40.0F;
    const float scale = kNativeScales[row];
    return {
        kNativeMenuX,
        kNativeRowY[row],
        kAtlasWidth * scale,
        kAtlasHeight * scale,
        scale
    };
}


struct TitleMenuScrollState {
    static constexpr float kPixelsPerItem = 32.0F;
    static constexpr float kTapSlopPixels = 8.0F;

    float position{0.0F};
    float targetPosition{0.0F};
    float lastPointerY{0.0F};
    float pointerTravel{0.0F};
    bool pointerDown{false};

    void reset(std::int32_t selected = 0) noexcept {
        position = static_cast<float>(selected);
        targetPosition = position;
        lastPointerY = 0.0F;
        pointerTravel = 0.0F;
        pointerDown = false;
    }

    void scrollBy(float items) noexcept {
        if (pointerDown || !std::isfinite(items)) return;
        targetPosition += items;
    }

    // SDL mouse-wheel values are fractional on touchpads. The caller invokes
    // finishWheel() when SDL reports the end of the gesture.
    void finishWheel() noexcept {
        if (!pointerDown) targetPosition = std::round(targetPosition);
    }

    void beginPointer(float logicalY) noexcept {
        pointerDown = true;
        lastPointerY = logicalY;
        pointerTravel = 0.0F;
    }

    void movePointer(float logicalY) noexcept {
        if (!pointerDown || !std::isfinite(logicalY)) return;
        const float deltaY = logicalY - lastPointerY;
        lastPointerY = logicalY;
        pointerTravel += std::abs(deltaY);
        targetPosition -= deltaY / kPixelsPerItem;
        // The finger and menu move together while dragging; only the final
        // fractional remainder is eased to the nearest item after release.
        position = targetPosition;
    }

    [[nodiscard]] bool endPointer() noexcept {
        if (!pointerDown) return false;
        pointerDown = false;
        const bool dragged = pointerTravel >= kTapSlopPixels;
        targetPosition = std::round(targetPosition);
        return dragged;
    }

    void update(float elapsedSeconds) noexcept {
        if (pointerDown || !std::isfinite(elapsedSeconds)) return;
        const float elapsed = std::clamp(elapsedSeconds, 0.0F, 0.1F);
        const float blend = 1.0F - std::exp(-18.0F * elapsed);
        position += (targetPosition - position) * blend;
        if (std::abs(targetPosition - position) < 0.001F) {
            position = targetPosition;
        }
    }

    [[nodiscard]] std::size_t selectedIndex(
        std::size_t itemCount) const noexcept {
        if (itemCount == 0u) return 0u;
        const auto count = static_cast<long long>(itemCount);
        const auto rounded = static_cast<long long>(
            std::llround(targetPosition));
        const auto wrapped = (rounded % count + count) % count;
        return static_cast<std::size_t>(wrapped);
    }
};

struct TitleMenuAnimatedRow {
    std::int32_t modeId{-1};
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
    float scale{0.0F};
    std::uint8_t alpha{0};
};

[[nodiscard]] inline std::array<TitleMenuAnimatedRow, 6>
titleMenuAnimatedRows(
    const std::vector<std::int32_t>& modeIds,
    float scrollPosition) noexcept {
    std::array<TitleMenuAnimatedRow, 6> rows{};
    if (modeIds.empty() || !std::isfinite(scrollPosition)) return rows;

    constexpr float kAtlasWidth = 225.0F;
    constexpr float kAtlasHeight = 40.0F;
    constexpr std::array<float, 5> kRowY{{
        117.0F, 141.0F, 165.0F, 205.0F, 245.0F
    }};
    constexpr std::array<float, 5> kRowScale{{
        0.6F, 0.8F, 1.0F, 0.8F, 0.6F
    }};
    const float lowerPosition = std::floor(scrollPosition);
    const auto count = static_cast<long long>(modeIds.size());
    const auto rawBase = static_cast<long long>(lowerPosition);
    const auto base = (rawBase % count + count) % count;
    float fraction = std::clamp(
        scrollPosition - lowerPosition, 0.0F, 1.0F);
    // An exact non-zero integer is the completed end of that scroll step,
    // not the beginning of a new animation. Keep the final native slot
    // geometry for that frame instead of snapping back to its start.
    if (fraction == 0.0F && scrollPosition != 0.0F) {
        fraction = 1.0F;
    }
    const auto sequence = titleMenuSequence(
        modeIds, static_cast<std::size_t>(base));

    const auto alphaForScale = [](float scale) noexcept {
        const float strength = std::clamp((scale - 0.6F) / 0.4F, 0.0F, 1.0F);
        return static_cast<std::uint8_t>(
            std::lround(220.0F + strength * 35.0F));
    };

    for (std::size_t row = 0; row < 5u; ++row) {
        const float destinationY = row == 0u
            ? kRowY[0] - (kRowY[1] - kRowY[0])
            : kRowY[row - 1u];
        const float destinationScale = row == 0u
            ? kRowScale[0] : kRowScale[row - 1u];
        const float scale = kRowScale[row] +
            (destinationScale - kRowScale[row]) * fraction;
        rows[row] = TitleMenuAnimatedRow{
            sequence[row],
            226.0F,
            kRowY[row] + (destinationY - kRowY[row]) * fraction,
            kAtlasWidth * scale,
            kAtlasHeight * scale,
            scale,
            alphaForScale(scale)
        };
    }

    // The next item enters from below as the old fifth row leaves the clipped
    // band. Keeping it as a sixth draw row avoids a one-frame pop at wraparound.
    const std::size_t enteringMode =
        static_cast<std::size_t>((base + 3LL) % count);
    const float enteringY = kRowY[4] + (kRowY[4] - kRowY[3]);
    const float entryY = enteringY + (kRowY[4] - enteringY) * fraction;
    rows[5] = TitleMenuAnimatedRow{
        modeIds[enteringMode],
        226.0F,
        entryY,
        kAtlasWidth * kRowScale[4],
        kAtlasHeight * kRowScale[4],
        kRowScale[4],
        alphaForScale(kRowScale[4])
    };
    return rows;
}

} // namespace hills_and_rivers::platform::sdl3
