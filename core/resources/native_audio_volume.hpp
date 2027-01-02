#pragma once

namespace hills_and_rivers::resources {

// CommonConfig's ARMv7 constructor writes IEEE-754 0.5f to its first
// (shared SE/BGM volume) field before persisted user preferences are loaded.
inline constexpr float kNativeCommonAudioVolumeDefault = 0.5F;
inline constexpr float kNativeAudioVolumeStep = 0.05F;

// Scene::Config::createSlider writes this rectangle into Control::Slider
// using the game's 480x320 logical coordinate system.
inline constexpr float kNativeAudioSliderX = 225.0F;
inline constexpr float kNativeAudioSliderY = 39.0F;
inline constexpr float kNativeAudioSliderWidth = 238.0F;
inline constexpr float kNativeAudioSliderHeight = 16.0F;
inline constexpr float kNativeAudioSliderKnobWidth = 16.0F;

// Native Scene::Config layout from the original ARMv6/ARMv7 Mach-O.
inline constexpr float kNativeConfigCanvasWidth = 480.0F;
inline constexpr float kNativeConfigCanvasHeight = 320.0F;
// sound_face.png is square 512x512 artwork. The native Config scene draws
// it at the 480-unit logical width without compressing its aspect ratio; the
// 480x320 scene viewport clips the lower part while retaining its purple
// background/fade instead of exposing the transparent pixels as black.
inline constexpr float kNativeConfigArtworkDrawWidth =
    kNativeConfigCanvasWidth;
inline constexpr float kNativeConfigArtworkDrawHeight = 480.0F;
// The OFF glyph in sound_switch.png begins at atlas x=102. Starting at 116
// clips its left edge and leaves only a fragment of the label visible.
inline constexpr float kNativeConfigSwitchOffLabelAtlasX = 102.0F;
inline constexpr float kNativeConfigSwitchX = 370.0F;
inline constexpr float kNativeConfigSwitchWidth = 102.0F;
inline constexpr float kNativeConfigSwitchHeight = 37.0F;
inline constexpr float kNativeConfigSwitchKnobWidth = 64.0F;
inline constexpr float kNativeConfigSwitchKnobHeight = 27.0F;
// Config row order as shown in the original iOS screen: BGM, SE, rotation lock.
inline constexpr float kNativeConfigBgmSwitchY = 74.0F;
inline constexpr float kNativeConfigSeSwitchY = 172.0F;
inline constexpr float kNativeConfigOrientationSwitchY = 225.0F;
inline constexpr float kNativeConfigBackX = 382.0F;
inline constexpr float kNativeConfigBackY = 275.0F;
inline constexpr float kNativeConfigBackWidth = 90.0F;
inline constexpr float kNativeConfigBackHeight = 41.0F;

// Native Config::drawText() placement constants.
inline constexpr float kNativeConfigLabelX = 218.0F;
inline constexpr float kNativeConfigVolumeLabelY = 14.0F;
inline constexpr float kNativeConfigBgmLabelY = 84.0F;
inline constexpr float kNativeConfigPriorityX = 225.0F;
inline constexpr float kNativeConfigPriorityLabelY = 130.0F;
inline constexpr float kNativeConfigSeLabelY = 182.0F;
inline constexpr float kNativeConfigRotateLabelY = 235.0F;

[[nodiscard]] constexpr float clampNativeCommonAudioVolume(
    float volume) noexcept {
    if (!(volume >= 0.0F)) return 0.0F;
    if (volume > 1.0F) return 1.0F;
    return volume;
}

[[nodiscard]] constexpr float stepNativeCommonAudioVolume(
    float volume, int direction) noexcept {
    const float clamped = clampNativeCommonAudioVolume(volume);
    const int currentStep = static_cast<int>(
        clamped / kNativeAudioVolumeStep + 0.5F);
    const int requestedStep =
        currentStep + (direction > 0 ? 1 : direction < 0 ? -1 : 0);
    const int boundedStep =
        requestedStep < 0 ? 0 : requestedStep > 20 ? 20 : requestedStep;
    return static_cast<float>(boundedStep) * kNativeAudioVolumeStep;
}

[[nodiscard]] constexpr float nativeAudioVolumeFromSliderPointer(
    float pointerX, float sliderX, float sliderWidth, float scale) noexcept {
    const float knobRadius = kNativeAudioSliderKnobWidth * scale * 0.5F;
    const float travel = sliderWidth -
        (kNativeAudioSliderKnobWidth * scale);
    if (!(travel > 0.0F)) return 0.0F;
    const float normalized = (pointerX - sliderX - knobRadius) / travel;
    return clampNativeCommonAudioVolume(normalized);
}

} // namespace hills_and_rivers::resources
