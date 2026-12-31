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
