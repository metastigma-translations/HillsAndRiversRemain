#pragma once

// Confirmed ARMv7 ItemEffect selector -> native YAS/PNG asset mapping.
#include "yas_animation_resource.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace hills_and_rivers::resources {

struct NativeItemEffectAsset {
    std::int32_t selector{0};
    std::string_view animationFileName{};
    std::string_view textureFileName{};
};

// Recovered from ItemEffect::getAnimationFileName/getTexture and checked
// against the original YAS texture-name tables in the supplied app archive.
// Selector 7 is intentionally absent: the native switch asserts for it.
inline constexpr std::array<NativeItemEffectAsset, 13>
    kNativeItemEffectAssets{{
        {0,  "e_hors_001.yas",  "effect_002.png"},
        {1,  "e_cast_001.yas",  "effect_004.png"},
        {2,  "e_atta_001.yas",  "effect_001.png"},
        {3,  "e_defe_001.yas",  "effect_002.png"},
        {4,  "e_stin_001.yas",  "effect_002.png"},
        {5,  "e_bloc_001.yas",  "effect_003.png"},
        {6,  "e_jiin_001.yas",  "effect_003.png"},
        {8,  "e_sodo_001.yas",  "effect_001.png"},
        {9,  "e_merc_001.yas",  "effect_003.png"},
        {10, "e_stco_001.yas",  "effect_002.png"},
        {11, "e_bloc_002.yas",  "effect_003.png"},
        {12, "e_jiwa_001.yas",  "effect_003.png"},
        {13, "e_jien_001.yas",  "effect_003.png"}
    }};

[[nodiscard]] constexpr const NativeItemEffectAsset*
nativeItemEffectAssetForSelector(std::int32_t selector) noexcept {
    for (const NativeItemEffectAsset& asset : kNativeItemEffectAssets) {
        if (asset.selector == selector) return &asset;
    }
    return nullptr;
}

// A YAS file owns its atlas references. This check prevents a caller from
// silently pairing a correct-looking animation with a different PNG atlas.
[[nodiscard]] inline bool yasAnimationUsesNativeItemEffectAsset(
    const YasAnimationResource& animation,
    const NativeItemEffectAsset& asset) noexcept {
    for (const std::string& textureName : animation.textureNames) {
        if (textureName == asset.textureFileName) return true;
    }
    return false;
}

} // namespace hills_and_rivers::resources
