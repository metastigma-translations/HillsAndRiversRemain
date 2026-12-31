#pragma once

namespace hills_and_rivers::resources {

// CommonConfig's ARMv7 constructor writes IEEE-754 0.5f to its first
// (shared SE/BGM volume) field before persisted user preferences are loaded.
inline constexpr float kNativeCommonAudioVolumeDefault = 0.5F;

[[nodiscard]] constexpr float clampNativeCommonAudioVolume(
    float volume) noexcept {
    if (!(volume >= 0.0F)) return 0.0F;
    if (volume > 1.0F) return 1.0F;
    return volume;
}

} // namespace hills_and_rivers::resources
