#include "../../core/game/native_cannon_animation.hpp"
#include "../../core/game/native_lava_cannon_animation.hpp"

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

bool testNativeCannonModeZeroUsesOriginalFrameCountsAndFortyOneUpdateTicks() {
    const auto makeAssetClip = [](std::size_t count) {
        YasAnimationResource clip{};
        clip.frames.resize(count);
        for (auto& frame : clip.frames) frame.durationTicks = 1;
        return clip;
    };
    const auto target = makeAssetClip(15u); // c_tar_001.yas
    const auto shot = makeAssetClip(7u);    // c_sho_001.yas
    const auto hit = makeAssetClip(19u);    // c_hit_001.yas

    NativeCannonAnimationSequence sequence{};
    if (!expect(sequence.start(target, shot, hit),
                "Cannon mode0 starts with the original 15/7/19-frame clips")) {
        return false;
    }

    NativeCannonAnimationTick last = NativeCannonAnimationTick::inactive;
    for (std::size_t tick = 0; tick < 41u; ++tick) {
        last = sequence.updateOneNativeTick();
        if (tick + 1u == 15u &&
            !expect(sequence.phase() == NativeCannonAnimationPhase::shot,
                    "the target clip consumes exactly 15 native update ticks")) {
            return false;
        }
        if (tick + 1u == 22u &&
            !expect(sequence.phase() == NativeCannonAnimationPhase::hit,
                    "the target plus shot clips consume 22 native update ticks")) {
            return false;
        }
    }

    return expect(last == NativeCannonAnimationTick::completed
                  && sequence.isComplete()
                  && sequence.snapshot().nativeUpdateTicks == 41u,
                  "the original target/shot/hit frame counts complete after 41 BombardFunc updates");
}

bool testNativeLavaCannonModeOneUsesShotHitAndOriginalArguments() {
    const auto shot = makeClip({1, 1, 1, 1, 1, 1, 1});
    const auto hit = makeClip({
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1
    });
    const auto hitPoint11 = nativeLavaCannonHitPoint(1, 1);
    const auto hitPoint33 = nativeLavaCannonHitPoint(3, 3);
    const auto hitPoint54 = nativeLavaCannonHitPoint(5, 4);
    const auto hitPoint75 = nativeLavaCannonHitPoint(7, 5);
    const auto defaultHitPoint = nativeLavaCannonHitPoint(2, 1);
    NativeLavaCannonAnimationSequence sequence{};

    if (!expect(sequence.start(
            shot, hit, {320.0F, 224.0F}, hitPoint11),
            "selector16 mode1 starts with original c_sho_001/c_hit_002 clips")) {
        return false;
    }

    NativeLavaCannonTick last = NativeLavaCannonTick::inactive;
    for (std::size_t tick = 0; tick < 36u; ++tick) {
        last = sequence.updateOneNativeTick();
        if (tick + 1u == 7u) {
            const auto state = sequence.snapshot();
            if (!expect(state.phase == NativeLavaCannonPhase::hit
                        && state.shotPosition.x == 320.0F
                        && state.shotPosition.y == 224.0F
                        && state.hitPosition.x == 344.0F
                        && state.hitPosition.y == 264.0F,
                        "the seventh update chains from shot to hit and retains both native vectors")) {
                return false;
            }
        }
    }

    const auto final = sequence.snapshot();
    return expect(last == NativeLavaCannonTick::completed
                  && final.phase == NativeLavaCannonPhase::complete
                  && final.nativeUpdateTicks == 36u,
                  "mode1 completes after seven shot and twenty-nine hit update ticks")
        && expect(hitPoint11.x == 344.0F && hitPoint11.y == 264.0F
                  && hitPoint33.x == 664.0F && hitPoint33.y == 552.0F
                  && hitPoint54.x == 984.0F && hitPoint54.y == 696.0F
                  && hitPoint75.x == 1304.0F && hitPoint75.y == 840.0F
                  && defaultHitPoint.x == 0.0F && defaultHitPoint.y == 0.0F,
                  "the four confirmed opcode18 literal pairs and (0,0) fallback are preserved");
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
    // Three target ticks must leave the shot child just started; the shot
    // and hit children each have one tick but have not yet been consumed.
    const auto target = makeClip({1, 1, 1});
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
        && testNativeLavaCannonModeOneUsesShotHitAndOriginalArguments()
        && testNativeCannonModeZeroUsesOriginalFrameCountsAndFortyOneUpdateTicks()
        && testNativeCannonTextureAvailabilityIsIndependentFromAnimationTiming();
    if (!passed) return 1;
    std::cout << "[PASS] 5 native Cannon animation test groups\n";
}
