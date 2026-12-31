#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace hills_and_rivers::resources {

// Native Manager::playBgm indexes this ten-entry basename array directly.
// The separate .m4a suffix is passed to ipl::BackGroundMusic's constructor.
inline constexpr std::array<std::string_view, 10>
    kNativeBackgroundMusicBasenames{{
        "title",
        "menu",
        "scenario",
        "game",
        "chance",
        "pinch",
        "sorrow",
        "boss",
        "new_game",
        "add_scenario"
    }};

[[nodiscard]] constexpr std::string_view nativeBackgroundMusicFilename(
    std::int32_t trackIndex) noexcept {
    if (trackIndex < 0 ||
        static_cast<std::size_t>(trackIndex) >=
            kNativeBackgroundMusicBasenames.size()) {
        return {};
    }
    return kNativeBackgroundMusicBasenames[
        static_cast<std::size_t>(trackIndex)];
}

} // namespace hills_and_rivers::resources
