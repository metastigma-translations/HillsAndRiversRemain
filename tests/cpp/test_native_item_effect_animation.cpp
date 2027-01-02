#include "../../core/game/native_item_effect_animation.hpp"
#include "../../core/game/native_item_effect_positions.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::cerr << "[FAIL] " << message << '\n';
    return condition;
}

resources::YasAnimationResource makeLoopResource() {
    resources::YasAnimationResource resource{};
    resource.frames.resize(2u);
    resource.frames[0].durationTicks = 1u;
    resource.frames[1].durationTicks = 2u;
    return resource;
}

bool testOneCursorDrawsAtAllNativeOrigins() {
    const auto resource = makeLoopResource();
    game::NativeMultiPositionItemEffectAnimation animation;
    const std::vector<resources::YasAnimationDrawOrigin> origins{
        {240.0F, 160.0F}, {400.0F, 304.0F}, {560.0F, 448.0F}
    };
    if (!expect(animation.start(resource, origins),
                "animation starts with a nonempty native position list")) {
        return false;
    }
    const auto first = animation.snapshot();
    if (!expect(first.active && first.frameIndex == 0u &&
                first.origins.size() == 3u,
                "one loop cursor owns all three draw positions")) {
        return false;
    }
    if (!expect(animation.updateOneNativeTick() ==
                    resources::YasPlaybackUpdate::advanced_frame,
                "first native tick advances the shared cursor")) {
        return false;
    }
    const auto second = animation.snapshot();
    const bool sameOrigins = second.origins.size() == origins.size() &&
        second.origins[0].x == origins[0].x &&
        second.origins[0].y == origins[0].y &&
        second.origins[1].x == origins[1].x &&
        second.origins[1].y == origins[1].y &&
        second.origins[2].x == origins[2].x &&
        second.origins[2].y == origins[2].y;
    return expect(second.active && second.frameIndex == 1u && sameOrigins,
                  "all origins retain the same current frame");
}

bool testPositionRefreshDoesNotRestartActiveFrame() {
    const auto resource = makeLoopResource();
    game::NativeMultiPositionItemEffectAnimation animation;
    if (!expect(animation.start(resource, {{10.0F, 20.0F}}),
                "animation starts")) return false;
    (void)animation.updateOneNativeTick();
    const std::vector<resources::YasAnimationDrawOrigin> refreshed{
        {30.0F, 40.0F}, {50.0F, 60.0F}
    };
    animation.setOrigins(refreshed);
    const auto snapshot = animation.snapshot();
    const bool sameOrigins = snapshot.origins.size() == refreshed.size() &&
        snapshot.origins[0].x == refreshed[0].x &&
        snapshot.origins[0].y == refreshed[0].y &&
        snapshot.origins[1].x == refreshed[1].x &&
        snapshot.origins[1].y == refreshed[1].y;
    return expect(snapshot.active && snapshot.frameIndex == 1u && sameOrigins,
                  "changing native positions preserves the current frame");
}

bool testEmptyPositionListClosesAndCanRestart() {
    const auto resource = makeLoopResource();
    game::NativeMultiPositionItemEffectAnimation animation;
    if (!expect(animation.start(resource, {{10.0F, 20.0F}}),
                "animation starts")) return false;
    animation.setOrigins({});
    if (!expect(!animation.snapshot().active &&
                animation.updateOneNativeTick() ==
                    resources::YasPlaybackUpdate::not_started,
                "empty native position list closes the visual owner")) {
        return false;
    }
    animation.setOrigins({{70.0F, 80.0F}});
    return expect(animation.snapshot().active &&
                  animation.snapshot().frameIndex == 0u,
                  "a new affected object list restarts from the first frame");
}

bool testPlayOnceModeHidesAfterTheFinalFrame() {
    const auto resource = makeLoopResource();
    game::NativeMultiPositionItemEffectAnimation animation;
    if (!expect(animation.start(
            resource, {{20.0F, 30.0F}},
            resources::YasPlaybackMode::play_once_and_hide),
            "one-shot ItemEffect starts")) return false;
    if (!expect(animation.updateOneNativeTick() ==
                    resources::YasPlaybackUpdate::advanced_frame,
                "one-shot first frame advances")) return false;
    if (!expect(animation.snapshot().active,
                "one-shot animation remains visible before its last frame")) {
        return false;
    }
    if (!expect(animation.updateOneNativeTick() ==
                    resources::YasPlaybackUpdate::same_frame,
                "one-shot respects the second frame duration")) return false;
    if (!expect(animation.updateOneNativeTick() ==
                    resources::YasPlaybackUpdate::completed,
                "one-shot completes instead of looping")) return false;
    return expect(!animation.snapshot().active &&
                  animation.snapshot().origins.empty() &&
                  animation.updateOneNativeTick() ==
                      resources::YasPlaybackUpdate::not_started,
                  "one-shot hides and releases its draw origins after completion");
}

bool testInvalidStartAndExplicitResetFailClosed() {
    resources::YasAnimationResource empty{};
    game::NativeMultiPositionItemEffectAnimation animation;
    if (!expect(!animation.start(empty, {{1.0F, 2.0F}}),
                "empty YAS resource cannot start")) return false;
    const auto resource = makeLoopResource();
    if (!expect(animation.start(resource, {{1.0F, 2.0F}}),
                "valid resource starts")) return false;
    animation.reset();
    return expect(!animation.snapshot().active &&
                  animation.snapshot().origins.empty(),
                  "reset releases the borrowed resource and positions");
}

} // namespace

int main() {
    if (!testOneCursorDrawsAtAllNativeOrigins() ||
        !testPositionRefreshDoesNotRestartActiveFrame() ||
        !testEmptyPositionListClosesAndCanRestart() ||
        !testPlayOnceModeHidesAfterTheFinalFrame() ||
        !testInvalidStartAndExplicitResetFailClosed()) {
        return 1;
    }
    std::cout << "[PASS] 5 native multi-position ItemEffect test groups\n";
    return 0;
}
