#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>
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

} // namespace hills_and_rivers::platform::sdl3
