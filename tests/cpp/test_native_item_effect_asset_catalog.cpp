#include "../../core/resources/native_item_effect_asset_catalog.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

using namespace hills_and_rivers::resources;

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::cerr << "[FAIL] " << message << '\n';
    return condition;
}

bool testEveryNativeSelectorMapsToItsOriginalAnimationAndAtlas() {
    struct Expected {
        std::int32_t selector;
        std::string_view animation;
        std::string_view atlas;
    };
    constexpr std::array<Expected, 13> expected{{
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

    if (!expect(kNativeItemEffectAssets.size() == expected.size(),
                "selector catalog contains the 13 valid native selectors")) {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto* actual =
            nativeItemEffectAssetForSelector(expected[i].selector);
        if (!expect(actual != nullptr,
                    "every valid native selector has a catalog entry")) {
            return false;
        }
        if (!expect(actual->animationFileName == expected[i].animation &&
                    actual->textureFileName == expected[i].atlas,
                    "selector resolves to the exact native YAS and PNG names")) {
            return false;
        }
        if (!expect(actual == &kNativeItemEffectAssets[i],
                    "catalog order remains stable and mirrors selector order")) {
            return false;
        }
    }
    return true;
}

bool testInvalidNativeSelectorsFailClosed() {
    return expect(nativeItemEffectAssetForSelector(-1) == nullptr,
                  "negative selector has no native asset")
        && expect(nativeItemEffectAssetForSelector(7) == nullptr,
                  "selector 7 remains absent because native code asserts")
        && expect(nativeItemEffectAssetForSelector(14) == nullptr,
                  "selector above native table has no asset");
}

bool testEffect002And004FamiliesAreExplicit() {
    constexpr std::array<std::int32_t, 4> effect002{{0, 3, 4, 10}};
    for (const std::int32_t selector : effect002) {
        const auto* asset = nativeItemEffectAssetForSelector(selector);
        if (!expect(asset != nullptr &&
                    asset->textureFileName == "effect_002.png",
                    "effect_002 selector family is exact")) {
            return false;
        }
    }
    const auto* effect004 = nativeItemEffectAssetForSelector(1);
    return expect(effect004 != nullptr &&
                  effect004->animationFileName == "e_cast_001.yas" &&
                  effect004->textureFileName == "effect_004.png",
                  "effect_004 is selected by native selector 1")
        && expect(nativeItemEffectAssetForSelector(10)->animationFileName ==
                      "e_stco_001.yas",
                  "Hold's selector 10 resolves to e_stco_001/effect_002");
}

bool testYasTextureNamesMustMatchTheSelectedNativeAsset() {
    YasAnimationResource animation{};
    animation.textureNames = {"", "effect_002.png"};
    const auto* hold = nativeItemEffectAssetForSelector(10);
    const auto* cast = nativeItemEffectAssetForSelector(1);
    if (!expect(hold != nullptr && cast != nullptr,
                "Hold and Cast selectors resolve")) {
        return false;
    }
    if (!expect(yasAnimationUsesNativeItemEffectAsset(animation, *hold),
                "YAS texture table confirms the effect_002 atlas")) {
        return false;
    }
    if (!expect(!yasAnimationUsesNativeItemEffectAsset(animation, *cast),
                "YAS texture table rejects a mismatched effect_004 atlas")) {
        return false;
    }
    animation.textureNames = {""};
    return expect(!yasAnimationUsesNativeItemEffectAsset(animation, *hold),
                  "YAS with no matching nonempty atlas reference fails closed");
}

} // namespace

int main() {
    const bool passed =
        testEveryNativeSelectorMapsToItsOriginalAnimationAndAtlas()
        && testInvalidNativeSelectorsFailClosed()
        && testEffect002And004FamiliesAreExplicit()
        && testYasTextureNamesMustMatchTheSelectedNativeAsset();
    if (!passed) return 1;
    std::cout << "[PASS] 4 native ItemEffect asset catalog test groups\n";
}
