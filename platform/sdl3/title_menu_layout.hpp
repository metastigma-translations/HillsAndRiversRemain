#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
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
