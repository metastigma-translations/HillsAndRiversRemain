#include "../../core/game/native_bomb_animation.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

using namespace hills_and_rivers::game;
using hills_and_rivers::resources::YasAnimationResource;
using hills_and_rivers::resources::YasFrame;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

YasAnimationResource makeBombClip(std::size_t frameCount) {
    YasAnimationResource clip{};
    clip.frames.resize(frameCount);
    for (auto& frame : clip.frames) frame.durationTicks = 1;
    return clip;
}

bool testBombAnimationUsesOneShotHitClipForNineteenNativeTicks() {
    // The BombAnimation mode has one child at +0x04, not the Cannon target /
    // shot / hit chain. The supplied c_hit_001.yas contains 19 one-tick frames.
    const auto hit = makeBombClip(19u);
    NativeBombAnimationSequence sequence{};
    if (!expect(sequence.start(hit),
                "BombAnimation starts from a nonempty c_hit_001 YAS clip")) {
        return false;
    }

    NativeBombAnimationTick last = NativeBombAnimationTick::inactive;
    for (std::size_t tick = 0; tick < 19u; ++tick) {
        last = sequence.updateOneNativeTick();
        if (tick + 1u < 19u &&
            !expect(last == NativeBombAnimationTick::playing
                    && sequence.active() && !sequence.isComplete(),
                    "BombAnimation remains active before the final native tick")) {
            return false;
        }
    }

    const auto final = sequence.snapshot();
    return expect(last == NativeBombAnimationTick::completed
                  && final.complete && !sequence.active()
                  && final.nativeUpdateTicks == 19u
                  && final.frameIndex == 0u,
                  "BombAnimation completes and hides its one-shot child on tick 19")
        && expect(sequence.updateOneNativeTick() ==
                      NativeBombAnimationTick::completed
                  && sequence.snapshot().nativeUpdateTicks == 19u
                  && sequence.isComplete() && !sequence.active(),
                  "completed BombAnimation remains terminal without consuming additional native update ticks");
}

bool testBombAnimationDoesNotWaitForMissingTextureAtlas() {
    const auto hit = makeBombClip(3u);
    NativeBombAnimationSequence withoutTexture{};
    NativeBombAnimationSequence withTexture{};
    if (!expect(withoutTexture.start(hit, false)
                && withTexture.start(hit, true),
                "BombAnimation can start whether or not its PNG atlas is available")) {
        return false;
    }

    for (std::size_t i = 0; i < 3u; ++i) {
        (void)withoutTexture.updateOneNativeTick();
        (void)withTexture.updateOneNativeTick();
    }
    const auto missing = withoutTexture.snapshot();
    const auto present = withTexture.snapshot();
    return expect(missing.complete && present.complete
                  && missing.nativeUpdateTicks == present.nativeUpdateTicks
                  && !missing.textureReady && present.textureReady,
                  "texture fallback does not alter BombAnimation native completion timing");
}

bool testBombAnimationRejectsEmptyClipAndCanRestart() {
    YasAnimationResource empty{};
    const auto valid = makeBombClip(2u);
    NativeBombAnimationSequence sequence{};

    const bool rejectsEmpty = !sequence.start(empty);
    const bool remainsInactive = !sequence.active() && !sequence.isComplete();
    if (!expect(rejectsEmpty && remainsInactive,
                "empty BombAnimation YAS resource cannot start")) {
        return false;
    }

    if (!expect(sequence.start(valid),
                "BombAnimation can restart after an empty-resource rejection")) {
        return false;
    }
    (void)sequence.updateOneNativeTick();
    sequence.reset();
    return expect(!sequence.active() && !sequence.isComplete()
                  && sequence.snapshot().nativeUpdateTicks == 0u,
                  "reset clears the active animation clock without faking completion");
}

} // namespace

int main() {
    const bool passed =
        testBombAnimationUsesOneShotHitClipForNineteenNativeTicks()
        && testBombAnimationDoesNotWaitForMissingTextureAtlas()
        && testBombAnimationRejectsEmptyClipAndCanRestart();
    if (!passed) return 1;
    std::cout << "[PASS] 3 native BombAnimation test groups\n";
}
