#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace hills_and_rivers::resources {

// Manager::loadSe builds this exact zero-based order before Manager::playSe
// indexes the SoundEffect vector. Entries are base names used by loose WAV
// files in the installed app root.
inline constexpr std::array<std::string_view, 30> kNativeSoundEffectWavFiles{{
    "se_01.wav",
    "se_02.wav",
    "se_03.wav",
    "se_04.wav",
    "se_05.wav",
    "se_06.wav",
    "se_07.wav",
    "se_08.wav",
    "se_09.wav",
    "se_10.wav",
    "se_11.wav",
    "se_12.wav",
    "se_13.wav",
    "se_14.wav",
    "se_15.wav",
    "se_16.wav",
    "se_17.wav",
    "se_18.wav",
    "se_19.wav",
    "se_20.wav",
    "se_21.wav",
    "se_22_1.wav",
    "se_22_2.wav",
    "se_23.wav",
    "se_24.wav",
    "se_25.wav",
    "se_26.wav",
    "se_27.wav",
    "se_28.wav",
    "se_picker.wav"
}};

[[nodiscard]] constexpr std::string_view nativeSoundEffectWavFilename(
    std::int32_t managerIndex) noexcept {
    if (managerIndex < 0 ||
        static_cast<std::size_t>(managerIndex) >= kNativeSoundEffectWavFiles.size()) {
        return {};
    }
    return kNativeSoundEffectWavFiles[static_cast<std::size_t>(managerIndex)];
}

// Script::sePlayScript maps its one-byte selector through this native jump
// table before calling Manager::playSe. Selector numbers are not file indexes.
inline constexpr std::array<std::int8_t, 35>
    kNativeScriptSoundEffectManagerIndices{{
        0, 1, 2, 2, 3, 4, 5, 5, 6, 7,
        8, 8, 9, 9, 10, 10, 11, 12, 13, 14,
        14, 15, 16, 16, 17, 18, 18, 20, 20, 23,
        24, 25, 19, 21, 22
    }};

[[nodiscard]] constexpr std::int32_t
nativeSoundEffectManagerIndexForScriptSelector(
    std::int32_t selector) noexcept {
    if (selector < 0 ||
        static_cast<std::size_t>(selector) >=
            kNativeScriptSoundEffectManagerIndices.size()) {
        return -1;
    }
    return kNativeScriptSoundEffectManagerIndices[
        static_cast<std::size_t>(selector)];
}

} // namespace hills_and_rivers::resources
