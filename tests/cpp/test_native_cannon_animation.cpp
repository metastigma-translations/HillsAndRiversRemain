#include "../../core/game/native_cannon_animation.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <string>

using namespace hills_and_rivers::game;
using hills_and_rivers::resources::YasAnimationResource;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

YasAnimationResource makeClip(std::initializer_list<std::int8_t> durations) {
    YasAnimationResource clip{};
    for (const std::int8_t duration : durations) {
        hills_and_rivers::resources::YasFrame frame{};
        frame.durationTicks = duration;
        clip.frames.push_back(frame);
    }
    return clip;
}

bool testNativeCannonModeZeroRunsTargetShotHitInOrder() {
    const auto target = makeClip({2, 1});
    const auto shot = makeClip({2});
    const auto hit = makeClip({3});
    NativeCannonAnimationSequence sequence{};

    if (!expect(sequence.start(target, shot, hit),
                "Cannon mode0 sequence starts when all three clips exist")) {
        return false;
    }

    const auto t1 = sequence.updateOneNativeTick();
    const auto afterT1 = sequence.snapshot();
    const auto t2 = sequence.updateOneNativeTick();
    const auto afterT2 = sequence.snapshot();
    const auto t3 = sequence.updateOneNativeTick();
    const auto afterT3 = sequence.snapshot();

    const auto s1 = sequence.updateOneNativeTick();
    const auto s2 = sequence.updateOneNativeTick();
    const auto afterS2 = sequence.snapshot();

    const auto h1 = sequence.updateOneNativeTick();
    const auto h2 = sequence.updateOneNativeTick();
    const auto h3 = sequence.updateOneNativeTick();
    const auto final = sequence.snapshot();

    return expect(t1 == NativeCannonAnimationTick::playing
                  && afterT1.phase == NativeCannonAnimationPhase::target
                  && t2 == NativeCannonAnimationTick::playing
                  && afterT2.phase == NativeCannonAnimationPhase::target
                  && t3 == NativeCannonAnimationTick::phase_changed
                  && afterT3.phase == NativeCannonAnimationPhase::shot
                  && afterT3.nativeUpdateTicks == 3u,
                  "target child completes by native frame durations before shot starts")
        && expect(s1 == NativeCannonAnimationTick::playing
                  && s2 == NativeCannonAnimationTick::phase_changed
                  && afterS2.phase == NativeCannonAnimationPhase::hit
                  && afterS2.nativeUpdateTicks == 5u,
                  "shot child is updated only on the next native pass and then chains to hit")
        && expect(h1 == NativeCannonAnimationTick::playing
                  && h2 == NativeCannonAnimationTick::playing
                  && h3 == NativeCannonAnimationTick::completed
                  && final.phase == NativeCannonAnimationPhase::complete
                  && final.nativeUpdateTicks == 8u
                  && sequence.isComplete(),
                  "only final hit-child completion terminates the CannonAnimation owner")
        && expect(sequence.updateOneNativeTick() ==
                      NativeCannonAnimationTick::completed
                  && sequence.snapshot().nativeUpdateTicks == 8u,
                  "completed CannonAnimation remains terminal without extra updates");
}

bool testNativeCannonModeZeroRejectsMissingChildResources() {
    const auto target = makeClip({1});
    const auto shot = makeClip({});
    const auto hit = makeClip({1});
    NativeCannonAnimationSequence sequence{};
    return expect(!sequence.start(target, shot, hit)
                  && sequence.phase() == NativeCannonAnimationPhase::inactive
                  && !sequence.textureReady(),
                  "missing target/shot/hit clip prevents a partial Cannon start");
}

bool testNativeCannonTextureAvailabilityIsIndependentFromAnimationTiming() {
    const auto target = makeClip({1});
    const auto shot = makeClip({1});
    const auto hit = makeClip({1});
    NativeCannonAnimationSequence withoutTexture{};
    NativeCannonAnimationSequence withTexture{};
    if (!expect(withoutTexture.start(target, shot, hit, false)
                && withTexture.start(target, shot, hit, true),
                "Cannon timing can start with either texture availability state")) {
        return false;
    }

    for (int i = 0; i < 3; ++i) {
        (void)withoutTexture.updateOneNativeTick();
        (void)withTexture.updateOneNativeTick();
    }
    const auto fallback = withoutTexture.snapshot();
    const auto textured = withTexture.snapshot();
    return expect(fallback.phase == NativeCannonAnimationPhase::shot
                  && textured.phase == NativeCannonAnimationPhase::shot
                  && fallback.nativeUpdateTicks == textured.nativeUpdateTicks
                  && !fallback.textureReady && textured.textureReady,
                  "missing cannon_001.png never changes native YAS phase timing");
}

} // namespace

int main() {
    const bool passed =
        testNativeCannonModeZeroRunsTargetShotHitInOrder()
        && testNativeCannonModeZeroRejectsMissingChildResources()
        && testNativeCannonTextureAvailabilityIsIndependentFromAnimationTiming();
    if (!passed) return 1;
    std::cout << "[PASS] 3 native Cannon animation test groups\n";
}
