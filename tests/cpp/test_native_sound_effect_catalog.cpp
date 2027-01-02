#include "../../core/resources/native_sound_effect_catalog.hpp"
#include "../../core/resources/native_background_music_catalog.hpp"
#include "../../core/resources/native_audio_volume.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>

namespace {

bool expect(bool condition, std::string_view message) {
    if (condition) return true;
    std::cerr << message << '\n';
    return false;
}

} // namespace

int main() {
    using namespace hills_and_rivers::resources;

    constexpr std::array<std::string_view, 30> expectedFiles{{
        "se_01.wav", "se_02.wav", "se_03.wav", "se_04.wav",
        "se_05.wav", "se_06.wav", "se_07.wav", "se_08.wav",
        "se_09.wav", "se_10.wav", "se_11.wav", "se_12.wav",
        "se_13.wav", "se_14.wav", "se_15.wav", "se_16.wav",
        "se_17.wav", "se_18.wav", "se_19.wav", "se_20.wav",
        "se_21.wav", "se_22_1.wav", "se_22_2.wav", "se_23.wav",
        "se_24.wav", "se_25.wav", "se_26.wav", "se_27.wav",
        "se_28.wav", "se_picker.wav"
    }};
    for (std::size_t index = 0; index < expectedFiles.size(); ++index) {
        if (!expect(nativeSoundEffectWavFilename(
                static_cast<std::int32_t>(index)) == expectedFiles[index],
                "Manager::loadSe filename ordering changed")) {
            return 1;
        }
    }
    if (!expect(nativeSoundEffectWavFilename(-1).empty(),
                "negative manager index must be rejected") ||
        !expect(nativeSoundEffectWavFilename(30).empty(),
                "manager index 30 must be rejected")) {
        return 1;
    }

    constexpr std::array<std::int32_t, 35> expectedScriptMap{{
        0, 1, 2, 2, 3, 4, 5, 5, 6, 7,
        8, 8, 9, 9, 10, 10, 11, 12, 13, 14,
        14, 15, 16, 16, 17, 18, 18, 20, 20, 23,
        24, 25, 19, 21, 22
    }};
    for (std::size_t selector = 0; selector < expectedScriptMap.size(); ++selector) {
        if (!expect(nativeSoundEffectManagerIndexForScriptSelector(
                static_cast<std::int32_t>(selector)) == expectedScriptMap[selector],
                "Script::sePlayScript selector mapping changed")) {
            return 1;
        }
    }
    if (!expect(nativeSoundEffectManagerIndexForScriptSelector(-1) == -1,
                "negative Script selector must be rejected") ||
        !expect(nativeSoundEffectManagerIndexForScriptSelector(35) == -1,
                "Script selector 35 must be rejected")) {
        return 1;
    }

    constexpr std::array<std::string_view, 10> expectedBgm{{
        "title", "menu", "scenario", "game", "chance",
        "pinch", "sorrow", "boss", "new_game", "add_scenario"
    }};
    for (std::size_t track = 0; track < expectedBgm.size(); ++track) {
        if (!expect(nativeBackgroundMusicFilename(
                static_cast<std::int32_t>(track)) == expectedBgm[track],
                "Manager::playBgm filename order changed")) {
            return 1;
        }
    }
    if (!expect(nativeBackgroundMusicFilename(-1).empty(),
                "negative BGM track must be rejected") ||
        !expect(nativeBackgroundMusicFilename(10).empty(),
                "BGM track 10 must be rejected")) {
        return 1;
    }

    if (!expect(kNativeCommonAudioVolumeDefault == 0.5F,
                "CommonConfig native constructor volume default changed") ||
        !expect(clampNativeCommonAudioVolume(-0.2F) == 0.0F,
                "native audio volume must not become negative") ||
        !expect(clampNativeCommonAudioVolume(0.35F) == 0.35F,
                "native audio volume must preserve a valid preference") ||
        !expect(clampNativeCommonAudioVolume(1.5F) == 1.0F,
                "native audio volume must clamp to unity") ||
        !expect(clampNativeCommonAudioVolume(
                    std::numeric_limits<float>::quiet_NaN()) == 0.0F,
                "invalid native audio volume must fail silent") ||
        !expect(stepNativeCommonAudioVolume(0.5F, 1) == 0.55F,
                "native audio volume step must increase by five percent") ||
        !expect(stepNativeCommonAudioVolume(0.0F, -1) == 0.0F &&
                    stepNativeCommonAudioVolume(1.0F, 1) == 1.0F,
                "native audio volume step must clamp at both ends") ||
        !expect(nativeAudioVolumeFromSliderPointer(
                    100.0F, 100.0F, 200.0F, 1.0F) == 0.0F &&
                    nativeAudioVolumeFromSliderPointer(
                    300.0F, 100.0F, 200.0F, 1.0F) == 1.0F &&
                    nativeAudioVolumeFromSliderPointer(
                    200.0F, 100.0F, 200.0F, 1.0F) > 0.49F &&
                    nativeAudioVolumeFromSliderPointer(
                    200.0F, 100.0F, 200.0F, 1.0F) < 0.51F,
                "native volume slider pointer mapping must track knob travel")) {
        return 1;
    }

    std::cout << "Native SoundEffect, BGM and CommonConfig volume catalogs passed.\n";
    return 0;
}
